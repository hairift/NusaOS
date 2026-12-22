# NusaOS 0.2.0 · Komodo

Di desktop Pesisir, tekan **Ctrl+Alt+T** lalu ketik `fastfetch`. Komodo ASCII kini tampil utuh bersama informasi sistem dari Fastfetch 2.36.1. Terminal memakai JetBrains Mono. Kernel menangani keluaran panjang secara bertahap agar gambar tidak menghentikan sesi.

![Fastfetch di ISO NusaOS 0.2.0](https://raw.githubusercontent.com/hairift/NusaOS/v0.2.0/docs/gambar/fastfetch.png)

## Yang bisa dicoba

- Buka **Latar desktop** dari menu untuk memilih Padar, Bromo, Ombak Bali, Sidemen atau Raja Ampat.
- Jalankan ClassiCube dengan perender perangkat lunak, atau mainkan Freedoom di Chocolate Doom.
- Gunakan NEdit, feh, Thunar, MPV, NetSurf dan HexChat. [Galeri dan perintah](https://github.com/hairift/NusaOS/blob/v0.2.0/docs/aplikasi.md) memuat hasil pengujian pada disk pengembangan.

## Menjalankan ISO

Unduh `NusaOS.iso` dan `SHA256SUMS` dari bagian aset, lalu jalankan di Linux.

```sh
sha256sum -c SHA256SUMS
qemu-system-x86_64 -accel tcg -cpu max -m 4096 -device virtio-scsi-pci,id=scsi -drive file=NusaOS.iso,media=cdrom,if=none,id=cd,format=raw,readonly=on -device scsi-cd,drive=cd,bus=scsi.0,bootindex=1 -vga vmware -nic user,model=e1000
```

ISO diuji dalam QEMU dengan BIOS, satu inti dan layar 1920 × 1080. Tunggu beberapa menit saat volume dimuat ke RAM. Sesi berjalan sebagai root dan perubahan hilang saat mesin dimatikan. Gunakan mesin virtual terisolasi. Audio belum diuji dan tampilan video kadang mengalami gangguan warna. Data Quake dan video uji tidak disertakan.

[Panduan](https://github.com/hairift/NusaOS/blob/v0.2.0/docs/install.md) · [Hasil uji](https://github.com/hairift/NusaOS/blob/v0.2.0/docs/pengujian.md) · [Lisensi](https://github.com/hairift/NusaOS/blob/v0.2.0/LICENSE)
