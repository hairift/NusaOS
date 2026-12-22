#include <netqueue.h>
#include <nic_controller.h>
#include <timer.h>

// Antrean paket untuk memisahkan pekerjaan pengandar dari pemrosesan jaringan
// Copyright (C) 2025 Panagiotis

void netQueueMainCb(void *data, void *ctx) {
  netQueueItem *item = data;
  if (item->callback) {
    spinlockRelease(&LOCK_LL_NET_QUEUE);
    item->callback(item);
    spinlockAcquire(&LOCK_LL_NET_QUEUE);
  }
}

// setiap sekali-sekali memiliki ini dijalankan untuk memeriksa berbagai negara bagian, mempertahankan
// Periksa batas waktu dan kebutuhan pengiriman ulang.
void helperNetQueue() {
  spinlockAcquire(&LOCK_LL_NET_QUEUE);
  LinkedListTraverse(&dsNetQueue, netQueueMainCb, 0);
  spinlockRelease(&LOCK_LL_NET_QUEUE);
}

// MAKE SURE YOU LOCK BEFORE USING THIS!
netQueueItem *netQueueAllocateM(netQueueComp component, void *nic) {
  netQueueItem *item = LinkedListAllocate(&dsNetQueue, sizeof(netQueueItem));
  item->component = component;
  item->unixTime = timerTicks;
  item->task = currentTask;
  item->nic = nic;
  return item;
}
