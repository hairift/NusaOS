# Catatan pengujian Komodo 0.1.0

## Lingkungan uji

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

## Batas pengujian

- Sesi grafis memakai fbdev dan perenderan perangkat lunak. GLX dinonaktifkan karena pemuatan awal Mesa pernah gagal. Paket Mesa tetap tersedia untuk pengembangan.
- KVM pada lingkungan pengembangan mengalami galat proteksi dalam pengujian awal. Gunakan TCG. Jalur UEFI, VMware, VirtualBox dan perangkat fisik belum diverifikasi.
- Audio permainan dinonaktifkan. Links dan NetSurf tersedia sebagai peramban. Mesin QuakeSpasm membutuhkan berkas data permainan yang disediakan sendiri. ClassiCube belum disertakan.
- Thunar, editor, pengolah multimedia, aplikasi jaringan dan paket pengembangan tersedia. Seluruh fungsi masing-masing belum diuji. Jangan gunakan versi ini untuk kegiatan yang memerlukan jaminan keamanan atau penyimpanan andal.
- Pelokalan mencakup dokumentasi, panel, aplikasi Tentang dan sebagian kode. Masih ada istilah, komentar, variabel dan pesan diagnostik berbahasa Inggris. Pustaka pihak ketiga dan antarmuka biner mempertahankan nama asal.

## Mengulangi pengujian

Jalankan `python3 tools/periksa.py`, kemudian ikuti [panduan boot](install.md). Periksa bahwa menu dapat dibuka, terminal menerima masukan, `uname -a` menampilkan NusaOS dan `fastfetch` menampilkan komodo. Jalankan permainan dari menu, pilih permainan baru dan masuk ke peta pertama. Catat versi QEMU serta waktu mulai bila melaporkan kendala.

Di Linux, gunakan `python3 tools/uji-boot.py NusaOS.iso --scsi` untuk memulai QEMU tanpa jendela. Skrip memantau keluaran serial, mengirim pintasan papan ketik dan menyimpan tiga tangkapan layar PPM di `build/uji`. Periksa hasilnya secara visual. Jika pemuatan ISO lambat, naikkan batas dengan `--batas 1800`.
