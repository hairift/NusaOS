#include <ahci.h>
#include <limine.h>

// ISO membawa satu volume Ext2. Simpan alamat sebelum pengaturan halaman.
static volatile struct limine_module_request permintaan = {
    .id = LIMINE_MODULE_REQUEST, .revision = 0};
static uint8_t *volume;
static size_t panjangVolume;

bool siapkanVolume(void) {
  if (!permintaan.response || !permintaan.response->module_count)
    return false;
  struct limine_file *modul = permintaan.response->modules[0];
  volume = modul->address;
  panjangVolume = modul->size;
  if (!volume || panjangVolume < 2048 || volume[1080] != 0x53 ||
      volume[1081] != 0xef)
    panic();
  return true;
}
#include <disk.h>
#include <malloc.h>
#include <system.h>
#include <util.h>

// Pengelola media penyimpanan
// Copyright (C) 2022 Panagiotis

uint16_t mbr_partition_indexes[] = {MBR_PARTITION_1, MBR_PARTITION_2,
                                    MBR_PARTITION_3, MBR_PARTITION_4};

bool openDisk(uint32_t disk, uint8_t partition, mbr_partition *out) {
  if (volume) {
    *out = (mbr_partition){.type = 0x83, .sector_count = panjangVolume / SECTOR_SIZE};
    return disk == 0 && partition == 1;
  }
  if (partition >= 4)
    return false;
  uint8_t *dataMentah = (uint8_t *)malloc(SECTOR_SIZE);
  getDiskBytes(dataMentah, 0x0, 1);
  bool ret = validateMbr(dataMentah);
  if (!ret)
    return false;
  memcpy(out, (void *)((size_t)dataMentah + mbr_partition_indexes[partition]),
         sizeof(mbr_partition));
  free(dataMentah);
  return true;
}

bool validateMbr(uint8_t *mbrSector) {
  return mbrSector[510] == 0x55 && mbrSector[511] == 0xaa;
}

bool diskBytesCb(void *data, void *ctx) {
  PCI *browse = data;
  return browse->driver == PCI_DRIVER_AHCI && ((ahci *)browse->extra)->sata;
}

void diskBytes(uint8_t *alamatTujuan, uint32_t LBA, uint32_t sector_count,
               bool write) {
  // Periksa seluruh rentang sebelum menyalin. Jangan teruskan ke SATA.
  if (volume) {
    size_t awal = (size_t)LBA * SECTOR_SIZE;
    size_t jumlah = (size_t)sector_count * SECTOR_SIZE;
    if (awal > panjangVolume || jumlah > panjangVolume - awal)
      panic();
    if (write)
      memcpy(volume + awal, alamatTujuan, jumlah);
    else
      memcpy(alamatTujuan, volume + awal, jumlah);
    return;
  }

  PCI *browse = LinkedListSearch(&dsPCI, diskBytesCb, 0);

  if (!browse) {
    memset(alamatTujuan, 0, sector_count * SECTOR_SIZE);
    return;
  }

  ahci *target = (ahci *)browse->extra;
  int   pos = 0;
  while (!(target->sata & (1 << pos)))
    pos++;

  (write ? ahciWrite : ahciRead)(target, pos, &target->mem->ports[pos], LBA, 0,
                                 sector_count, alamatTujuan);
}

// TODO: dukung akses serentak.
force_inline void diskBytesMax(uint8_t *alamatTujuan, uint32_t LBA,
                               size_t sector_count, bool write) {
  int jumlahPrdt = AHCI_PRDTS;

  if (!IS_ALIGNED((size_t)alamatTujuan, 0x1000))
    jumlahPrdt--; // Sisakan satu entri untuk awal yang tidak sejajar.

  // Rumus: (bytesPerPRDT * PRDTamnt) / SECTOR_SIZE
  //                (    4MiB     *     8   ) /     512
  size_t max = (AHCI_BYTES_PER_PRDT * jumlahPrdt) / SECTOR_SIZE;

  size_t chunks = sector_count / max;
  size_t remainder = sector_count % max;
  if (chunks)
    for (size_t i = 0; i < chunks; i++)
      diskBytes(alamatTujuan + i * max * SECTOR_SIZE, LBA + i * max, max,
                write);

  if (remainder)
    diskBytes(alamatTujuan + chunks * max * SECTOR_SIZE, LBA + chunks * max,
              remainder, write);

}

void getDiskBytes(uint8_t *alamatTujuan, uint32_t LBA, size_t sector_count) {
  return diskBytesMax(alamatTujuan, LBA, sector_count, false);
}

void setDiskBytes(const uint8_t *alamatTujuan, uint32_t LBA,
                  size_t sector_count) {
  // Antarmuka disk menggunakan penunjuk yang sama untuk baca dan tulis.
  uint8_t *alamatTulis = (uint8_t *)((size_t)alamatTujuan);
  return diskBytesMax(alamatTulis, LBA, sector_count, true);
}
