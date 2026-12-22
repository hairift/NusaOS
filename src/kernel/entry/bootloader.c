#include <bootloader.h>
#include <limine.h>
#include <system.h>

// Baca informasi awal dari Limine.
// Copyright (C) 2024 Panagiotis

static volatile struct limine_paging_mode_request mintaHalaman = {
    .id = LIMINE_PAGING_MODE_REQUEST,
    .revision = 0,
    .mode = LIMINE_PAGING_MODE_X86_64_4LVL};

static volatile struct limine_kernel_address_request mintaKernel = {
    .id = LIMINE_KERNEL_ADDRESS_REQUEST, .revision = 0};

static volatile struct limine_hhdm_request mintaPemetaan = {
    .id = LIMINE_HHDM_REQUEST, .revision = 0};

static volatile struct limine_memmap_request mintaMemori = {
    .id = LIMINE_MEMMAP_REQUEST, .revision = 0};

static volatile struct limine_smp_request mintaProsesor = {
    .id = LIMINE_SMP_REQUEST, .revision = 0};

static volatile struct limine_rsdp_request mintaRsdp = {
    .id = LIMINE_RSDP_REQUEST, .revision = 0};

void initialiseBootloaderParser() {
  // Mode pengalamatan halaman
  struct limine_paging_mode_response *modeHalaman =
      mintaHalaman.response;
  if (modeHalaman->mode != LIMINE_PAGING_MODE_X86_64_4LVL) {
    debugf("[paging] We explicitly asked for level 4 paging!\n");
    panic();
  }

  // Pemetaan langsung memori fisik di ruang alamat atas
  struct limine_hhdm_response *pemetaan = mintaPemetaan.response;
  bootloader.hhdmOffset = pemetaan->offset;

  // Alamat kernel
  struct limine_kernel_address_response *lokasiKernel = mintaKernel.response;
  bootloader.kernelVirtBase = lokasiKernel->virtual_base;
  bootloader.kernelPhysBase = lokasiKernel->physical_base;

  // Peta memori
  struct limine_memmap_response *petaMemori = mintaMemori.response;
  bootloader.mmEntries = petaMemori->entries;
  bootloader.mmEntryCnt = petaMemori->entry_count;

  // Jumlah memori
  bootloader.mmTotal = 0;
  for (int i = 0; i < petaMemori->entry_count; i++) {
    struct limine_memmap_entry *entry = petaMemori->entries[i];
    // entry->type != LIMINE_MEMMAP_FRAMEBUFFER &&
    if (entry->type != LIMINE_MEMMAP_RESERVED)
      bootloader.mmTotal += entry->length;
  }

  // SMP
  struct limine_smp_response *infoProsesor = mintaProsesor.response;
  bootloader.smp = infoProsesor;

  // Indeks inti pemula
  bootloader.smpBspIndex = (uint64_t)(-1);
  for (int i = 0; i < infoProsesor->cpu_count; i++) {
    struct limine_smp_info *entry = infoProsesor->cpus[i];
    if (entry->lapic_id == infoProsesor->bsp_lapic_id)
      bootloader.smpBspIndex = i;
  }
  if (bootloader.smpBspIndex == (uint64_t)(-1)) {
    debugf("[bootloader] Couldn't find bootstrap core!\n");
    panic();
  }

  // RSDP
  // todo: revision >= 3 and it's not virtual!
  struct limine_rsdp_response *infoRsdp = mintaRsdp.response;
  bootloader.rsdp = (size_t)infoRsdp->address - bootloader.hhdmOffset;
}
