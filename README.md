<p align="center"><img src="desktop/komodo.png" alt="Maskot komodo NusaOS" width="156"></p>

# NusaOS 0.2 · Komodo

NusaOS adalah sistem operasi eksperimental x86-64 dengan kernel monolitik dalam C dan Assembly. Desktop **Pesisir** memadukan Xorg, pengelola jendela JWM, panel aplikasi, dan lima pilihan [latar Nusantara](docs/latar.md).

[Unduh ISO 0.2.0 dan SHA-256](https://github.com/hairift/NusaOS/releases/tag/v0.2.0) · [Panduan menjalankan](docs/install.md) · [Arsitektur](docs/arsitektur.md) · [Ikut mengembangkan](docs/contributing.md)

![Perintah fastfetch di terminal NusaOS dengan komodo ASCII](docs/gambar/fastfetch.png)

## Mengapa saya membuat NusaOS?

Saya membuat NusaOS karena hobi. Saya penasaran bagaimana komputer bisa beralih dari baris pertama kode kernel sampai menampilkan jendela yang bisa saya geser dengan tetikus. Linus Torvalds menginspirasi saya untuk belajar dengan membuat sesuatu yang bisa dicoba orang lain.

Saya tidak berharap proyek ini tumbuh sebesar Linux. Harapan saya lebih sederhana. Semoga ada pengembang Indonesia yang mau membaca kodenya, menguji satu fitur, atau ikut memperbaiki bagian yang belum berjalan. Kita bisa belajar bersama, satu perubahan kecil setiap kali.

## Mencoba NusaOS

Unduh `NusaOS.iso`, lalu jalankan dengan QEMU di Linux. Gunakan satu prosesor virtual dan RAM 4 GiB.

```sh
qemu-system-x86_64 -accel tcg -cpu max -m 4096 -device virtio-scsi-pci,id=scsi -drive file=NusaOS.iso,media=cdrom,if=none,id=cd,format=raw,readonly=on -device scsi-cd,drive=cd,bus=scsi.0,bootindex=1 -vga vmware -nic user,model=e1000
```

Tunggu sampai panel bawah muncul. Pemuatan volume ke RAM bisa memakan waktu beberapa menit. Klik lambang **N** di kiri bawah atau tekan **Ctrl+Esc**. Untuk mencoba Fastfetch sendiri, tekan **Ctrl+Alt+T**, ketik `fastfetch`, lalu tekan **Enter**. Perintah `which fastfetch` menunjukkan letak program dan `fastfetch --version` menampilkan versinya.

> ISO berjalan di RAM. Perubahan hilang ketika mesin virtual dimatikan. Sesi menggunakan akun root. Gunakan mesin virtual terisolasi tanpa memasang disk fisik atau menyimpan data penting.

## Galeri

Lihat [perintah dan hasil uji aplikasi](docs/aplikasi.md). Gambar diambil langsung dari QEMU. Rekaman ISO dan disk pengembangan memakai resolusi 1920 × 1080.

| Bash dan Fastfetch | NEdit dan penampil gambar feh |
| --- | --- |
| ![Menjalankan perintah di terminal](docs/gambar/perintah.png) | ![Profil shell dan gambar Padar](docs/gambar/editor.png) |
| **Thunar dan MPV memutar Bad Apple** | **ClassiCube di Pesisir** |
| ![Video di latar Bromo](docs/gambar/thunar-mpv.jpg) | ![ClassiCube dengan perender perangkat lunak](docs/gambar/classicube.png) |
| **Wikipedia di NetSurf** | **HexChat di Libera.Chat dengan TLS 1.3** |
| ![Pulau Padar](docs/gambar/wikipedia.png) | ![Koneksi TLS](docs/gambar/hexchat.png) |
| **Freedoom dalam Chocolate Doom** | **Pesisir saat fajar di Bromo** |
| ![Freedoom](docs/gambar/permainan.png) | ![Pilihan latar Bromo](docs/gambar/bromo.jpg) |

**Quake, Freedoom dan ClassiCube dalam satu sesi**

![Tiga permainan di Pesisir](docs/gambar/tiga-gim.png)

## Pintasan desktop

| Tombol | Tindakan |
| --- | --- |
| Ctrl+Esc | Buka menu aplikasi di posisi penunjuk |
| Ctrl+Alt+I | Buka Tentang NusaOS |
| Ctrl+Alt+F | Jalankan Fastfetch di terminal |
| Ctrl+Alt+T | Buka terminal |
| Super+E | Buka Thunar |
| Super+D | Tampilkan desktop |
| Alt+Tab atau Alt+F4 | Beralih jendela atau tutup jendela aktif |
| Alt+Kiri atau Alt+Kanan | Pindah ruang kerja |

Untuk mengubah desktop, sunting [pengaturan JWM](target/root/.jwmrc), [ikon](desktop/ikon) atau [konfigurasi Fastfetch](target/root/.config/fastfetch/config.jsonc). Saat sesi dimulai, Pesisir memakai `/root/latarku.png` jika tersedia.

## Cakupan versi ini

Kernel menyediakan penjadwalan preemptif, pemuatan ELF64, panggilan sistem bergaya Linux, Ext2, FAT32 dan jaringan TCP/IP. Aplikasi memakai musl dan paket Alpine. Lingkungan ini masih memiliki keterbatasan pada panggilan sistem, akselerasi grafis, penggunaan memori dan pengandar perangkat. Baca [hasil uji dan batasan](docs/pengujian.md) sebelum mencoba.

Pilih **ClassiCube** atau **DOOM · Freedoom** untuk bermain langsung. Mesin QuakeSpasm disertakan, tetapi GLX masih dinonaktifkan. Uji Quake memakai SDLQuake pada disk terpisah. Aplikasi lain mencakup Thunar, NEdit, Links, NetSurf, MPV, HexChat, GCC dan Python. Lihat [daftar paket yang dipasang](tools/paket.txt).

## Lisensi dan penghargaan

Kernel dikembangkan dari kode sumber yang diterbitkan Panagiotis dan para kontributor di bawah [GNU GPL versi 3](LICENSE). [Catatan asal kode](NOTICE) mencantumkan perubahan dan komponen pihak ketiga. Terima kasih kepada pengembang Limine, uACPI, lwIP, musl, Alpine, Xorg, JWM, Fastfetch, Chocolate Doom dan Freedoom.
