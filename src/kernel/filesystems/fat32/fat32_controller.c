#include <disk.h>
#include <fat32.h>
#include <malloc.h>
#include <string.h>
#include <system.h>
#include <timer.h>
#include <util.h>

// TODO: direktori masih kasar di sekitar tepi...
// juga, membuat vfs menghapus prefix titik gunung sebelum menyerahkan mereka pergi ke sini
// juga, optimasi adalah BENAR-BENAR diperlukan!

bool fat32Mount(MountPoint *mount) {
  // penangan assign
  mount->handlers = &fat32Handlers;
  mount->stat = fat32Stat;
  mount->lstat = fat32Stat; // lemak tidak mendukung symlinks

  // assign fsInfo
  mount->fsInfo = malloc(sizeof(FAT32));
  memset(mount->fsInfo, 0, sizeof(FAT32));
  FAT32 *fat = FAT_PTR(mount->fsInfo);

  // ofset dasar
  fat->offsetBase = mount->mbr.lba_first_sector; // 2048 (in LBA)

  // mendapatkan sektor pertama
  uint8_t firstSec[SECTOR_SIZE] __attribute__((aligned(2))) = {0};
  getDiskBytes(firstSec, fat->offsetBase, 1);

  // simpan
  memcpy(&fat->bootsec, firstSec, sizeof(FAT32BootSector));

  if (fat->bootsec.bytes_per_sector != SECTOR_SIZE) {
    debugf("[fat32] What kind of devil-made FAT partition doesn't have 512 "
           "bytes / sector?\n");
    panic();
  }

  // setup beberapa offset lain sehingga lebih mudah nanti
  fat->offsetFats = fat->offsetBase + fat->bootsec.reserved_sector_count;
  fat->offsetClusters =
      fat->offsetFats +
      fat->bootsec.table_count * fat->bootsec.extended_section.table_size_32;

  for (int i = 0; i < FAT32_CACHE_MAX; i++) {
    fat->cacheBase[i] = FAT32_CACHE_BAD;
    fat->cache[i] = malloc(LBA_TO_OFFSET(fat->bootsec.sectors_per_cluster));
    memset(fat->cache[i], 0, LBA_TO_OFFSET(fat->bootsec.sectors_per_cluster));
  }

  // selesai: ")
  return true;
}

size_t fat32Open(char *filename, int flags, int mode, OpenFile *fd,
                 char **symlinkResolve) {
  if (flags & O_CREAT || flags & O_WRONLY || flags & O_RDWR)
    return ERR(EROFS);
  FAT32 *fat = FAT_PTR(fd->mountPoint->fsInfo);

  // Pertama, pastikan.. ada!
  FAT32TraverseResult res = fat32TraversePath(
      fat, filename, fat->bootsec.extended_section.root_cluster);
  if (!res.directory)
    return ERR(ENOENT);

  // mengalokasikan beberapa ruang
  fd->dir = malloc(sizeof(FAT32OpenFd));
  FAT32OpenFd *dir = FAT_DIR_PTR(fd->dir);
  memset(dir, 0, sizeof(FAT32OpenFd));

  // isi beberapa info inisial
  dir->ptr = 0;
  dir->index = res.index;
  dir->directoryStarting = res.directory;
  dir->directoryCurr =
      FAT_COMB_HIGH_LOW(res.dirEntry.clusterhigh, res.dirEntry.clusterlow);
  memcpy(&dir->dirEnt, &res.dirEntry, sizeof(FAT32DirectoryEntry));

  if (res.dirEntry.attrib & FAT_ATTRIB_DIRECTORY) {
    size_t len = strlength(filename) + 1;
    fd->dirname = (char *)malloc(len);
    memcpy(fd->dirname, filename, len);
  }

  return 0;
}

size_t fat32Read(OpenFile *fd, uint8_t *buff, size_t limit) {
  FAT32       *fat = FAT_PTR(fd->mountPoint->fsInfo);
  FAT32OpenFd *dir = FAT_DIR_PTR(fd->dir);

  if (dir->dirEnt.attrib & FAT_ATTRIB_DIRECTORY)
    return 0;

  int curr = 0; // will be used to return
  int bytesPerCluster = LBA_TO_OFFSET(fat->bootsec.sectors_per_cluster);
  // ^ digunakan di mana-mana!

  uint8_t  *bytes = (uint8_t *)malloc(bytesPerCluster);
  int       fatLookupsNeeded = DivRoundUp(limit, bytesPerCluster);
  uint32_t *fatLookup =
      fat32FATchain(fat, dir->directoryCurr, fatLookupsNeeded);

  // optimization: we can use consecutive sectors to make our life easier
  int consecStart = -1;
  int consecEnd = -1;

  // +1 for starting
  for (int i = 0; i < (fatLookupsNeeded + 1); i++) {
    if (!fatLookup[i])
      break;
    dir->directoryCurr = fatLookup[i];
    bool last = i == (fatLookupsNeeded - 1);
    if (consecStart < 0) {
      // belum ada yang berurutan
      if (!last && fatLookup[i + 1] == (fatLookup[i] + 1)) {
        // consec dimulai dari sini
        consecStart = i;
        continue;
      }
    } else {
      // we are in a consecutive that started since consecStart
      if (last || fatLookup[i + 1] != (fatLookup[i] + 1))
        consecEnd = i; // baik terakhir atau akhir
      else             // otherwise, we good
        continue;
    }

    uint32_t offsetStarting = dir->ptr % bytesPerCluster; // remainder
    if (consecEnd >= 0) {
      // teroptimasi pembacaan cluster berturut-turut
      int      needed = consecEnd - consecStart + 1;
      uint8_t *optimizedBytes = malloc(needed * bytesPerCluster);
      getDiskBytes(optimizedBytes,
                   fat32ClusterToLBA(fat, fatLookup[consecStart]),
                   needed * fat->bootsec.sectors_per_cluster);

      for (uint32_t i = offsetStarting; i < (needed * bytesPerCluster); i++) {
        if (curr >= limit || dir->ptr >= dir->dirEnt.filesize) {
          free(optimizedBytes);
          goto cleanup;
        }

        if (buff)
          buff[curr] = optimizedBytes[i];

        dir->ptr++;
        curr++;
      }

      free(optimizedBytes);
    } else {
      getDiskBytes(bytes, fat32ClusterToLBA(fat, fatLookup[i]),
                   fat->bootsec.sectors_per_cluster);

      for (uint32_t i = offsetStarting; i < bytesPerCluster; i++) {
        if (curr >= limit || dir->ptr >= dir->dirEnt.filesize)
          goto cleanup;

        if (buff)
          buff[curr] = bytes[i];

        dir->ptr++;
        curr++;
      }
    }

    // traverse
    consecStart = -1;
    consecEnd = -1;
  }

cleanup:
  free(bytes);
  free(fatLookup);
  return curr;
}

size_t fat32Seek(OpenFile *fd, size_t target, long int offset, int whence) {
  FAT32       *fat = FAT_PTR(fd->mountPoint->fsInfo);
  FAT32OpenFd *dir = FAT_DIR_PTR(fd->dir);

  // "hack" karena membuka berkas ptr tidak digunakan
  if (whence == SEEK_CURR)
    target += dir->ptr;

  if (dir->dirEnt.attrib & FAT_ATTRIB_DIRECTORY)
    return ERR(EINVAL);

  if (target > dir->dirEnt.filesize)
    return ERR(EINVAL);

  int old = dir->ptr;
  if (old > target) {
    dir->directoryCurr =
        FAT_COMB_HIGH_LOW(dir->dirEnt.clusterhigh, dir->dirEnt.clusterlow);
    old = 0;
  }
  dir->ptr = target;

  // Ini benar-benar membutuhkan optimasi!
  int toBeSkipped = target / LBA_TO_OFFSET(fat->bootsec.sectors_per_cluster);
  int alreadySkipped = old / LBA_TO_OFFSET(fat->bootsec.sectors_per_cluster);
  for (int i = 0; i < (toBeSkipped - alreadySkipped); i++) {
    dir->directoryCurr = fat32FATtraverse(fat, dir->directoryCurr);
    if (!dir->directoryCurr)
      goto cleanup;
  }

cleanup:
  return dir->ptr;
}

size_t fat32GetFilesize(OpenFile *fd) {
  FAT32OpenFd *dir = FAT_DIR_PTR(fd->dir);

  if (dir->dirEnt.attrib & FAT_ATTRIB_DIRECTORY)
    return 0;

  return dir->dirEnt.filesize;
}

bool fat32Close(OpenFile *fd) {
  FAT32OpenFd *dir = FAT_DIR_PTR(fd->dir);
  if (dir->dirEnt.attrib & FAT_ATTRIB_DIRECTORY && fd->dirname)
    free(fd->dirname);

  // :p
  free(fd->dir);
  return true;
}

bool fat32DuplicateNodeUnsafe(OpenFile *original, OpenFile *orphan) {
  orphan->dir = malloc(sizeof(FAT32OpenFd));
  memcpy(orphan->dir, original->dir, sizeof(FAT32OpenFd));

  if (original->dirname) {
    size_t len = strlength(original->dirname) + 1;
    orphan->dirname = (char *)malloc(len);
    memcpy(orphan->dirname, original->dirname, len);
  }

  return true;
}

VfsHandlers fat32Handlers = {.open = fat32Open,
                             .close = fat32Close,
                             .duplicate = fat32DuplicateNodeUnsafe,
                             .read = fat32Read,
                             .stat = fat32StatFd,
                             .getdents64 = fat32Getdents64,
                             .seek = fat32Seek,
                             .getFilesize = fat32GetFilesize};
