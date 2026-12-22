#include <bootloader.h>
#include <ext2.h>
#include <malloc.h>
#include <paging.h>
#include <string.h>
#include <syscalls.h>
#include <system.h>
#include <task.h>
#include <timer.h>
#include <util.h>
#include <vmm.h>

bool ext2Mount(MountPoint *mount) {
  // penangan assign
  mount->handlers = &ext2Handlers;
  mount->stat = ext2Stat;
  mount->lstat = ext2Lstat;

  mount->mkdir = ext2Mkdir;
  mount->delete = ext2Delete;
  mount->readlink = ext2Readlink;
  mount->link = ext2Link;

  // assign fsInfo
  mount->fsInfo = malloc(sizeof(Ext2));
  memset(mount->fsInfo, 0, sizeof(Ext2));
  Ext2 *ext2 = EXT2_PTR(mount->fsInfo);

  // ofset dasar
  ext2->offsetBase = mount->mbr.lba_first_sector;
  ext2->offsetSuperblock = mount->mbr.lba_first_sector + 2;

  // get superblock
  uint8_t tmp[sizeof(Ext2Superblock)] __attribute__((aligned(2))) = {0};
  getDiskBytes(tmp, ext2->offsetSuperblock, 2);

  // simpan
  memcpy(&ext2->superblock, tmp, sizeof(Ext2Superblock));

  // pemeriksaan
  if (ext2->superblock.ext2_magic != 0xEF53) {
    debugf("[ext2] Invalid magic number!\n");
    goto error;
  }

  if (ext2->superblock.major < 1) {
    debugf(
        "[ext2] FATAL! Ancient, pre-historic ext2 partition discovered! Please "
        "contact your local museum for further info...\n");
    goto error;
  }

  if (ext2->superblock.extended.required_feature != EXT2_R_F_TYPE_FIELD) {
    debugf("[ext2] FATAL! Unsupported flags detected: compression{%d} type{%d} "
           "replay{%d} device{%d}\n",
           ext2->superblock.extended.required_feature & EXT2_R_F_COMPRESSION,
           ext2->superblock.extended.required_feature & EXT2_R_F_TYPE_FIELD,
           ext2->superblock.extended.required_feature & EXT2_R_F_JOURNAL_REPLAY,
           ext2->superblock.extended.required_feature &
               EXT2_R_F_JOURNAL_DEVICE);
    goto error;
  }

  if (ext2->superblock.fs_state != EXT2_FS_S_CLEAN) {
    if (ext2->superblock.err == EXT2_FS_E_REMOUNT_RO) {
      debugf("[ext2] FATAL! Read-only partition!\n");
      goto error;
    } else if (ext2->superblock.err == EXT2_FS_E_KPANIC) {
      debugf("[ext2] FATAL! Superblock error caused panic!\n");
      panic();
    }
  }

  // log2.. why???!
  ext2->blockSize = 1024 << ext2->superblock.log2block_size;

  if ((ext2->blockSize % SECTOR_SIZE) != 0) {
    debugf("[ext2] FATAL! Block size is not sector-aligned! blockSize{%d}\n",
           ext2->blockSize);
    goto error;
  }

  // hitung grup blok
  uint64_t grupMenurutBlok = DivRoundUp(ext2->superblock.total_blocks,
                                     ext2->superblock.blocks_per_group);
  uint64_t grupMenurutInode = DivRoundUp(ext2->superblock.total_inodes,
                                     ext2->superblock.inodes_per_group);
  if (grupMenurutBlok != grupMenurutInode) {
    debugf("[ext2] Total block group calculation doesn't match up! 1{%ld} "
           "2{%ld}\n",
           grupMenurutBlok, grupMenurutInode);
    goto error;
  }
  ext2->blockGroups = grupMenurutBlok;

  // cari Tabel Deskriptor Grup Blok
  // ingat, sangat max adalah ukuran blok
  ext2->offsetBGDT = BLOCK_TO_LBA(ext2, 0, ext2->superblock.superblock_idx + 1);
  ext2->bgdts = (Ext2BlockGroup *)malloc(ext2->blockSize);
  getDiskBytes((void *)ext2->bgdts, ext2->offsetBGDT,
               DivRoundUp(ext2->blockSize, SECTOR_SIZE));

  // set up counting spinlocks for the BGDTs
  // ingat untuk nol mereka, hanya dalam kasus
  int bgdtLockSize = sizeof(SpinlockCnt) * ext2->blockGroups;
  ext2->WLOCKS_BLOCK_BITMAP = (SpinlockCnt *)malloc(bgdtLockSize);
  memset(ext2->WLOCKS_BLOCK_BITMAP, 0, bgdtLockSize);

  ext2->WLOCKS_INODE = (SpinlockCnt *)malloc(bgdtLockSize);
  memset(ext2->WLOCKS_INODE, 0, bgdtLockSize);

  ext2->inodeSize = ext2->superblock.extended.inode_size;
  ext2->inodeSizeRounded =
      DivRoundUp(ext2->inodeSize, SECTOR_SIZE) * SECTOR_SIZE;

  // root ditemukan objek
  LinkedListInit(&ext2->rootObject, sizeof(Ext2FoundObject));
  Ext2FoundObject *root =
      LinkedListAllocate(&ext2->rootObject, sizeof(Ext2FoundObject));
  root->inode = 2;
  root->openFds = 69420;
  root->filename = 0; // kosong
  LinkedListInit(&root->inner, sizeof(Ext2FoundObject));

  // selesai: ")
  return true;

error:
  free(ext2);
  return false;
}

size_t ext2Open(char *filename, int flags, int mode, OpenFile *fd,
                char **symlinkResolve) {
  Ext2 *ext2 = EXT2_PTR(fd->mountPoint->fsInfo);

  size_t ret = 0;
  spinlockCntReadAcquire(&ext2->WLOCK_GLOBAL_NOFD);

  Ext2FoundObject *obj = 0;
  uint32_t inode = ext2TraversePath(ext2, filename, &obj, true, symlinkResolve);

  if (!inode && *symlinkResolve) {
    // entri terakhir adalah symlink lembut yang harus diselesaikan kembali pada
    // open() phase..
    if (flags & O_NOFOLLOW) {
      ret = ERR(ELOOP);
      goto cleanup;
    } else {
      ret = ERR(ENOENT);
      goto cleanup;
    }
  }

  if (inode && flags & O_EXCL && flags & O_CREAT) {
    ret = ERR(EEXIST);
    goto cleanup;
  }

  if (!inode) {
    if (flags & O_CREAT) {
      // escalate permissions & ensure nobody created this before us
      spinlockCntReadRelease(&ext2->WLOCK_GLOBAL_NOFD);
      spinlockCntWriteAcquire(&ext2->WLOCK_GLOBAL_NOFD);
      if (!(inode =
                ext2TraversePath(ext2, filename, &obj, true, symlinkResolve))) {
        // buat benda ini
        size_t touch =
            ext2Touch(fd->mountPoint, filename, mode, symlinkResolve);
        if (RET_IS_ERR(touch)) {
          ret = touch;
          spinlockCntWriteRelease(&ext2->WLOCK_GLOBAL_NOFD);
          spinlockCntReadAcquire(&ext2->WLOCK_GLOBAL_NOFD);
          goto cleanup;
        }

        // sukses dibuat
        inode = ext2TraversePath(ext2, filename, &obj, true, symlinkResolve);
      }
      spinlockCntWriteRelease(&ext2->WLOCK_GLOBAL_NOFD);
      spinlockCntReadAcquire(&ext2->WLOCK_GLOBAL_NOFD);
    } else {
      ret = ERR(ENOENT);
      goto cleanup;
    }
  }

  Ext2Inode *inodeFetched = ext2InodeFetch(ext2, inode);
  if (flags & O_DIRECTORY && !(inodeFetched->permission & S_IFDIR)) {
    ret = ERR(ENOTDIR);
    goto cleanup_free;
  }

  if (flags & O_TRUNC) {
    inodeFetched->size = 0;
    inodeFetched->size_high = 0;
    inodeFetched->num_sectors = 0;

    ext2InodeModifyM(ext2, inode, inodeFetched);

    // TODO: bebaskan blok data yang dibutuhkan
  }

  // Kami membuka sebuah file!
  assert(obj);
  // Pencarian sebelumnya sudah menaikkan penghitung deskriptor terbuka.

  Ext2OpenFd *dir = (Ext2OpenFd *)malloc(sizeof(Ext2OpenFd));
  memset(dir, 0, sizeof(Ext2OpenFd));
  fd->dir = dir;

  dir->inodeNum = inode;
  memcpy(&dir->inode, inodeFetched, sizeof(Ext2Inode));

  dir->globalObject = obj;

  if ((dir->inode.permission & 0xF000) == EXT2_S_IFDIR) {
    size_t len = strlength(filename) + 1;
    fd->dirname = malloc(len);
    memcpy(fd->dirname, filename, len);
  }

  ext2BlockFetchInit(ext2, &dir->lookup);

  // pointer & stuff
  dir->ptr = 0;

cleanup_free:
  free(inodeFetched);

cleanup:
  spinlockCntReadRelease(&ext2->WLOCK_GLOBAL_NOFD);
  return ret;
}

size_t ext2Read(OpenFile *fd, uint8_t *buff, size_t naiveLimit) {
  Ext2       *ext2 = EXT2_PTR(fd->mountPoint->fsInfo);
  Ext2OpenFd *dir = EXT2_DIR_PTR(fd->dir);

  if (dir->inode.permission & S_IFDIR)
    return ERR(EISDIR);

  ext2CachePush(ext2, dir);

  size_t filesize = ext2GetFilesize(fd);
  if (dir->ptr >= filesize)
    return 0;

  size_t limit = naiveLimit;
  if (limit > (filesize - dir->ptr))
    limit = filesize - dir->ptr;

  size_t kebutuhanBlok = DivRoundUp(limit, ext2->blockSize);

  spinlockCntReadAcquire(&dir->globalObject->WLOCK_FILE);

  // menemukan sesuatu sebagai awal yang dekat
  spinlockCntReadAcquire(&dir->globalObject->WLOCK_CACHE);
  size_t           indeksBlokAwal = dir->ptr / ext2->blockSize;
  Ext2CacheObject *entriTembolok = dir->globalObject->firstCacheObj;
  while (entriTembolok) {
    if (entriTembolok->blockIndex >= indeksBlokAwal &&
        entriTembolok->blockIndex < (indeksBlokAwal + kebutuhanBlok))
      break;
    entriTembolok = entriTembolok->next;
  }
  spinlockCntReadRelease(&dir->globalObject->WLOCK_CACHE);

  size_t left = limit;
  for (size_t i = 0; i < (kebutuhanBlok + 1); i++) {
    if (entriTembolok && entriTembolok->blockIndex == (indeksBlokAwal + i)) {
      // Data tersedia di tembolok.
      spinlockCntReadAcquire(&dir->globalObject->WLOCK_CACHE);
      uint32_t rem = dir->ptr % ext2->blockSize;
      size_t   jumlahSalin = MIN(left, entriTembolok->blocks * ext2->blockSize - rem);
      memcpy(&buff[limit - left], &entriTembolok->buff[rem], jumlahSalin);
      left -= jumlahSalin;
      i += entriTembolok->blocks - 1; // -1 cause it's added automatically
      dir->ptr += jumlahSalin;
      entriTembolok = entriTembolok->next;
      spinlockCntReadRelease(&dir->globalObject->WLOCK_CACHE);
    } else {
      // Cari jarak ke blok berikutnya yang tersimpan di tembolok.
      size_t blocksToScan = kebutuhanBlok - i;
      if (!blocksToScan) // blok tambahan yang disebabkan oleh hal rem
        blocksToScan = 1;
      if (entriTembolok)
        // to_be_scanned = target_location - current_location;
        blocksToScan = entriTembolok->blockIndex - (dir->ptr / ext2->blockSize);
      uint32_t rem = dir->ptr % ext2->blockSize;
      size_t   jumlahSalin = MIN(left, blocksToScan * ext2->blockSize - rem);
      assert(ext2ReadInner(fd, &buff[limit - left], jumlahSalin) == jumlahSalin);
      left -= jumlahSalin;
      i += blocksToScan - 1; // -1 cause it's added automatically
    }
    if (left == 0)
      break;
  }

  assert(left == 0);
  spinlockCntReadRelease(&dir->globalObject->WLOCK_FILE);
  return limit;
}

size_t ext2ReadInner(OpenFile *fd, uint8_t *buff, size_t limit) {
  Ext2       *ext2 = EXT2_PTR(fd->mountPoint->fsInfo);
  Ext2OpenFd *dir = EXT2_DIR_PTR(fd->dir);

  size_t    kebutuhanBlok = DivRoundUp(limit, ext2->blockSize);
  uint32_t *blocks =
      ext2BlockChain(ext2, dir, dir->ptr / ext2->blockSize, kebutuhanBlok);
  size_t ukuranSementara =
      DivRoundUp((kebutuhanBlok + 1) * ext2->blockSize, BLOCK_SIZE);
  uint8_t *tmp = (uint8_t *)VirtualAllocate(ukuranSementara);
  int      blokKini = 0;

  // optimization: we can use consecutive sectors to make our life easier
  int consecStart = -1;
  int consecEnd = 0;

  // Blok kosong pada berkas renggang berisi nol. Pembacaan harus
  // berlanjut sampai akhir rentang, termasuk blok terakhir yang parsial.
  size_t jumlah = DivRoundUp(limit + dir->ptr % ext2->blockSize, ext2->blockSize);
  for (int i = 0; i < jumlah; i++) {
    if (!blocks[i]) {
      memset(&tmp[blokKini * ext2->blockSize], 0, ext2->blockSize);
      blokKini++;
      continue;
    }
    bool last = i == (jumlah - 1);
    if (consecStart < 0) {
      // belum ada yang berurutan
      if (!last && blocks[i + 1] == (blocks[i] + 1)) {
        // consec dimulai dari sini
        consecStart = i;
        continue;
      }
    } else {
      // we are in a consecutive that started since consecStart
      if (last || blocks[i + 1] != (blocks[i] + 1))
        consecEnd = i; // baik terakhir atau akhir
      else             // otherwise, we good
        continue;
    }

    if (consecEnd) {
      // teroptimasi pembacaan cluster berturut-turut
      int needed = consecEnd - consecStart + 1;
      getDiskBytes(&tmp[blokKini * ext2->blockSize],
                   BLOCK_TO_LBA(ext2, 0, blocks[consecStart]),
                   (needed * ext2->blockSize) / SECTOR_SIZE);
      blokKini += needed;
    } else {
      getDiskBytes(&tmp[blokKini * ext2->blockSize],
                   BLOCK_TO_LBA(ext2, 0, blocks[i]),
                   ext2->blockSize / SECTOR_SIZE);
      blokKini++;
    }

    // traverse
    consecStart = -1;
    consecEnd = 0;
  }

  // sebenarnya isi buffer
  uint32_t offsetStarting = dir->ptr % ext2->blockSize; // remainder
  size_t   headtoCopy = MIN(ext2->blockSize - offsetStarting, limit);
  memcpy(buff, &tmp[offsetStarting], headtoCopy);
  if (limit > headtoCopy) {
    memcpy(&buff[headtoCopy], &tmp[ext2->blockSize], limit - headtoCopy);
  }

  // Simpan untuk pembacaan berikutnya.
  ext2CacheAddSecurely(fd->mountPoint, dir->globalObject, tmp,
                       dir->ptr / ext2->blockSize, kebutuhanBlok);

  dir->ptr += limit; // set penunjuk

  // pembersihan
  free(blocks);
  // VirtualFree(tmp, tmpSize);

  // debugf("[fd:%d id:%d] read %d bytes\n", fd->id, currentTask->id, curr);
  // debugf("%d / %d\n", dir->ptr, dir->inode.size);
  return limit;
}

size_t ext2Write(OpenFile *fd, uint8_t *buff, size_t limit) {
  Ext2       *ext2 = EXT2_PTR(fd->mountPoint->fsInfo);
  Ext2OpenFd *dir = EXT2_DIR_PTR(fd->dir);

  ext2CachePush(ext2, dir);

  // TODO: juga tulis ke cache daripada mengabaikan sama sekali
  spinlockCntWriteAcquire(&dir->globalObject->WLOCK_CACHE);
  Ext2CacheObject *browse = dir->globalObject->firstCacheObj;
  while (browse) {
    Ext2CacheObject *next = browse->next;
    VirtualFree(browse->buff,
                DivRoundUp((browse->blocks + 1) * ext2->blockSize, BLOCK_SIZE));
    free(browse);
    browse = next;
  }
  dir->globalObject->firstCacheObj = 0;
  spinlockCntWriteRelease(&dir->globalObject->WLOCK_CACHE);

  if (dir->inode.permission & S_IFDIR)
    return ERR(EISDIR);

  spinlockCntWriteAcquire(&dir->globalObject->WLOCK_FILE);

  size_t appendCursor = (size_t)(-1);
  if (fd->flags & O_APPEND) {
    appendCursor = dir->ptr;
    dir->ptr = COMBINE_64(dir->inode.size_high, dir->inode.size);
  }

  int ptrIgnoredBlocks = dir->ptr / ext2->blockSize;
  int ptrIgnoredBytes = dir->ptr % ext2->blockSize;

  size_t remainder = limit;
  size_t left = 0;

  if (ptrIgnoredBytes > 0) {
    left = MIN(ext2->blockSize - ptrIgnoredBytes, remainder);
    uint32_t block = ext2BlockFetch(ext2, &dir->inode, dir->inodeNum,
                                    &dir->lookup, ptrIgnoredBlocks);
    uint8_t *tmp = (uint8_t *)malloc(ext2->blockSize);
    getDiskBytes(tmp, BLOCK_TO_LBA(ext2, 0, block),
                 ext2->blockSize / SECTOR_SIZE);
    memcpy(&tmp[ptrIgnoredBytes], buff, left);
    setDiskBytes(tmp, BLOCK_TO_LBA(ext2, 0, block),
                 ext2->blockSize / SECTOR_SIZE);

    free(tmp);
    remainder -= left;
    dir->ptr += left;

    // mengabaikan blok pertama dalam fungsi yang mengikuti
    ptrIgnoredBlocks++;
  }

  if (remainder > 0) {
    // we are aligned on block boundaries so we can use this
    int       kebutuhanBlok = DivRoundUp(remainder, ext2->blockSize);
    uint32_t *blocks =
        ext2BlockChain(ext2, dir, ptrIgnoredBlocks, kebutuhanBlok - 1);

    uint32_t group = INODE_TO_BLOCK_GROUP(ext2, dir->inodeNum);

    int startsAt = -1;
    for (int i = 0; i < kebutuhanBlok; i++) {
      if (!blocks[i]) {
        startsAt = i;
        break;
      }
    }

    if (startsAt != -1) {
      int needed = kebutuhanBlok - startsAt;

      uint32_t freeBlocks = ext2BlockFind(ext2, group, needed);
      for (int i = 0; i < needed; i++) {
        // TODO: standardize aneh pencarian hal
        ext2BlockAssign(ext2, &dir->inode, dir->inodeNum, &dir->lookup,
                        ptrIgnoredBlocks + startsAt + i, freeBlocks + i);
        blocks[startsAt + i] = freeBlocks + i;
      }
    }

    size_t ukuranSementara =
        DivRoundUp((kebutuhanBlok + 1) * ext2->blockSize, BLOCK_SIZE);
    uint8_t *tmp = (uint8_t *)VirtualAllocate(ukuranSementara);

    // our first block will have junk data in the start!
    getDiskBytes(tmp, BLOCK_TO_LBA(ext2, 0, blocks[0]),
                 ext2->blockSize / SECTOR_SIZE);

    // the last block might have junk data at the end!
    int target = kebutuhanBlok - 1;
    if (target > 0)
      getDiskBytes(&tmp[target * ext2->blockSize],
                   BLOCK_TO_LBA(ext2, 0, blocks[target]),
                   ext2->blockSize / SECTOR_SIZE);
    memcpy(tmp, &buff[left], remainder);

    int blokKini = 0;

    // optimization: we can use consecutive sectors to make our life easier
    int consecStart = -1;
    int consecEnd = 0;

    // +1 for starting
    for (int i = 0; i < kebutuhanBlok; i++) {
      if (!blocks[i]) {
        debugf("[ext2::write] FATAL! Out of sync!\n");
        panic();
      }

      bool last = i == (kebutuhanBlok - 1);
      if (consecStart < 0) {
        // belum ada yang berurutan
        if (!last && blocks[i + 1] == (blocks[i] + 1)) {
          // consec dimulai dari sini
          consecStart = i;
          continue;
        }
      } else {
        // we are in a consecutive that started since consecStart
        if (last || blocks[i + 1] != (blocks[i] + 1))
          consecEnd = i; // baik terakhir atau akhir
        else             // otherwise, we good
          continue;
      }

      if (consecEnd) {
        // teroptimasi pembacaan cluster berturut-turut
        int needed = consecEnd - consecStart + 1;
        setDiskBytes(&tmp[blokKini * ext2->blockSize],
                     BLOCK_TO_LBA(ext2, 0, blocks[consecStart]),
                     (needed * ext2->blockSize) / SECTOR_SIZE);
        blokKini += needed;
      } else {
        setDiskBytes(&tmp[blokKini * ext2->blockSize],
                     BLOCK_TO_LBA(ext2, 0, blocks[i]),
                     ext2->blockSize / SECTOR_SIZE);
        blokKini++;
      }

      // traverse
      consecStart = -1;
      consecEnd = 0;
    }

    dir->ptr += remainder; // set penunjuk

    // pembersihan
    free(blocks);
    VirtualFree(tmp, ukuranSementara);
  }

  if (dir->ptr > dir->inode.size) {
    // ukuran update
    dir->inode.size = dir->ptr;
    dir->inode.num_sectors =
        ext2BlockSizeCalculate(ext2, dir->inode.size) / SECTOR_SIZE;
    ext2InodeModifyM(ext2, dir->inodeNum, &dir->inode);
  }

  if (fd->flags & O_APPEND)
    dir->ptr = appendCursor;

  spinlockCntWriteRelease(&dir->globalObject->WLOCK_FILE);

  // debugf("[fd:%d id:%d] read %d bytes\n", fd->id, currentTask->id, curr);
  // debugf("%d / %d\n", dir->ptr, dir->inode.size);
  return limit;
}

size_t ext2Seek(OpenFile *fd, size_t target, long int offset, int whence) {
  Ext2OpenFd *dir = EXT2_DIR_PTR(fd->dir);

  // "hack" karena membuka berkas ptr tidak digunakan
  if (whence == SEEK_CURR)
    target += dir->ptr;

  size_t filesize = ext2GetFilesize(fd);
  if (target > filesize) {
    if (!(fd->flags & O_RDWR) && !(fd->flags & O_WRONLY))
      return ERR(EINVAL);

    size_t   remainder = target - filesize;
    uint8_t *bytePlacement = calloc(remainder, 1);

    // TODO: mengoptimalkan resolusi langsung dari memori HHDM daripada mengalokasikan
    // todo: space for it again in ext2Write()
    /*debugf("filesize{%d} remainder{%d} ptr{%d} target{%d}\n", filesize,
           remainder, dir->ptr, target);*/
    dir->ptr = filesize;
    int written = ext2Write(fd, bytePlacement, remainder);
    if (written != remainder) {
      debugf("[ext2::seek] FAILED! Write not in sync!!\n");
      panic();
    }

    if (dir->ptr != target) {
      debugf("[ext2::seek] What?\n");
      panic();
    }

    free(bytePlacement);
  }
  dir->ptr = target;

  return dir->ptr;
}

size_t ext2GetFilesize(OpenFile *fd) {
  Ext2OpenFd *dir = EXT2_DIR_PTR(fd->dir);
  return COMBINE_64(dir->inode.size_high, dir->inode.size);
}

void ext2StatInternal(Ext2 *ext2, Ext2Inode *inode, uint32_t inodeNum,
                      struct stat *target) {
  target->st_dev = 69; // todo
  target->st_ino = inodeNum;
  // target->st_mode = S_IFREG | S_IRUSR | S_IWUSR | S_IXUSR; // lie
  target->st_mode = inode->permission;
  target->st_nlink = inode->hard_links;
  target->st_uid = 0;
  target->st_gid = 0;
  target->st_rdev = 0;
  target->st_blksize = ext2->blockSize;

  target->st_size = COMBINE_64(inode->size_high, inode->size);
  /*if ((inode->permission & 0xF000) == 0x4000) { // lies
    target->st_mode &= ~S_IFREG;                // mark as dir
    target->st_mode |= S_IFDIR;
  } else if ((inode->permission & 0xF000) == 0xA000) {
    target->st_mode &= ~S_IFREG; // mark as symlink
    target->st_mode |= S_IFLNK;
  }*/

  target->st_blocks =
      (DivRoundUp(target->st_size, target->st_blksize) * target->st_blksize) /
      512;

  target->st_atime = inode->atime;
  target->st_mtime = inode->mtime;
  target->st_ctime = inode->ctime;
}

bool ext2Stat(MountPoint *mnt, char *filename, struct stat *target,
              char **symlinkResolve) {
  Ext2 *ext2 = EXT2_PTR(mnt->fsInfo);

  spinlockCntReadAcquire(&ext2->WLOCK_GLOBAL_NOFD);
  uint32_t inodeNum = ext2TraversePath(ext2, filename, 0, true, symlinkResolve);
  if (!inodeNum) {
    spinlockCntReadRelease(&ext2->WLOCK_GLOBAL_NOFD);
    return false;
  }
  Ext2Inode *inode = ext2InodeFetch(ext2, inodeNum);

  ext2StatInternal(ext2, inode, inodeNum, target);

  free(inode);
  spinlockCntReadRelease(&ext2->WLOCK_GLOBAL_NOFD);
  return true;
}

bool ext2Lstat(MountPoint *mnt, char *filename, struct stat *target,
               char **symlinkResolve) {
  Ext2 *ext2 = EXT2_PTR(mnt->fsInfo);

  spinlockCntReadAcquire(&ext2->WLOCK_GLOBAL_NOFD);
  uint32_t inodeNum =
      ext2TraversePath(ext2, filename, 0, false, symlinkResolve);
  if (!inodeNum) {
    spinlockCntReadRelease(&ext2->WLOCK_GLOBAL_NOFD);
    return false;
  }
  Ext2Inode *inode = ext2InodeFetch(ext2, inodeNum);

  ext2StatInternal(ext2, inode, inodeNum, target);

  free(inode);
  spinlockCntReadRelease(&ext2->WLOCK_GLOBAL_NOFD);
  return true;
}

size_t ext2StatFd(OpenFile *fd, struct stat *target) {
  Ext2       *ext2 = EXT2_PTR(fd->mountPoint->fsInfo);
  Ext2OpenFd *dir = EXT2_DIR_PTR(fd->dir);
  ext2StatInternal(ext2, &dir->inode, dir->inodeNum, target);
  return 0;
}

size_t ext2Readlink(MountPoint *mnt, char *path, char *buf, int size,
                    char **symlinkResolve) {
  Ext2 *ext2 = EXT2_PTR(mnt->fsInfo);
  if (size < 0)
    return ERR(EINVAL);
  else if (!size)
    return 0;

  size_t     ret = -1;
  Ext2Inode *inode = 0;
  spinlockCntReadAcquire(&ext2->WLOCK_GLOBAL_NOFD);

  uint32_t inodeNum = ext2TraversePath(ext2, path, 0, false, symlinkResolve);
  if (!inodeNum) {
    ret = ERR(ENOENT);
    goto cleanup;
  }

  inode = ext2InodeFetch(ext2, inodeNum);
  if ((inode->permission & 0xF000) != 0xA000) {
    ret = ERR(EINVAL);
    goto cleanup;
  }

  char *start = (char *)inode->blocks;
  if (inode->size > 60) {
    assert(inode->size < ext2->blockSize);
    start = calloc(ext2->blockSize + 1, 1);
    getDiskBytes((uint8_t *)start, BLOCK_TO_LBA(ext2, 0, inode->blocks[0]),
                 ext2->blockSize / SECTOR_SIZE);
  }

  int jumlahSalin = inode->size;
  if (jumlahSalin > size)
    jumlahSalin = size;

  memcpy(buf, start, jumlahSalin);
  ret = jumlahSalin;

  if (inode->size > 60)
    free(start);

cleanup:
  if (inode)
    free(inode);
  spinlockCntReadRelease(&ext2->WLOCK_GLOBAL_NOFD);
  return ret;
}

bool ext2Close(OpenFile *fd) {
  Ext2OpenFd *dir = EXT2_DIR_PTR(fd->dir);

  ext2BlockFetchCleanup(&dir->lookup);

  atomic_fetch_sub(&dir->globalObject->openFds, 1);
  char *filenameToBeDeleted =
      (char *)atomic_load(&dir->globalObject->filenameToBeDeleted);
  if (!atomic_load(&dir->globalObject->openFds) && filenameToBeDeleted)
    ext2Delete(fd->mountPoint, filenameToBeDeleted, false, 0);

  free(fd->dir);
  return true;
}

// TODO: setelah semua penguncian telah benar dilakukan, ini perlu hanya berbagi
// same ->dir. Yes, yes, even on fork()s
bool ext2DuplicateNodeUnsafe(OpenFile *original, OpenFile *orphan) {
  orphan->dir = malloc(sizeof(Ext2OpenFd));
  memcpy(orphan->dir, original->dir, sizeof(Ext2OpenFd));

  Ext2       *ext2 = EXT2_PTR(orphan->mountPoint->fsInfo);
  Ext2OpenFd *dir = EXT2_DIR_PTR(orphan->dir);
  Ext2OpenFd *dirOriginal = EXT2_DIR_PTR(original->dir);

  if (dir->lookup.tmp1) {
    dir->lookup.tmp1 = malloc(ext2->blockSize);
    memcpy(dir->lookup.tmp1, dirOriginal->lookup.tmp1, ext2->blockSize);
  }

  if (dir->lookup.tmp2) {
    dir->lookup.tmp2 = malloc(ext2->blockSize);
    memcpy(dir->lookup.tmp2, dirOriginal->lookup.tmp2, ext2->blockSize);
  }

  if (original->dirname) {
    size_t len = strlength(original->dirname) + 1;
    orphan->dirname = (char *)malloc(len);
    memcpy(orphan->dirname, original->dirname, len);
  }

  atomic_fetch_add(&dirOriginal->globalObject->openFds, 1);

  return true;
}

// tugas akan diperhitungkan
size_t ext2Mmap(size_t addr, size_t length, int prot, int flags, OpenFile *fd,
                size_t pgoffset) {
  if (!(flags & MAP_PRIVATE)) {
    debugf("[ext2::mmap] Unsupported flags! flags{%x}\n", flags);
    // return ERR(ENOSYS);
  }

  // if (prot & PROT_WRITE && !(fd->flags & O_WRONLY || fd->flags & O_RDWR))
  //   return ERR(EACCES);

  uint64_t mappingFlags = PF_USER;
  if (prot & PROT_WRITE)
    mappingFlags |= PF_RW;
  // baca & eksekusi tidak perlu dispesifikasikan..

  int pages = DivRoundUp(length, PAGE_SIZE);

  size_t virt = 0;
  if (!(flags & MAP_FIXED)) {
    spinlockAcquire(&currentTask->infoPd->LOCK_PD);
    virt = currentTask->infoPd->mmap_end;
    currentTask->infoPd->mmap_end += pages * PAGE_SIZE;
    spinlockRelease(&currentTask->infoPd->LOCK_PD);
  } else {
    virt = addr;
    if (virt > bootloader.hhdmOffset &&
        virt < (bootloader.hhdmOffset + bootloader.mmTotal))
      return ERR(EACCES);
    else if (virt > bootloader.kernelVirtBase &&
             virt < bootloader.kernelVirtBase + 268435456) {
      return ERR(EACCES);
    }
  }

  spinlockAcquire(&currentTask->infoPd->LOCK_PD);
  size_t end = virt + pages * PAGE_SIZE;
  if (end > currentTask->infoPd->mmap_end)
    currentTask->infoPd->mmap_end = end;
  spinlockRelease(&currentTask->infoPd->LOCK_PD);

  // mengalokasikan ruang fisik yang diperlukan
  size_t phys = PhysicalAllocate(pages);
  size_t hhdmAddition = bootloader.hhdmOffset + phys;

  // sekarang akses dengan benar (melalui HHDM, jelas)
  for (int i = 0; i < pages; i++)
    VirtualMap(virt + i * PAGE_SIZE, phys + i * PAGE_SIZE, mappingFlags);
  memset((void *)(hhdmAddition), 0, pages * PAGE_SIZE);

  // lakukan membaca
  Ext2OpenFd *dir = EXT2_DIR_PTR(fd->dir);
  size_t      posisiLama = dir->ptr;
  dir->ptr = pgoffset;
  ext2Read(fd, (void *)hhdmAddition, length);
  dir->ptr = posisiLama;

  return virt;
}

size_t ext2Delete(MountPoint *mnt, char *filename, bool directory,
                  char **symlinkResolve) {
  Ext2FoundObject *global = 0;

  size_t   ret = 0;
  Ext2    *ext2 = EXT2_PTR(mnt->fsInfo);
  uint32_t inodeNum =
      ext2TraversePath(ext2, filename, &global, false, symlinkResolve);
  Ext2Inode *inode = 0;

  spinlockCntWriteAcquire(&ext2->WLOCK_GLOBAL_NOFD);
  if (!inodeNum) {
    ret = ERR(ENOENT);
    goto cleanup;
  }

  atomic_fetch_sub(&global->openFds, 1); // melewatkan & obj meningkatkannya

  // TODO: bool dihapus, hapus direntry, hapus di tutup terakhir
  // TODO: implementasi lebih baik menghapus direntry, tergantung inode
  // we also need to redo the ext2 locks & remove directory assert()
  if (global && atomic_load(&global->openFds)) {
    assert(!directory);
    int   len = strlength(filename) + 1;
    char *filenameToBeDeleted = malloc(len);
    memcpy(filenameToBeDeleted, filename, len);
    atomic_store(&global->filenameToBeDeleted, filenameToBeDeleted);
    ret = 0;
    goto cleanup;
  }
  // assert(!global || !global->openFds);

  inode = ext2InodeFetch(ext2, inodeNum);
  if (!inode) {
    ret = ERR(ENOENT);
    goto cleanup;
  }

  if (directory) {
    // we're in directory mode, check if it's a directory
    if (!(inode->permission & S_IFDIR)) {
      ret = ERR(ENOTDIR);
      goto cleanup;
    }
  } else {
    // we're in file mode, check if it's a file
    if (inode->permission & S_IFDIR) {
      ret = ERR(EISDIR);
      goto cleanup;
    }
  }

  // memulai kesenangan
  int filenameLen = strlength(filename);
  if (filenameLen == 1) {
    // berbicara tentang /
    if (directory)
      ret = ERR(ENOTEMPTY);
    else
      ret = ERR(EISDIR);
    goto cleanup;
  }
  int parentLen = 0;

  if (directory) {
    // Periksa apakah direktori sudah kosong sebelum menghapusnya.
    uint8_t       *names = (uint8_t *)malloc(ext2->blockSize);
    Ext2Directory *dir = (Ext2Directory *)names;
    getDiskBytes((uint8_t *)dir, BLOCK_TO_LBA(ext2, 0, inode->blocks[0]),
                 ext2->blockSize / SECTOR_SIZE);
    int i = 0;
    while (((size_t)dir - (size_t)names) < ext2->blockSize) {
      if (dir->filenameLength > 2 || i > 1) {
        free(names);
        ret = ERR(ENOTEMPTY);
        goto cleanup;
      }
      if (dir->inode)
        i++;
      dir = (void *)((size_t)dir + dir->size);
    }
    free(names);
  }

  // cari orang tuanya
  char *parent = (char *)malloc(filenameLen + 1);
  memcpy(parent, filename, filenameLen + 1);
  for (int i = filenameLen; i >= 0; i--) {
    if (parent[i] == '/') {
      if (i != 0)
        parent[i] = '\0';
      parentLen = i;
      break;
    }
    parent[i] = '\0';
  }

  Ext2FoundObject *parentObj = 0;

  // shouldn't need symlinkResolve now since the upper one resolved
  uint32_t parentInodeNum =
      ext2TraversePath(ext2, parent, &parentObj, false, 0);
  assert(parentInodeNum && parentObj);

  Ext2Inode *parentInode = ext2InodeFetch(ext2, parentInodeNum);
  assert(parentInode && parentInode->permission & S_IFDIR);

  inode->hard_links--;
  if (inode->permission & S_IFDIR &&
      inode->hard_links == 1) { // hanya "." hal.
    // if we reached this point of the code, it shall be empty
    inode->hard_links = 0;
  }
  if (!inode->hard_links) {
    if (inode->permission & S_IFREG || inode->permission & S_IFDIR) {
      // berkas biasa, hapus isi (benar-benar hanya menandai mereka sebagai bebas)
      // Direktori kosong tetap memuat entri . dan ..
      Ext2LookupControl control = {0};
      ext2BlockFetchInit(ext2, &control);
      size_t i = 0;
      size_t blocksTakenUp = DivRoundUp(
          COMBINE_64(inode->size_high, inode->size), ext2->blockSize);
      while (true) {
        uint32_t block = ext2BlockFetch(ext2, inode, inodeNum, &control, i++);
        if (!block || i >= blocksTakenUp)
          break;

        uint32_t group = block / ext2->superblock.blocks_per_group;
        uint32_t index = block % ext2->superblock.blocks_per_group;
        ext2BlockDelete(ext2, group, index);
        // TODO: blok tidak langsung bebas
      }
      ext2BlockFetchCleanup(&control);
    }

    // sebelum menghapus, melakukan beberapa hal kewarasan
    inode->dtime = timerBootUnix + timerTicks / 1000; // dibutuhkan
    memset(&inode->blocks, 0, sizeof(inode->blocks));
    inode->num_sectors = 0;
    inode->size = 0;
    inode->size_high = 0;
    ext2InodeModifyM(ext2, inodeNum, inode);

    // singkirkan inode ini
    ext2InodeDelete(ext2, inodeNum);

    // jika ini direktori beritahu orang tua
    if (inode->permission & S_IFDIR) {
      parentInode->hard_links--;
      ext2InodeModifyM(ext2, parentInodeNum, parentInode);
    }
  } else {
    ext2InodeModifyM(ext2, inodeNum, inode);
  }

  // keep only the last part of filename, let's recycle parent
  memmove(parent, &filename[parentLen + 1], filenameLen - parentLen - 1);
  ret = ext2DirRemove(ext2, parentInode, parentInodeNum, parent,
                      filenameLen - parentLen - 1)
            ? 0
            : -1;
  free(parent);

  // hapus objek global
  spinlockAcquire(&ext2->LOCK_OBJECT);
  free(global->filename);
  assert(LinkedListRemove(&parentObj->inner, sizeof(Ext2FoundObject), global));
  spinlockRelease(&ext2->LOCK_OBJECT);

cleanup:
  if (inode)
    free(inode);
  spinlockCntWriteRelease(&ext2->WLOCK_GLOBAL_NOFD);
  return ret;
}

// todo: add nofd write locks here as well & do the mountPoint1 != mountPoint2
// untuk operasi perpindahan global / renames!
size_t ext2Link(MountPoint *mnt, char *filename, char *target,
                char **symlinkResolve, char **symlinkResolveTarget) {
  Ext2    *ext2 = EXT2_PTR(mnt->fsInfo);
  uint32_t inodeNum =
      ext2TraversePath(ext2, filename, 0, false, symlinkResolve);
  if (!inodeNum)
    return ERR(ENOENT);

  Ext2Inode *inode = ext2InodeFetch(ext2, inodeNum);
  if (!inode)
    return ERR(ENOENT);
  if (!(inode->permission & S_IFREG || inode->permission & S_IFDIR)) {
    free(inode);
    return ERR(EPERM);
  }

  char *targetDir = strdup(target);
  char *targetFilename = strrchr(targetDir, '/');
  if (!targetFilename) {
    free(inode);
    free(targetDir);
    return ERR(ENOENT);
  }
  *targetFilename = '\0'; // zero so targetDir works
  targetFilename++;       // targetFilename starts afterwards

  uint32_t targetDirInodeNum =
      ext2TraversePath(ext2, targetDir, 0, false, symlinkResolveTarget);
  if (!targetDirInodeNum) {
    free(inode);
    free(targetDir);
    return ERR(ENOENT);
  }

  Ext2Inode *targetDirInode = ext2InodeFetch(ext2, targetDirInodeNum);
  assert(targetDirInode->permission & S_IFDIR); // tidak memeriksa lagi

  // membuatnya sulit
  inode->hard_links++;
  ext2InodeModifyM(ext2, inodeNum, inode);

  // buat sebuah entri direktori
  uint8_t dirType = inode->permission & S_IFREG ? 1 : 2;
  ext2DirAllocate(ext2, targetDirInodeNum, targetDirInode, targetFilename,
                  strlength(targetFilename), dirType, inodeNum);

  // pembersihan
  free(inode);
  free(targetDirInode);
  free(targetDir);
  return 0;
}

VfsHandlers ext2Handlers = {.open = ext2Open,
                            .write = ext2Write,
                            .close = ext2Close,
                            .duplicate = ext2DuplicateNodeUnsafe,
                            .read = ext2Read,
                            .stat = ext2StatFd,
                            .getdents64 = ext2Getdents64,
                            .seek = ext2Seek,
                            .getFilesize = ext2GetFilesize,
                            .mmap = ext2Mmap};
