#include <disk.h>
#include <ext2.h>
#include <fat32.h>
#include <malloc.h>
#include <poll.h>
#include <string.h>
#include <syscalls.h>
#include <system.h>
#include <task.h>
#include <unixSocket.h>
#include <util.h>
#include <vfs.h>

// Pemeriksaan kesiapan operasi berkas melalui poll
// Copyright (C) 2025 Panagiotis

// TODO: berpikir ini melalui rentang pasangan di lebih dari satu fd (memikirkan
// pipes dengan baca / tulis berakhir, dsb)
void fsInformReady(OpenFile *fd, int epollEvents) {
  // spinlockAcquire(&fd->LOCK_POLL);
  // do nothing
  // spinlockRelease(&fd->LOCK_POLL);
}
