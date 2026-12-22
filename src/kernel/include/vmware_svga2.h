#include "pci.h"
#include "types.h"

#ifndef VMWARE_SVGA_II_H
#define VMWARE_SVGA_II_H

void initiateVMWareSvga2(PCIdevice *device);

#define SVGA_INDEX 0
#define SVGA_VALUE 1
#define SVGA_BIOS 2
#define SVGA_IRQSTATUS 8

typedef struct VMWareSvga {
  bool   exists;
  size_t base;

  uint32_t *fifo;
} VMWareSvga;

#define SVGA_REG_ID 0         // register yang digunakan untuk negociate ID spesifikasi
#define SVGA_REG_ENABLE 1     // set tanda ketika perangkat harus memasukkan mode SVGA
#define SVGA_REG_WIDTH 2      // lebar layar saat ini
#define SVGA_REG_HEIGHT 3     // Tinggi layar saat ini
#define SVGA_REG_MAX_WIDTH 4  // lebar layar yang didukung maksimum
#define SVGA_REG_MAX_HEIGHT 5 // maksimum didukung tinggi layar
#define SVGA_REG_DEPTH 6
#define SVGA_REG_BPP 7 // bit layar saat ini per piksel
#define SVGA_REG_PSEUDOCOLOR 8
#define SVGA_REG_RED_MASK 9
#define SVGA_REG_GREEN_MASK 10
#define SVGA_REG_BLUE_MASK 11
#define SVGA_REG_BYTES_PER_LINE 12
#define SVGA_REG_FB_START 13  // alamat dalam memori sistem dari buffer frame
#define SVGA_REG_FB_OFFSET 14 // ofset dalam framebuffer ke data pixel terlihat
#define SVGA_REG_VRAM_SIZE 15 // ukuran dari RAM video
#define SVGA_REG_FB_SIZE 16   // ukuran dari buffer frame
#define SVGA_REG_CAPABILITIES 17 // kemampuan perangkat
#define SVGA_REG_FIFO_START 18   // alamat dalam memori sistem dari FIFO
#define SVGA_REG_FIFO_SIZE 19    // Ukuran FIFO
#define SVGA_REG_CONFIG_DONE 20  // tanda untuk mengaktifkan operasi FIFO
#define SVGA_REG_SYNC 21         // flag set oleh driver untuk flush FIFO perubahan
#define SVGA_REG_BUSY 22         // flag set oleh FIFO ketika diproses

#define SVGA_FIFO_MIN 0      // awal dari antrian perintah
#define SVGA_FIFO_MAX 1      // akhir dari antrian perintah
#define SVGA_FIFO_NEXT_CMD 2 // perintah selanjutnya (ofset dalam bytes)
#define SVGA_FIFO_STOP 3     // todo: explain what SVGA_FIFO_STOP does

#define SVGA_GUEST_OS_BASE 0x5000

#define SVGA_GUEST_OS_DOS (SVGA_GUEST_OS_BASE + 1)
#define SVGA_GUEST_OS_WIN31 (SVGA_GUEST_OS_BASE + 2)
#define SVGA_GUEST_OS_WINDOWS95 (SVGA_GUEST_OS_BASE + 3)
#define SVGA_GUEST_OS_WINDOWS98 (SVGA_GUEST_OS_BASE + 4)
#define SVGA_GUEST_OS_WINDOWSME (SVGA_GUEST_OS_BASE + 5)
#define SVGA_GUEST_OS_NT (SVGA_GUEST_OS_BASE + 6)
#define SVGA_GUEST_OS_WIN2000 (SVGA_GUEST_OS_BASE + 7)
#define SVGA_GUEST_OS_LINUX (SVGA_GUEST_OS_BASE + 8)
#define SVGA_GUEST_OS_OS2 (SVGA_GUEST_OS_BASE + 9)
#define SVGA_GUEST_OS_OTHER (SVGA_GUEST_OS_BASE + 10)
#define SVGA_GUEST_OS_FREEBSD (SVGA_GUEST_OS_BASE + 11)
#define SVGA_GUEST_OS_WHISTLER (SVGA_GUEST_OS_BASE + 12)

#endif
