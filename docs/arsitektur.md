# Arsitektur dan sumber komponen

## Dari firmware ke desktop

1. [Limine](https://github.com/limine-bootloader/limine/tree/7a9013f305de0bea1f6310e76e7baba30499fef0) memuat ELF64 kernel dan menyediakan peta memori serta penyangga layar. ISO juga memuat modul `akar.img`.
2. [Titik masuk kernel](../src/kernel/entry/kernel.c) menyiapkan pengelola memori, GDT, ACPI, interupsi, pewaktu, papan ketik dan tetikus. [uACPI 3.1.0](https://github.com/uACPI/uACPI/tree/3.1.0) menangani tabel ACPI.
3. [Pengelola disk](../src/kernel/drivers/disk.c) memeriksa penanda Ext2 dan batas akses. Pada ISO, operasi baca dan tulis berlangsung di RAM. Pada disk SATA, kernel memakai AHCI, MBR, FAT32 untuk boot dan Ext2 untuk akar.
4. VFS menggabungkan volume utama dengan `/proc`, `/sys` dan `/dev`. Kernel memuat ELF64 dan menyediakan sebagian antarmuka panggilan sistem Linux, termasuk proses, pipa, sinyal, soket dan futex. Dukungan POSIX belum lengkap.
5. [Skrip awal](../target/etc/mulai) menjalankan Xorg melalui xinit. [Sesi](../target/root/.xinitrc) memasang latar dengan feh dan menjalankan JWM. Program [Tentang NusaOS](../src/software/pesisir.c) menggunakan Xlib, Xft dan libpng.

## Komponen lain

- Pengandar jaringan mencakup E1000, RTL8139 dan RTL8169. Kode jaringan menyertakan [lwIP](https://savannah.nongnu.org/projects/lwip/). Tersedia pula [dlmalloc](https://gee.cs.oswego.edu/pub/misc/) dan [printf](https://github.com/eyalroz/printf).
- [Daftar paket](../tools/paket.txt) memakai [Alpine 3.21](https://gitlab.alpinelinux.org/alpine/aports/-/tree/3.21-stable) dan [musl](https://musl.libc.org/). Jalankan `apk info -v` untuk melihat versi terpasang. Setiap resep APKBUILD menyebutkan sumber dan tambalan paket.
- [Arsip paket Komodo 0.1.0](paket-0.1.0.txt) mencatat paket APK pada rilis sebelumnya. Dua tambahan berasal dari cabang lain, yaitu [NetSurf](https://gitlab.alpinelinux.org/alpine/aports/-/tree/3.22-stable/community/netsurf) 3.11-r1 dan [QuakeSpasm](https://gitlab.alpinelinux.org/alpine/aports/-/tree/master/testing/quakespasm) 0.97.0-r0. Skrip membatasi repositori tambahan pada perintah pemasangan. Jika revisi paket pada cabang pengujian berubah, periksa kembali dependensinya sebelum memperbarui nomor versi.
- [Skrip permainan](../tools/permainan.sh) membangun [Chocolate Doom 3.1.0](https://github.com/chocolate-doom/chocolate-doom/tree/chocolate-doom-3.1.0). Peta, suara dan gambar menggunakan [Freedoom 0.13.0](https://github.com/freedoom/freedoom/tree/v0.13.0). Data komersial DOOM tidak disertakan.
- [Perakitan ClassiCube](../tools/kubus.sh) memakai perender SoftGPU. Pustaka X11 dan Xi menangani jendela dan masukan. Tekstur bawaan tersedia di `/root/Kubus/texpacks`.
- [JWM](https://joewing.net/projects/jwm/) mengelola jendela dan pintasan. [Fastfetch](https://github.com/fastfetch-cli/fastfetch) membaca [komodo ASCII](../desktop/komodo-kecil.txt). Informasi sistem berasal dari kernel dan berkas identitas pada volume akar.

## Mengubah Pesisir

Ubah urutan `TrayButton` pada [konfigurasi panel](../target/root/.jwmrc) untuk menyematkan aplikasi. Letakkan ikon SVG di `desktop/ikon`. Gunakan nama yang sama di menu dan tombol panel. Untuk melihat perubahan dalam sesi aktif, sunting `/root/.jwmrc`, jalankan `jwm -p`, lalu pilih **Peralatan → Muat ulang panel**. Untuk membuatnya tetap tersedia di ISO berikutnya, terapkan juga perubahan pada kode sumber.
