#include <bootloader.h>
#include <gdt.h>
#include <isr.h>
#include <malloc.h>
#include <paging.h>
#include <schedule.h>
#include <syscalls.h>
#include <system.h>
#include <task.h>
#include <timer.h>
#include <util.h>
#include <vmm.h>

// Penjadwalan tugas berdasarkan interupsi pewaktu
// Copyright (C) 2024 Panagiotis

#define SCHEDULE_DEBUG 0

extern TSSPtr *tssPtr;

void schedule(uint64_t rsp) {
  if (!tasksInitiated)
    return;

  // mencoba untuk menemukan tugas berikutnya
  AsmPassedInterrupt *cpu = (AsmPassedInterrupt *)rsp;
  Task               *next = currentTask->next;
  if (!next)
    next = firstTask;

  int fullRun = 0;
  while (next->state != TASK_STATE_READY) {
    if (signalsRevivableState(next->state) && signalsPendingQuick(next)) {
      // kembali ke penangan syscall yang mengembalikan -EINTR (& menangani sinyal)
      assert(next->registers.cs & GDT_KERNEL_CODE);
      next->extras |= EXTRAS_INVOLUTARY_WAKEUP;
      next->forcefulWakeupTimeUnsafe = 0; // dibutuhkan
      next->state = TASK_STATE_READY;
      break;
    }
    if (next->forcefulWakeupTimeUnsafe &&
        next->forcefulWakeupTimeUnsafe <= timerTicks) {
      // tidak ada balapan! tugas harus sudah ditangguhkan untuk berakhir di sini
      next->state = TASK_STATE_READY;
      next->extras |= EXTRAS_INVOLUTARY_WAKEUP;
      next->forcefulWakeupTimeUnsafe = 0;
      // ^ di sini untuk menghindari gangguan dengan status masa depan
      break;
    }
    next = next->next;
    if (!next) {
      fullRun++;
      if (fullRun > 2)
        break;
      next = firstTask;
    }
  }

  // tak ditemukan tugas
  if (!next)
    next = dummyTask;

  Task *old = currentTask;

  currentTask = next;

  if (old->state != TASK_STATE_READY && old->spinlockQueueEntry) {
    // taskSpinlockExit(). maybe also todo on exit cleanup
    spinlockRelease(old->spinlockQueueEntry);
    old->spinlockQueueEntry = 0;
  }

  if (!next->kernel_task) {
    // per- proses penghitung
    uint64_t rtAt = atomicRead64(&next->infoSignals->itimerReal.at);
    uint64_t rtReset = atomicRead64(&next->infoSignals->itimerReal.reset);
    if (rtAt && rtAt <= timerTicks) {
      // berikan sinyal
      atomicBitmapSet(&next->sigPendingList, SIGALRM);
      if (!rtReset)
        atomicWrite64(&next->infoSignals->itimerReal.at, 0);
      else
        atomicWrite64(&next->infoSignals->itimerReal.at, timerTicks + rtReset);
    }
  }

#if SCHEDULE_DEBUG
  // if (old->id != 0 || next->id != 0)
  debugf("[scheduler] Switching context: id{%d} -> id{%d}\n", old->id,
         next->id);
  debugf("cpu->usermode_rsp{%lx} rip{%lx} fsbase{%lx} gsbase{%lx}\n",
         next->registers.usermode_rsp, next->registers.rip, old->fsbase,
         old->gsbase);
#endif

  // Sebelum melakukan sesuatu, menangani sinyal apapun
  if (!next->kernel_task && !(next->registers.cs & GDT_KERNEL_CODE)) {
    signalsPendingHandleSched(next);
    if (next->state == TASK_STATE_SIGKILLED) { // tewas dalam proses
      currentTask = old;
      return schedule(rsp);
    }
  }

  // Change TSS rsp0 (software multitasking)
  tssPtr->rsp0 = next->whileTssRsp;
  threadInfo.syscall_stack = next->whileSyscallRsp;

  // Simpan MSRIDs (sangat tidak yakin)
  // old->fsbase = rdmsr(MSRID_FSBASE);
  // old->gsbase = rdmsr(MSRID_GSBASE);

  // Terapkan MSRIDs baru
  wrmsr(MSRID_FSBASE, next->fsbase);
  wrmsr(MSRID_GSBASE, next->gsbase);
  wrmsr(MSRID_KERNEL_GSBASE, (size_t)&threadInfo);

  // Simpan register generik (dan bukan)
  memcpy(&old->registers, cpu, sizeof(AsmPassedInterrupt));

  // Terapkan register generik baru (dan bukan) (tidak diperlukan!)
  // memcpy(cpu, &next->registers, sizeof(AsmPassedInterrupt));

  // Terapkan pagetable (tidak diperlukan!)
  // ChangePageDirectoryUnsafe(next->pagedir);

  // Simpan status FPU yang sesuai
  if (!old->kernel_task) {
    asm volatile(" fxsave %0 " ::"m"(old->fpuenv));
    asm("stmxcsr (%%rax)" : : "a"(&old->mxcsr));
  }

  if (!next->kernel_task) {
    asm volatile(" fxrstor %0 " ::"m"(next->fpuenv));
    asm("ldmxcsr (%%rax)" : : "a"(&next->mxcsr));
  }

  // Membersihkan setiap tugas lama ditinggalkan mati (tidak diperlukan!)
  // if (old->state == TASK_STATE_DEAD)
  //   taskKillCleanup(old);

  // Put next task's registers in tssRsp
  AsmPassedInterrupt *iretqRsp =
      (AsmPassedInterrupt *)(next->whileTssRsp - sizeof(AsmPassedInterrupt));
  memcpy(iretqRsp, &next->registers, sizeof(AsmPassedInterrupt));

  // Pass off control ke perakitan kami finalisasi kode yang:
  //   - uses the tssRsp to iretq (give control back)
  // - Menerapkan kontes baru
  // - Membersihkan tugas lama yang terbunuh (jika perlu)
  // .. Pada dasarnya menggantikan semua (tidak diperlukan!) hal
  uint64_t *pagedir =
      next->pagedirOverride ? next->pagedirOverride : next->infoPd->pagedir;
  ChangePageDirectoryFake(pagedir);
  // ^ just for globalPagedir to update (note potential race cond)
  asm_finalize((size_t)iretqRsp, VirtualToPhysical((size_t)pagedir));
}
