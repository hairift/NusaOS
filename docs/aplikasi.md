# Mencoba aplikasi NusaOS

## Terminal dan komodo

Tekan **Ctrl+Alt+T** dan ketik `fastfetch` lalu tekan **Enter**. Pintasan **Ctrl+Alt+F** memanggil program yang sama. Di layar sempit gunakan `fastfetch --logo none` untuk menyembunyikan gambar.

![Fastfetch dari prompt Bash](gambar/fastfetch.png)

Terminal st memakai JetBrains Mono 13 piksel dan membuka jendela 100 kolom × 26 baris. [Komodo kecil](../desktop/komodo-kecil.txt) memakai 47 kolom × 18 baris. [Gambar asli](../desktop/komodo.txt) tetap tersedia dalam ukuran 130 × 50. Untuk melihatnya, maksimalkan terminal dengan **Alt+F10** lalu jalankan `fastfetch --file /opt/nusa/komodo.txt`.

[Pengaturan Fastfetch](../target/root/.config/fastfetch/config.jsonc) menempatkan informasi sistem di sebelah kanan.

```sh
which fastfetch
fastfetch --version
uname -a
pwd
ls
free -h
date
```

![Jalur program, versi, kernel, direktori, memori dan jam](gambar/perintah.png)

Pada disk uji, Bash menemukan `/usr/bin/fastfetch` versi 2.36.1. Daftar berkas, jumlah paket dan pemakaian memori dapat berbeda di ISO. Rekaman pengembangan awal masih menampilkan identitas kernel 0.1.0.

## Menyunting teks dan melihat gambar

Buka **Catatan** untuk membuat berkas di NEdit. Perintah di bawah membuka profil shell untuk dibaca dan menampilkan ilustrasi Padar di feh.

```sh
nedit /etc/profile &
feh -Z -g 950x570 /opt/nusa/padar.png
```

![NEdit dan feh di desktop Pesisir](gambar/editor.png)

## Thunar dan MPV

Tekan **Super+E** untuk melihat direktori pribadi. Pada disk uji tersedia salinan lokal [Bad Apple](https://github.com/bad-apple-lab/Bad-Apple). Gunakan video milik Anda dan sesuaikan jalurnya.

```sh
thunar /root &
mpv --vo=x11 --vd-lavc-threads=1 --no-audio --geometry=780x585+820+210 --start=31 /root/BadApple.mp4
```

![Thunar dan MPV memutar Bad Apple di atas latar Gunung Bromo](gambar/thunar-mpv.jpg)

Adegan berubah selama pemutaran. Satu tangkapan lain memperlihatkan garis berwarna pada video. Uji ini tidak mengukur laju bingkai atau menguji audio. Video tidak disertakan dalam ISO.

## Permainan

Pilih **ClassiCube** dari menu. Permainan memakai perender perangkat lunak dan paket tekstur bawaan proyek [ClassiCube](https://github.com/ClassiCube/ClassiCube/tree/b234c4fd1184a380dca07a021dd8e6759fbcf6fa). Nama yang tampil pada bilah judul adalah ClassiCube. Untuk menjalankannya dari terminal, gunakan direktori permainan agar paket tekstur ditemukan.

```sh
cd /root/Kubus
ClassiCube Nusa
```

![Dunia permainan ClassiCube](gambar/classicube.png)

Untuk **DOOM · Freedoom**, jalankan perintah berikut atau gunakan menu. Data yang disertakan berasal dari Freedoom. Tangkapan layar memperlihatkan demo dalam jendela berukuran 640 piksel.

```sh
chocolate-doom -iwad /usr/share/games/doom/freedoom1.wad -nosound -window -width 640
```

![Permainan dengan data Freedoom](gambar/permainan.png)

## Wikipedia di NetSurf

```sh
netsurf-gtk3 https://id.wikipedia.org/wiki/Pulau_Padar
```

![NetSurf membuka Wikipedia bahasa Indonesia dengan latar Raja Ampat](gambar/wikipedia.png)

NetSurf memuat [Pulau Padar](https://id.wikipedia.org/wiki/Pulau_Padar) melalui HTTPS. Teks artikel, foto pulau dan sebagian peta terlihat. Beberapa ikon pada kepala halaman tidak dirender sempurna. Artikel Indonesia yang lebih panjang tertahan saat diproses. Pengujian dilakukan dengan DNS QEMU di `10.0.2.3`.

Isi artikel adalah karya kontributor Wikipedia. Riwayat dan atribusi tersedia di [riwayat artikel](https://id.wikipedia.org/w/index.php?title=Pulau_Padar&action=history). Gambar di halaman itu mengikuti lisensi masing-masing.

## HexChat dan Libera.Chat

Mesin uji memakai nama samaran sementara. Koneksi dilakukan tanpa pengaya, tanpa bergabung ke kanal dan tanpa mengirim pesan. HexChat menampilkan peringatan karena sesi NusaOS berjalan sebagai root. Hindari memasukkan kredensial pribadi.

```sh
hexchat --no-auto --no-plugins ircs://irc.libera.chat:6697
```

![Negosiasi TLS di HexChat pada desktop berlatar Sidemen](gambar/hexchat.png)

HexChat menampilkan TLS 1.3 dan `TLS_AES_256_GCM_SHA384` ketika terhubung. Pemeriksaan ini terbatas pada koneksi awal. Lihat [panduan koneksi Libera.Chat](https://libera.chat/guides/connect).

## Quake di disk pengembangan

Ketiga jendela ini berjalan pada satu mesin virtual. Saat beralih jendela, ClassiCube dapat menampilkan menu jeda.

![Tiga permainan pada satu desktop](gambar/tiga-gim.png)

[Lihat menu ketiga permainan](gambar/menu-gim.jpg)

![Demo SDLQuake bersama ClassiCube di latar Ombak Bali](gambar/quake.png)

ISO memuat QuakeSpasm, tetapi jalur GLX dinonaktifkan. Untuk uji gambar ini saya memakai [SDLQuake](https://github.com/ahefner/sdlquake/tree/c2b564d740974dcb629ebf29a3b9c5ca719669e2) dengan SDL 1.2 melalui pustaka kompatibilitas SDL2. Demo muncul setelah UDP dinonaktifkan. Tanpa `-noudp`, proses berhenti saat inisialisasi jaringan. Saya belum menguji permainan baru atau jaringan multipemain.

Untuk mengulang pengujian, gunakan mesin Linux khusus pengembangan. Siapkan sumber NusaOS dan jalankan `sudo make iso` sekali agar lingkungan `build/gim` tersedia. Jalankan langkah berikut dari akar proyek dalam shell root. Ganti jalur `/lokasi/id1` dengan direktori data yang Anda miliki. Jangan memasukkan berkas permainan ke repositori atau citra untuk dibagikan.

```sh
git clone https://github.com/ahefner/sdlquake.git build/gim/tmp/sdlquake
git -C build/gim/tmp/sdlquake checkout --detach c2b564d740974dcb629ebf29a3b9c5ca719669e2
chroot build/gim apk add sdl12-compat-dev
chroot build/gim sh -ec '
  cd /tmp/sdlquake
  sh autogen.sh
  ./configure CFLAGS="-O2 -fcommon"
  make -j2 CC="gcc -std=gnu11 -fcommon -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion"
'
cp build/gim/tmp/sdlquake/sdlquake build/root/usr/bin/
cp -L build/gim/usr/lib/libSDL-1.2.so.0 build/root/usr/lib/
mkdir -p build/root/root/id1
cp /lokasi/id1/pak0.pak build/root/root/id1/
bash tools/citra.sh disk
```

Gunakan [panduan disk virtual](install.md). Setelah masuk ke Pesisir, jalankan perintah berikut.

```sh
cd /root
sdlquake -noudp -window -width 640 -height 480 -nosound -nocdaudio -heapsize 32768
```

Gunakan klon baru untuk merakit ISO publik. Perakit akan menyertakan isi `build/root` bila direktori kerja yang sama digunakan lagi.
