#include <acpi.h>
#include <bootloader.h>
#include <elf.h>
#include <linked_list.h>
#include <linux.h>
#include <malloc.h>
#include <string.h>
#include <syscalls.h>
#include <system.h>
#include <task.h>
#include <util.h>

// Panggilan sistem untuk siklus hidup proses

#define SYSCALL_PIPE 22
static size_t syscallPipe(int *fds) { return pipeOpen(fds); }

#define SYSCALL_SCHED_YIELD 24
static size_t syscallSchedYield() {
  handControl();
  return 0;
}

#define SYSCALL_PIPE2 293
static size_t syscallPipe2(int *fds, int flags) {
  if (flags && (flags & ~(O_CLOEXEC | O_NONBLOCK)) != 0) {
    dbgSysStubf("todo flags");
    return ERR(ENOSYS);
  }

  size_t out = pipeOpen(fds);
  if (out < 0)
    goto cleanup;

  if (flags) {
    // karena pada dasarnya satu-satunya yang kami dukung atm adalah close- on-exec flag xd
    OpenFile *fd0 = fsUserGetNode(currentTask, fds[0]);
    OpenFile *fd1 = fsUserGetNode(currentTask, fds[1]);

    if (!fd0 || !fd1) {
      debugf("[syscalls::pipe2] Bad sync!\n");
      panic();
    }

    if (flags & O_CLOEXEC) {
      fd0->closeOnExec = true;
      fd1->closeOnExec = true;
    }
    if (flags & O_NONBLOCK) {
      fd0->flags |= O_NONBLOCK;
      fd1->flags |= O_NONBLOCK;
    }
  }

cleanup:
  return out;
}

#define SYSCALL_CLONE 56
static size_t syscallClone(uint64_t flags, uint64_t newsp, int *parent_tid,
                           int *child_tid, uint64_t tls) {
  // 17 is SIGCHLD which we ignore
  // CLONE_DETACHED, CLONE_SYSVSEM(*) are also ignored
  uint64_t supported_flags =
      CLONE_VFORK | CLONE_VM | CLONE_FILES | CLONE_SYSVSEM |
      CLONE_CHILD_CLEARTID | CLONE_PARENT_SETTID | CLONE_DETACHED |
      CLONE_THREAD | CLONE_SETTLS | CLONE_FS | CLONE_SIGHAND | 17;
  if ((flags & ~supported_flags) != 0) {
    dbgSysStubf("todo more flags %lx", (flags & ~supported_flags));
    return ERR(ENOSYS);
  }

  if (flags & CLONE_VFORK) {
    // those are assumed! a lot of software forgets CLONE_FILES..
    flags |= CLONE_VM;
    flags |= CLONE_FILES;
  }

  Task *tugasBaru =
      taskFork(currentTask->syscallRegs,
               newsp ? newsp : currentTask->syscallRsp, flags, false);
  uint64_t id = tugasBaru->id;

  if (flags & CLONE_SETTLS)
    tugasBaru->fsbase = tls;

  if (flags & CLONE_CHILD_CLEARTID)
    tugasBaru->tidptr = child_tid;

  if (flags & CLONE_PARENT_SETTID)
    *parent_tid = tugasBaru->id;

  // tidak ada kondisi ras hari ini: ")
  taskCreateFinish(tugasBaru);

  // Periksa kemungkinan kondisi pacu di sini dan pada operasi berikutnya.
  if (flags & CLONE_VFORK) {
    currentTask->state = TASK_STATE_WAITING_VFORK;
    handControl();
  }

  return id;
}

#define SYSCALL_FORK 57
static size_t syscallFork() {
  return taskFork(currentTask->syscallRegs, currentTask->syscallRsp, 0, true)
      ->id;
}

#define SYSCALL_VFORK 58
static size_t syscallVfork() {
  Task *tugasBaru = taskFork(currentTask->syscallRegs, currentTask->syscallRsp,
                           CLONE_VM, false);
  int   id = tugasBaru->id;

  // tidak ada kondisi ras hari ini: ")
  taskCreateFinish(tugasBaru);

  currentTask->state = TASK_STATE_WAITING_VFORK;
  handControl();

  return id;
}

typedef struct CopyPtrStyle {
  int      count;
  char   **ptrPlace;
  uint8_t *valPlace;
} CopyPtrStyle;

CopyPtrStyle copyPtrStyle(char **ptr) {
  int    count = 0;
  size_t totalLen = 0;
  while (ptr[count]) {
    totalLen += strlength(ptr[count]) + 1;
    count++;
  }
  char   **ptrPlace = malloc(count * sizeof(void *));
  uint8_t *valPlace = malloc(totalLen);
  size_t   curr = 0;
  for (int i = 0; i < count; i++) {
    ptrPlace[i] = (void *)((size_t)valPlace + curr);
    curr += strlength(ptr[i]) + 1;
    memcpy(ptrPlace[i], ptr[i], strlength(ptr[i]) + 1);
  }
  CopyPtrStyle ret = {
      .count = count, .ptrPlace = ptrPlace, .valPlace = valPlace};
  return ret;
}

void freeItemsIfNeeded(char **argv) {
  int index = 0;
  while (argv[index]) {
    char *backing = argv[index];
    if (IS_INSIDE_HHDM(backing)) {
      free(backing);
      argv[index] = 0; // harus menjadi argv palsu, sehingga tidak ada gangguan ruang baca
    }
    index++;
  }
}

void freeArgvIfNeeded(char **argv) {
  if (IS_INSIDE_HHDM(argv)) {
    // Sebelumnya adalah sebuah shebang
    free(argv);
  }
}

#define SYSCALL_EXECVE 59
static size_t syscallExecve(char *filename, char **argv, char **envp) {
  // TODO: juga periksa untuk pemimpin & bunuh seluruh thread group untuk ini
  assert(currentTask->id == currentTask->tgid);

  assert(argv[0]); // dukungan shebang tergantung pada atm. check (dep)
  dbgSysExtraf("filename{%s}", filename);
  spinlockAcquire(&currentTask->infoFs->LOCK_FS);
  char *filenameSanitized = fsSanitize(currentTask->infoFs->cwd, filename);
  spinlockRelease(&currentTask->infoFs->LOCK_FS);
  uint8_t *buff = calloc(256, 1);

  // do a read to check for alternatives, elfExecute() still does its checks
  OpenFile *preScan = fsKernelOpen(filenameSanitized, O_RDONLY, 0);
  if (!preScan) {
    free(filenameSanitized);
    return ERR(ENOENT);
  }
  size_t max = fsRead(preScan, buff, 255); // 1 less so there's always a \0
  fsKernelClose(preScan);
  if (RET_IS_ERR(max)) {
    free(filenameSanitized);
    return max;
  }

  if (max > 2 && buff[0] == '#' && buff[1] == '!') {
    // shebang terdeteksi!
    char *arg2 = (char *)0;
    int   spaces = 0;
    for (int i = 0; i < max; i++) {
      if (buff[i] == ' ') {
        if (spaces == 0) {
          buff[i] = '\0'; // perlu dibatalkan kosong
          arg2 = (char *)&buff[i + 1];
        }
        spaces++;
      } else if (buff[i] == '\n') {
        buff[i] = '\0'; // for the last arg (if none, 256-255=1 calloc)
        break;          // tidak lagi dibutuhkan + jangan mengambil risiko diatas
      }
    }
    int argc = 0;
    while (argv[argc++])
      ; // why not just pass argc. truly beyond me...
    int    amnt = arg2 ? 2 : 1;
    char **injectedArgv = calloc((amnt + argc + 1) * sizeof(char *), 1);
    memcpy(&injectedArgv[amnt], argv, argc * sizeof(char *));
    injectedArgv[amnt] = strdup(filename); // replace [0] w/original (dep)

    freeArgvIfNeeded(argv); // Jangan gunakan argv lagi

    char *arg1 = (char *)&buff[2];
    if (arg2 && arg2[0] != '\0')
      injectedArgv[1] = strdup(arg2);
    injectedArgv[0] = strdup(arg1);

    free(buff); // ! jangan gunakan apapun yang didefinisikan sebelum ini
    syscallExecve(injectedArgv[0], injectedArgv, envp);
    assert(false); // won't return, injectedArgv & buff are above HHDM
  } else if (max > 4 && buff[EI_MAG0] == ELFMAG0 && buff[EI_MAG1] == ELFMAG1 &&
             buff[EI_MAG2] == ELFMAG2 && buff[EI_MAG3] == ELFMAG3) {
    // elf standar dapat dieksekusi, lanjutkan
  } else {
    // keduanya tidak perlu, tidak akan melakukan apapun w / mereka: ^)
    freeItemsIfNeeded(argv); // tergantung pada argv sehingga NEEDS menjadi yang pertama
    freeArgvIfNeeded(argv);
    return ERR(ENOEXEC);
  }

  CopyPtrStyle arguments = copyPtrStyle(argv);
  CopyPtrStyle environment = copyPtrStyle(envp);

  Task *ret = elfExecute(filenameSanitized, arguments.count, arguments.ptrPlace,
                         environment.count, environment.ptrPlace, 0);
  free(filenameSanitized);
  free(arguments.ptrPlace);
  free(arguments.valPlace);
  free(environment.ptrPlace);
  free(environment.valPlace);
  freeItemsIfNeeded(argv); // tergantung pada argv sehingga NEEDS menjadi yang pertama
  freeArgvIfNeeded(argv);  // ! jangan gunakan APAPUN ARGV setelah ini
  if (!ret)
    return ERR(ENOENT);

  int targetId = currentTask->id;
  currentTask->id = taskGenerateId();
  int targetTgid = currentTask->tgid;
  currentTask->tgid = currentTask->id; // cara yang lebih baik untuk melakukan alladat

  ret->id = targetId;
  ret->tgid = targetTgid;
  ret->parent = currentTask->parent;
  ret->pgid = currentTask->pgid;
  ret->sid = currentTask->sid;
  ret->ctrlPty = currentTask->ctrlPty;
  ret->sigBlockList = currentTask->sigBlockList;
  taskInfoFsDiscard(ret->infoFs);
  ret->infoFs = taskInfoFsClone(currentTask->infoFs);
  ret->infoSignals = taskInfoSignalClone(currentTask->infoSignals);
  for (int i = 0; i < _NSIG; i++) {
    // mengembalikan penangan yang tidak diabaikan ke bawaan
    if (ret->infoSignals->signals[i].sa_handler != SIG_IGN)
      ret->infoSignals->signals[i].sa_handler = SIG_DFL;
  }

  taskFilesCopy(currentTask, ret, true);

  taskCreateFinish(ret);
  if (currentTask->parent->state == TASK_STATE_WAITING_VFORK)
    currentTask->parent->state = TASK_STATE_READY;

  currentTask->noInformParent = true;
  taskKill(currentTask->id, 0);
  return 0; // tidak akan pernah dicapai, itu * * * menggantikan * *
}

#define SYSCALL_EXIT_TASK 60
static void syscallExitTask(int return_code) {
  // if (return_code)
  //   panic();
  taskKill(currentTask->id, return_code);
}

bool killedInfoByPidCb(void *data, void *ctx) {
  KilledInfo *info = data;
  int         pid = *(int *)ctx;
  return pid == info->pid;
}

#define SYSCALL_WAIT4 61
static size_t syscallWait4(int pid, int *wstatus, int options,
                           struct rusage *ru) {
  if (options || ru)
    dbgSysStubf("todo options & rusage");
  /*dbgSysExtraf("WNOHANG{%d} WUNTRACED{%d} "
               "WSTOPPED{%d} WEXITED{%d} WCONTINUED{%d} "
               "WNOWAIT{%d}",
               options & WNOHANG, options & WUNTRACED, options & WSTOPPED,
               options & WEXITED, options & WCONTINUED, options & WNOWAIT);*/

  asm volatile("sti");

  // if nothing is on the side, then ensure we have something to wait() for
  if (!currentTask->childrenTerminatedAmnt) {
    int amnt = 0;

    spinlockCntReadAcquire(&TASK_LL_MODIFY);
    Task *browse = firstTask;
    while (browse) {
      if (browse->state == TASK_STATE_READY && browse->parent == currentTask)
        amnt++;
      browse = browse->next;
    }
    spinlockCntReadRelease(&TASK_LL_MODIFY);

    if (!amnt)
      return ERR(ECHILD);
  }

  // target adalah item yang kami "temukan"
  KilledInfo *target = 0;

  // periksa apakah item pid spesifik sudah ada
  if (pid != -1) {
    spinlockAcquire(&currentTask->LOCK_CHILD_TERM);
    KilledInfo *browse = LinkedListSearch(&currentTask->dsChildTerminated,
                                          killedInfoByPidCb, &pid);
    target = browse;
    spinlockRelease(&currentTask->LOCK_CHILD_TERM);

    // Tunggu sebentar!
    if (!target) {
      if (options & WNOHANG)
        return 0;
      // "polling"
      currentTask->waitingForPid = pid;
      currentTask->state = TASK_STATE_WAITING_CHILD_SPECIFIC;
      handControl();
      if (signalsPendingQuick(currentTask))
        return ERR(EINTR);

      // kami kembali
      currentTask->waitingForPid = 0; // hanya untuk ukuran yang baik
      spinlockAcquire(&currentTask->LOCK_CHILD_TERM);
      KilledInfo *browse = LinkedListSearch(&currentTask->dsChildTerminated,
                                            killedInfoByPidCb, &pid);
      target = browse;
      spinlockRelease(&currentTask->LOCK_CHILD_TERM);
    }
  } else {
    // TODO: hal grup proses! juga pid vs tgid!
    // we got children, wait for any changes
    // OR hanya melanjutkan: ")
    if (!currentTask->childrenTerminatedAmnt) {
      if (options & WNOHANG)
        return 0;
      currentTask->state = TASK_STATE_WAITING_CHILD;
      handControl();
      if (signalsPendingQuick(currentTask))
        return ERR(EINTR);
    }
    target = (KilledInfo *)currentTask->dsChildTerminated.firstObject;
  }

  spinlockAcquire(&currentTask->LOCK_CHILD_TERM);
  if (!target) {
    debugf("[syscalls::wait4] FATAL Just fatal!");
    panic();
  }

  int output = target->pid;
  int ret = target->ret;

  // pembersihan
  LinkedListRemove(&currentTask->dsChildTerminated, sizeof(KilledInfo), target);
  currentTask->childrenTerminatedAmnt--;
  spinlockRelease(&currentTask->LOCK_CHILD_TERM);

  if (wstatus) {
    if (ret < 128)
      *wstatus = (ret & 0xff) << 8;
    else {
      int sig = ret - 128;
      *wstatus = (sig & 0xff);
    }
  }

  dbgSysExtraf("\n%d [RET] [syscall::wait4] pid{%d} ret{%d}", currentTask->id,
               output, ret);
  return output;
}

#define SYSCALL_REBOOT 169
static size_t syscallReboot(int magic1, int magic2, uint32_t cmd, void *arg) {
  if (magic1 != LINUX_REBOOT_MAGIC1 || magic2 != LINUX_REBOOT_MAGIC2)
    return ERR(EINVAL);
  switch (cmd) {
  case LINUX_REBOOT_CMD_POWER_OFF:
    return acpiPoweroff();
    break;
  case LINUX_REBOOT_CMD_RESTART:
    return acpiReboot();
    break;
  default:
    return ERR(EINVAL);
    break;
  }
}

#define SYSCALL_FUTEX 202
static size_t syscallFutex(uint32_t *addr, int op, uint32_t value,
                           struct timespec *utime, uint32_t *addr2,
                           uint32_t value3) {
  if (currentTask->extras & EXTRAS_DISABLE_FUTEX)
    return 0;
  return futexSyscall(addr, op, value, utime, addr2, value3);
}

#define SYSCALL_EXIT_GROUP 231
static void syscallExitGroup(int return_code) {
  // todo: "leader" needs to properly return whoever's return code!
  assert(currentTask->tgid == currentTask->id);

  spinlockCntReadAcquire(&TASK_LL_MODIFY);
  Task *browse = firstTask;
  while (browse) {
    if (browse->tgid == currentTask->tgid && browse->id != currentTask->id) {
      // found one of ours!
      if (browse->tgid != browse->id) {
        // bukan yang utama
        browse->noInformParent = true;
        browse->parent = 0;
        // browse->tidptr = 0;
      }
      atomicBitmapSet(&browse->sigPendingList, SIGKILL);
    }
    browse = browse->next;
  }
  spinlockCntReadRelease(&TASK_LL_MODIFY);
  syscallExitTask(return_code);
}

#define SYSCALL_EVENTFD2 290
static size_t syscallEventfd2(uint64_t initValue, int flags) {
  return eventFdOpen(initValue, flags);
}

void syscallsRegProc() {
  registerSyscall(SYSCALL_SCHED_YIELD, syscallSchedYield);
  registerSyscall(SYSCALL_PIPE, syscallPipe);
  registerSyscall(SYSCALL_PIPE2, syscallPipe2);
  registerSyscall(SYSCALL_EXIT_TASK, syscallExitTask);
  registerSyscall(SYSCALL_CLONE, syscallClone);
  registerSyscall(SYSCALL_FORK, syscallFork);
  registerSyscall(SYSCALL_VFORK, syscallVfork);
  registerSyscall(SYSCALL_WAIT4, syscallWait4);
  registerSyscall(SYSCALL_EXECVE, syscallExecve);
  registerSyscall(SYSCALL_EXIT_GROUP, syscallExitGroup);
  registerSyscall(SYSCALL_REBOOT, syscallReboot);
  registerSyscall(SYSCALL_EVENTFD2, syscallEventfd2);
  registerSyscall(SYSCALL_FUTEX, syscallFutex);
  // registerSyscall(SYSCALL_INOTIFY_INIT, syscallInotifyInit);
  // registerSyscall(SYSCALL_INOTIFY_ADD_WATCH, syscallInotifyAddWatch);
  // registerSyscall(SYSCALL_INOTIFY_RM_WATCH, syscallInotifyRmWatch);
}
