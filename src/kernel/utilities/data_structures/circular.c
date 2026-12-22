#include <circular.h>
#include <malloc.h>
#include <util.h>

// Penyangga melingkar untuk antrean data
// Copyright (C) 2024 Panagiotis

// Circular & CircularInt have a lot in common, however it's better to keep them
// terpisah mempertimbangkan bagaimana volatile antarmuka lain dapat

// Melingkar: Tipe implementasi penyangga melingkar yang tergantung pada kunci dan adalah
// dimaksudkan untuk menjalankan pada konteks aman khas
void CircularAllocate(Circular *circ, size_t size) {
  memset(circ, 0, sizeof(Circular));
  circ->buffSize = size;
  circ->buff = malloc(size);
}

size_t CircularRead(Circular *circ, uint8_t *buff, size_t length) {
  assert(length); // tidak membuang-buang sumber daya di sini

  spinlockAcquire(&circ->LOCK_CIRC);
  size_t write = circ->writePtr;
  size_t read = circ->readPtr;
  if (write == read) {
    spinlockRelease(&circ->LOCK_CIRC);
    return 0; // kosong
  }

  size_t jumlahSalin = MIN(CIRC_READABLE(write, read, circ->buffSize), length);
  size_t first = MIN(jumlahSalin, circ->buffSize - read);
  memcpy(buff, &circ->buff[read], first);

  size_t second = jumlahSalin - first;
  if (second)
    memcpy(buff + first, circ->buff, second);

  read = (read + jumlahSalin) % circ->buffSize;

  assert(jumlahSalin > 0); // hanya kemudian ini semua masuk akal
  circ->readPtr = read;
  spinlockRelease(&circ->LOCK_CIRC);

  return jumlahSalin;
}

size_t CircularSkip(Circular *circ, size_t length) {
  assert(length);

  spinlockAcquire(&circ->LOCK_CIRC);

  size_t write = circ->writePtr;
  size_t read = circ->readPtr;

  if (write == read) {
    spinlockRelease(&circ->LOCK_CIRC);
    return 0; // buffer kosong
  }

  size_t readable = CIRC_READABLE(write, read, circ->buffSize);
  size_t toSkip = MIN(readable, length);

  read = (read + toSkip) % circ->buffSize;

  assert(toSkip > 0);
  circ->readPtr = read;

  spinlockRelease(&circ->LOCK_CIRC);
  return toSkip;
}

size_t CircularPeek(Circular *circ, uint8_t *buff, size_t length, size_t skip) {
  assert(length); // tidak membuang-buang sumber daya di sini

  spinlockAcquire(&circ->LOCK_CIRC);

  size_t write = circ->writePtr;
  size_t read = circ->readPtr;

  if (write == read) {
    spinlockRelease(&circ->LOCK_CIRC);
    return 0; // kosong
  }

  size_t readable = CIRC_READABLE(write, read, circ->buffSize);
  if (skip >= readable) {
    spinlockRelease(&circ->LOCK_CIRC);
    return 0; // tidak ada untuk mengintip setelah melewatkan
  }

  // maju dibaca dengan melewati (JANGAN commit itu)
  read = (read + skip) % circ->buffSize;
  readable -= skip;

  size_t jumlahSalin = MIN(readable, length);

  size_t first = MIN(jumlahSalin, circ->buffSize - read);
  memcpy(buff, &circ->buff[read], first);

  size_t second = jumlahSalin - first;
  if (second)
    memcpy(buff + first, circ->buff, second);

  assert(jumlahSalin > 0);

  spinlockRelease(&circ->LOCK_CIRC);
  return jumlahSalin;
}

size_t CircularReadPoll(Circular *circ) {
  size_t ret = 0;
  spinlockAcquire(&circ->LOCK_CIRC);
  size_t write = circ->writePtr;
  size_t read = circ->readPtr;
  ret = CIRC_READABLE(write, read, circ->buffSize);
  spinlockRelease(&circ->LOCK_CIRC);
  return ret;
}

size_t CircularWritePoll(Circular *circ) {
  size_t ret = 0;
  spinlockAcquire(&circ->LOCK_CIRC);
  size_t write = circ->writePtr;
  size_t read = circ->readPtr;
  ret = CIRC_WRITABLE(write, read, circ->buffSize);
  spinlockRelease(&circ->LOCK_CIRC);
  return ret;
}

size_t CircularWrite(Circular *circ, const uint8_t *buff, size_t length) {
  assert(length); // tidak membuang-buang sumber daya di sini

  spinlockAcquire(&circ->LOCK_CIRC);
  size_t write = circ->writePtr;
  size_t read = circ->readPtr;
  size_t writable = CIRC_WRITABLE(write, read, circ->buffSize);
  if (length > writable) {
    spinlockRelease(&circ->LOCK_CIRC);
    return 0; // cannot do this
  }

  size_t first = MIN(length, circ->buffSize - write);
  memcpy(&circ->buff[write], buff, first);

  size_t second = length - first;
  if (second)
    memcpy(circ->buff, buff + first, second);

  write = (write + length) % circ->buffSize;

  circ->writePtr = write;
  spinlockRelease(&circ->LOCK_CIRC);
  return length;
}

void CircularFree(Circular *circ) {
  spinlockAcquire(&circ->LOCK_CIRC);
  free(circ->buff);
}

// CircularInt: lock-less (mostly) supposed to be written to from interrupt
// konteks. ada * adalah * kunci namun untuk membaca, untuk memastikan hanya satu thread
// bisa melakukannya.
void CircularIntAllocate(CircularInt *circ, size_t size) {
  memset(circ, 0, sizeof(CircularInt));
  circ->buffSize = size;
  circ->buff = malloc(size);
}

size_t CircularIntRead(CircularInt *circ, uint8_t *buff, size_t length) {
  assert(length); // tidak membuang-buang sumber daya di sini

  spinlockAcquire(&circ->LOCK_READ);
  size_t write = atomicRead64(&circ->writePtr);
  size_t read = atomicRead64(&circ->readPtr);
  if (write == read) {
    spinlockRelease(&circ->LOCK_READ);
    return 0; // kosong
  }

  size_t jumlahSalin = MIN(CIRC_READABLE(write, read, circ->buffSize), length);
  for (size_t i = 0; i < jumlahSalin; i++) {
    // TODO: bisa mengoptimalkan ini dengan operasi edge memcpy ()
    buff[i] = circ->buff[read];
    read = (read + 1) % circ->buffSize;
  }

  assert(jumlahSalin > 0); // hanya kemudian ini semua masuk akal
  atomicWrite64(&circ->readPtr, read);
  spinlockRelease(&circ->LOCK_READ);

  return jumlahSalin;
}

size_t CircularIntReadPoll(CircularInt *circ) {
  size_t ret = 0;
  spinlockAcquire(&circ->LOCK_READ);
  size_t write = atomicRead64(&circ->writePtr);
  size_t read = atomicRead64(&circ->readPtr);
  ret = CIRC_READABLE(write, read, circ->buffSize);
  spinlockRelease(&circ->LOCK_READ);
  return ret;
}

// maybe here we could use a separate lock when smp stuff is established
// (SPECIFIC for interrupts, since no handControl() can be used)
size_t CircularIntWrite(CircularInt *circ, const uint8_t *buff, size_t length) {
  assert(!checkInterrupts()); // hanya boleh dijalankan dari sebuah konteks int
  assert(length);             // tidak membuang-buang sumber daya di sini

  size_t write = atomicRead64(&circ->writePtr);
  size_t read = atomicRead64(&circ->readPtr);
  size_t writable = CIRC_WRITABLE(write, read, circ->buffSize);
  if (length > writable) {
    return 0; // cannot do this
  }

  for (size_t i = 0; i < length; i++) {
    // TODO: bisa mengoptimalkan ini dengan operasi edge memcpy ()
    circ->buff[write] = buff[i];
    write = (write + 1) % circ->buffSize;
  }

  atomicWrite64(&circ->writePtr, write);
  return length;
}
