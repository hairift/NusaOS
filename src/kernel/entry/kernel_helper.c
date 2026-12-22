#include <console.h>
#include <dev.h>
#include <kernel_helper.h>
#include <nic_controller.h>
#include <paging.h>
#include <poll.h>
#include <system.h>
#include <task.h>
#include <types.h>
#include <util.h>
#include <vmm.h>

// Titik masuk utas pembantu kernel
// Ini akan membantu membersihkan proses, mengelola jaringan, dll
// Sinkronisasi operasi kernel dengan spinlock
// Copyright (C) 2024 Panagiotis

Task *netHelperTask = 0;

void helperNet() {
  while (true) {
    if (netQueueRead == netQueueWrite) {
      // kosong: p
      return;
    }

    handlePacket(netQueue[netQueueRead].nic, netQueue[netQueueRead].buff,
                 netQueue[netQueueRead].packetLength);
    netQueueRead = (netQueueRead + 1) % QUEUE_MAX;
  }
}

void helperReaper() {
  spinlockAcquire(&LOCK_REAPER);
  if (reaperTask) {
    if (reaperTask->state == TASK_STATE_SIGKILLED)
      taskKill(reaperTask->id, 128 + reaperTask->tmpRecV);
    if (reaperTask->state != TASK_STATE_DEAD)
      goto end;

    // we have a task to kill!
    taskFreeChildren(reaperTask); // bebaskan anak-anak

    // stack bebas
    size_t stackSize = USER_STACK_PAGES * BLOCK_SIZE;
    void  *tssRsp = (void *)(reaperTask->whileTssRsp - stackSize);
    void  *syscallRsp = (void *)(reaperTask->whileSyscallRsp - stackSize);
    VirtualFree(tssRsp, USER_STACK_PAGES);
    VirtualFree(syscallRsp, USER_STACK_PAGES);

    // informasi bebas dibagi
    taskInfoFsDiscard(reaperTask->infoFs);

    // interupsi pemanggilan simbolik
    TaskSysInterrupted *intrBrowse =
        (TaskSysInterrupted *)reaperTask->dsSysIntr.firstObject;
    while (intrBrowse) {
      TaskSysInterrupted *next = (TaskSysInterrupted *)intrBrowse->_ll.next;
      free(next); // cepat n kotor
      intrBrowse = next;
    }

    // bebaskan tugas sekarang bahwa itu aman
    taskListDestroy(reaperTask);

    // TODO: bebas () tugas dalam sebuah manner. juga mengimplementasikan beberapa sistem untuk
    // editing the global LL without race conditions
    // (*) tergantung: tugas pemblokiran, watchlist, task adding, forking, dsb.

    // akan membutuhkan sistem yang baik untuk itu jadi mungkin menunda ke ketika multithreading
    // diimplementasikan!

    // selesai! terus mendengarkan
    reaperTask = 0;
  }

end:
  spinlockRelease(&LOCK_REAPER);
}

// TODO: menemukan alternatif lebih bersih untuk ini dan untuk bantuan kernel sebagai keseluruhan
void helperVolatilePoll() {
  if (!consoleDisabled) // kernel io
    pollInstanceRing(69, EPOLLIN);
  for (int i = 0; i < lastInputEvent; i++) {
    if (atomicRead64(&devInputEvents[i].deviceEvents.readPtr) !=
        atomicRead64(&devInputEvents[i].deviceEvents.writePtr))
      pollInstanceRing((size_t)&devInputEvents[i], EPOLLIN);
  }
}

void kernelHelpEntry() {
  while (true) {
    helperNet();
    helperReaper();
    helperVolatilePoll();

    handControl();
  }
}

void initiateKernelThreads() {
  netHelperTask = taskCreateKernel((size_t)kernelHelpEntry, 0);
  taskNameKernel(netHelperTask, helperCmdline, sizeof(helperCmdline));
}
