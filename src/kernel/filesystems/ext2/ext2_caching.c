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

void ext2CacheAddSecurely(MountPoint *mnt, Ext2FoundObject *global,
                          uint8_t *buff, size_t blockIndex, size_t blocks) {
  Ext2 *ext2 = EXT2_PTR(mnt->fsInfo);

  spinlockCntWriteAcquire(&global->WLOCK_CACHE);
  // menemukan sesuatu sebagai awal yang dekat
  Ext2CacheObject *entriTembolok = global->firstCacheObj;
  Ext2CacheObject *lastCaught = global->firstCacheObj;
  while (entriTembolok) {
    if (entriTembolok->blockIndex >= blockIndex &&
        entriTembolok->blockIndex < (blockIndex + blocks))
      break;
    lastCaught = entriTembolok;
    entriTembolok = entriTembolok->next;
  }
  if (!entriTembolok) {
    // well, we got no problems
    Ext2CacheObject *browse = global->firstCacheObj;
    bool             allAreSmaller = false;
    while (browse) {
      if (browse->blockIndex < blockIndex) {
        allAreSmaller = true;
        browse = browse->next;
      } else if (browse->blockIndex == blockIndex)
        assert(false); // hanya memeriksa di atas
      else { // itu benar-benar yang pertama yang lebih besar (datang setelah itu)
        browse = browse->prev;
        break;
      }
    }
    Ext2CacheObject *target = calloc(sizeof(Ext2CacheObject), 1);
    mnt->blocksCached += blocks;
    target->blockIndex = blockIndex;
    target->blocks = blocks;
    target->buff = buff;
    if (!global->firstCacheObj) { // sederhana, tidak ada akar
      global->firstCacheObj = target;
    } else if (browse) { // simple, all are smaller up to one which we use
      Ext2CacheObject *next = browse->next;
      browse->next = target;
      target->prev = browse;

      target->next = next;
      if (next)
        next->prev = target;
    } else if (allAreSmaller && lastCaught) {
      // semua mengarah ke akhir yang lebih kecil, tempat di akhir
      lastCaught->next = target;
      target->prev = lastCaught;
    } else if (!allAreSmaller) {
      // all leading to the end are bigger (browse is ->prev of first, hence
      // nol)
      target->next = global->firstCacheObj;
      global->firstCacheObj = target;
      if (target->next)
        target->next->prev = target;
    } else
      assert(false);
  } else {
    // we got a caching layer in that region already
    Ext2CacheObject *browse = entriTembolok;
    while (browse) {
      if (!(browse->blockIndex >= blockIndex &&
            browse->blockIndex < (blockIndex + blocks)))
        break;
      // memecahkan masalah:
      // untuk sekarang metode tercepat adalah untuk mencoba dan menghapusnya.
      VirtualFree(
          browse->buff,
          DivRoundUp((browse->blocks + 1) * ext2->blockSize, BLOCK_SIZE));
      mnt->blocksCached -= browse->blocks;

      Ext2CacheObject *next = browse->next;
      if (!browse->prev) {
        // objek pertama
        global->firstCacheObj = browse->next;
        if (global->firstCacheObj)
          global->firstCacheObj->prev = 0;
      } else {
        Ext2CacheObject *prev = browse->prev;
        prev->next = browse->next;
        if (browse->next)
          browse->next->prev = prev;
      }
      free(browse);
      browse = next;
    }

    // lanjutkan secara normal sekarang
    spinlockCntWriteRelease(&global->WLOCK_CACHE);
    ext2CacheAddSecurely(mnt, global, buff, blockIndex, blocks);
    return;
  }
  spinlockCntWriteRelease(&global->WLOCK_CACHE);
}

void ext2CachePush(Ext2 *ext2, Ext2OpenFd *fd) {
  // TODO: basis LRU dari unix timestamp dan semacam daemon
  // that is instead of the typical push-to-front ordering...
}
