# Catatan pengujian Komodo

## Versi 0.2.1

[Uji boot ISO](https://github.com/hairift/NusaOS/actions/runs/51043062476) menjalankan Fastfetch dari Bash di QEMU. [Tangkapan layar](gambar/fastfetch.png) memperlihatkan logo dan informasi sistem sampai prompt kembali.

Pada disk pengembangan, perintah `fastfetch` dari Bash dan pintasan **Ctrl+Alt+F** menampilkan komodo kecil secara utuh. Logo menggunakan 47 kolom dan 18 baris di terminal 100 × 26. Ukuran huruf tetap 13 piksel. Rasio kolom terhadap baris berubah kurang dari 0,5% dibandingkan logo 130 × 50.

## Versi 0.2.0

Pengujian aplikasi dilakukan melalui QEMU TCG dengan CPU `max`, satu inti, RAM 2.384 MiB, VGA VMware dan pengendali E1000. Disk virtual AHCI dijalankan dengan `-snapshot`. Pengujian menggunakan resolusi 1920 × 1080. Gambar diambil dengan `screendump` dari monitor QEMU dan dikonversi ke PNG atau JPEG. Lihat [langkah uji aplikasi](aplikasi.md).

| Uji | Pengamatan |
| --- | --- |
| ISO bersih | [Perakitan GitHub](https://github.com/hairift/NusaOS/actions/runs/51038870124) dengan RAM 4 GiB, BIOS dan CD virtio-scsi. [Desktop](https://github.com/hairift/NusaOS/blob/v0.2.0/docs/gambar/desktop.png), [Tentang](https://github.com/hairift/NusaOS/blob/v0.2.0/docs/gambar/tentang.png) dan [Fastfetch](https://github.com/hairift/NusaOS/blob/v0.2.0/docs/gambar/fastfetch.png) direkam dari ISO. |
| NetSurf | Artikel Pulau Padar dimuat melalui HTTPS dengan beberapa ikon tidak sempurna. Artikel Indonesia tertahan saat diproses. |
| HexChat | Koneksi awal ke Libera.Chat melalui port 6697 menampilkan TLS 1.3. Tidak ada pengujian percakapan. |
| Uji terpisah PTY | `python3 tools/uji-pty.py` menguji penulisan 20.000 bita, perluasan baris baru, penyangga penuh, mode nonblokir dan penutupan terminal dengan pembaca simulasi. |
| Terminal | Bash menjalankan Fastfetch 2.36.1 langsung. Komodo tampil lengkap dan prompt kembali. |
| Keluaran panjang | Sebelum perbaikan, penulisan yang lebih besar dari penyangga PTY menghentikan kernel. Sekarang kernel menyalin data bertahap dan memberi pembaca kesempatan mengosongkan penyangga. |
| Perintah dasar | Jalur program, versi, direktori, daftar berkas, informasi kernel, memori dan jam tampil di st. |
| Gambar dan teks | NEdit membuka profil shell. feh menampilkan ilustrasi Padar. Penyimpanan perubahan belum diuji. |
| Multimedia | Thunar membuka direktori pribadi saat MPV memutar video melalui X11 tanpa suara. Ada gangguan warna pada sebagian bingkai. |
| ClassiCube | Dunia pemain tunggal tampil dengan tekstur, bilah inventaris dan menu jeda. |
| Chocolate Doom | Demo Freedoom tampil dalam jendela berukuran 640 piksel pada disk uji. Audio dimatikan. |
| Quake | Demo SDLQuake tampil pada disk uji dengan `-noudp`. QuakeSpasm dalam ISO belum diuji. |
| Latar | Padar, Bromo, Ombak Bali, Raja Ampat dan Sidemen tampil dalam sesi terpisah. |

Uji ISO dari commit `ba23f1c` mencatat kernel pada detik ke-23, JWM pada detik ke-30 dan peluncuran Fastfetch pada detik ke-155. Skrip sengaja memberi jeda sebelum mengirim tombol. Angka ini berasal dari satu kali uji. SHA-256 ISO adalah `26f0ae32d13a81f7e697f87917198c5a41b4080941bad0797ae54673b9003a39`.

Layar pengembangan menggunakan beberapa paket tambahan dan berkas uji yang tidak masuk ISO. Waktu pemuatan aplikasi GTK dapat melebihi satu menit pada emulasi TCG. Gunakan sesi terisolasi karena aplikasi berjalan sebagai root. Uji ini tidak mencakup seluruh panggilan sistem, variasi perangkat keras atau ketahanan pemakaian jangka panjang.

## Arsip Komodo 0.1.0

### Lingkungan uji

Pengujian dilakukan di QEMU x86-64 melalui WSL2. Mesin virtual memakai BIOS, emulasi TCG, model CPU `max`, VGA VMware, E1000, masukan PS/2 dan layar 1280 × 720. Tangkapan layar di direktori [gambar](gambar) diambil dengan perintah `screendump` dari monitor QEMU dan dikonversi ke PNG.

| Pemeriksaan | Hasil pengamatan |
| --- | --- |
| Kompilasi dari sumber | GCC, NASM dan LD menghasilkan kernel ELF64 |
| Integritas Ext2 | `e2fsck -fn` menyelesaikan lima tahap pemeriksaan |
| Boot ISO tanpa disk tambahan | QEMU dengan pembaca CD virtio-scsi dan RAM 2.304 MiB mencapai kernel pada detik ke-93. JWM mulai pada detik ke-107. Angka ini berasal dari satu pengujian. |
| Boot disk AHCI | Xorg dan panel Pesisir tampil otomatis |
| Papan ketik dan tetikus | Menu terbuka, ikon merespons klik dan jendela dapat digeser |
| Ctrl+Alt+I lalu Enter | Panel Tentang menampilkan maskot, lalu terminal membuka Fastfetch |
| Paket tambahan | APK memasang NetSurf dan QuakeSpasm. Pemeriksaan pustaka dinamis berhasil. Penggunaan kedua aplikasi di desktop belum diuji. |
| Permainan | Chocolate Doom menjalankan Freedoom tahap pertama dalam jendela |

### Batas pengujian versi 0.1

- Sesi grafis memakai fbdev dan perenderan perangkat lunak. GLX dinonaktifkan karena pemuatan awal Mesa pernah gagal. Paket Mesa tetap tersedia untuk pengembangan.
- KVM pada lingkungan pengembangan mengalami galat proteksi dalam pengujian awal. Gunakan TCG. Jalur UEFI, VMware, VirtualBox dan perangkat fisik belum diverifikasi.
- Audio permainan dinonaktifkan. Links dan NetSurf tersedia sebagai peramban. Mesin QuakeSpasm membutuhkan berkas data permainan yang disediakan sendiri. ClassiCube belum disertakan.
- Thunar, editor, pengolah multimedia, aplikasi jaringan dan paket pengembangan tersedia. Seluruh fungsi masing-masing belum diuji. Jangan gunakan versi ini untuk kegiatan yang memerlukan jaminan keamanan atau penyimpanan andal.
- Pelokalan mencakup dokumentasi, panel, aplikasi Tentang dan sebagian kode. Masih ada istilah, komentar, variabel dan pesan diagnostik berbahasa Inggris. Pustaka pihak ketiga dan antarmuka biner mempertahankan nama asal.

## Mengulangi pengujian

Jalankan `python3 tools/periksa.py`, kemudian ikuti [panduan boot](install.md). Periksa bahwa menu dapat dibuka, terminal menerima masukan, `uname -a` menampilkan NusaOS dan `fastfetch` menampilkan komodo. Jalankan permainan dari menu, pilih permainan baru dan masuk ke peta pertama. Catat versi QEMU serta waktu mulai bila melaporkan kendala.

Di Linux, gunakan `python3 tools/uji-boot.py NusaOS.iso --scsi` untuk memulai QEMU tanpa jendela. Skrip memantau keluaran serial, mengirim pintasan papan ketik dan menyimpan tiga tangkapan layar PPM di `build/uji`. Periksa hasilnya secara visual. Jika pemuatan ISO lambat, naikkan batas dengan `--batas 1800`.
