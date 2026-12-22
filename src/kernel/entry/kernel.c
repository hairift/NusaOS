#include <acpi.h>
#include <bootloader.h>
#include <console.h>
#include <disk.h>
#include <elf.h>
#include <fakefs.h>
#include <fastSyscall.h>
#include <fb.h>
#include <gdt.h>
#include <idt.h>
#include <isr.h>
#include <kb.h>
#include <kernel_helper.h>
#include <limine.h>
#include <malloc.h>
#include <md5.h>
#include <mouse.h>
#include <nic_controller.h>
#include <paging.h>
#include <pci.h>
#include <pmm.h>
#include <psf.h>
#include <rtc.h>
#include <serial.h>
#include <shell.h>
#include <string.h>
#include <sys.h>
#include <syscalls.h>
#include <system.h>
#include <task.h>
#include <testing.h>
#include <timer.h>
#include <util.h>
#include <vga.h>
#include <vmm.h>

// Titik masuk kernel
// Copyright (C) 2024 Panagiotis

static volatile LIMINE_BASE_REVISION(2);
void _start(void) {
  systemDiskInit = false;

  if (LIMINE_BASE_REVISION_SUPPORTED == false)
    panic();

  initiateSerial();
  initialiseBootloaderParser();
  bool dariISO = siapkanVolume();

  // Limine menyiapkan penyangga layar sebelum pengaturan halaman.
  initiateVGA();
  initiateConsole();
  clearScreen();

  // Kedua pengelola memori dapat dimulai sebelum pengaturan halaman.
  initiatePMM();
  initiateVMM();

  initiateGDT();
  LinkedListInit(&dsIrqHandler, sizeof(irqHandler));
  initiateACPI(); // Diperlukan saat mengatur APIC.
  initiateISR();
  initiatePaging();

  debugf("\n====== REACHED SYSTEM ======\n");
  initiateApicTimer(); // Tetikus membutuhkan pewaktu.
  LinkedListInit(&dsMountPoint, sizeof(MountPoint));
  fsMount("/dev/", CONNECTOR_DEV, 0, 0); // Digunakan oleh tetikus dan papan ketik.
  initiateKb();
  initiateMouse();
  // Operasi sistem berkas memerlukan tugas aktif.
  initiateTasks();
  initiateKernelThreads();
  initiateNetworking();
  initiatePCI();
  fsMount("/", CONNECTOR_AHCI, 0, 1);
  if (!dariISO)
    fsMount("/boot/", CONNECTOR_AHCI, 0, 0);
  fsMount("/sys/", CONNECTOR_SYS, 0, 0);
  fsMount("/proc/", CONNECTOR_PROC, 0, 0);

  // Gunakan fon pilihan pengguna jika tersedia.
  psfLoadFromFile(DEFAULT_FONT_PATH);

  initiateSyscallInst();
  initiateSyscalls();

  initiateSSE();


  testingInit();

  if (!systemDiskInit)
    printf("Peringatan: disk sistem tidak ditemukan!\n");

  printf("=========================================\n");
  printf("==      NusaOS 0.2  |  Komodo          ==\n");
  printf("==      Copyright MalwarePad 2025      ==\n");
  printf("=========================================\n\n");

  char *argumen[] = {"/bin/bash", "/etc/mulai"};
  run(argumen[0], true, 2, argumen);
  while (1)
    run("/bin/bash", true, 0, 0);
  launch_shell(0);
  panic();
}
