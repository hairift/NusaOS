# NusaOS 0.1.0 · Komodo

Rilis percobaan pertama untuk QEMU x86-64. ISO memuat sistem berkas ke RAM dan membuka desktop Pesisir secara otomatis. Perubahan sesi hilang ketika mesin virtual dimatikan.

## Yang bisa dicoba

- Klik lambang N untuk membuka aplikasi. Gunakan Alt+Tab untuk berpindah jendela dan Super+D untuk menampilkan desktop.
- Tekan Ctrl+Alt+I untuk melihat maskot komodo. Tekan Enter untuk membuka Fastfetch dengan gambar ASCII.
- Buka DOOM · Freedoom untuk memainkan peta bebas dengan Chocolate Doom. Audio dinonaktifkan.
- Buka terminal melalui Ctrl+Alt+T. Tersedia Bash, GCC, Python, Vim dan pengelola paket APK.

## Menjalankan

Unduh **NusaOS.iso** dan **SHA256SUMS**. Periksa berkas dengan `sha256sum -c SHA256SUMS`, lalu jalankan perintah berikut.

Nilai SHA-256 untuk ISO berukuran 1.214.574.592 bita adalah `9a9d3bc3554ea8eb3aa183a6394fc3ab4f2d85099a4193a75e73905f5d88d00c`.

```sh
qemu-system-x86_64 -accel tcg -cpu max -m 4096 -device virtio-scsi-pci,id=scsi -drive file=NusaOS.iso,media=cdrom,if=none,id=cd,format=raw,readonly=on -device scsi-cd,drive=cd,bus=scsi.0,bootindex=1 -vga vmware -nic user,model=e1000
```

Gunakan BIOS dan satu prosesor virtual. Tunggu beberapa menit saat pemuat awal menyalin volume ke RAM. Gunakan mesin virtual terisolasi tanpa akses disk fisik. Versi ini masih eksperimental dan belum cocok untuk penyimpanan data penting.

[Panduan lengkap](https://github.com/hairift/NusaOS/blob/v0.1.0/docs/install.md) · [Galeri desktop](https://github.com/hairift/NusaOS/tree/v0.1.0/docs/gambar) · [Batas pengujian](https://github.com/hairift/NusaOS/blob/v0.1.0/docs/pengujian.md) · [Lisensi GPLv3](https://github.com/hairift/NusaOS/blob/v0.1.0/LICENSE)
