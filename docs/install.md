# Menjalankan dan membangun NusaOS

## Menjalankan ISO

1. Unduh `NusaOS.iso` dan `SHA256SUMS` dari [rilis Komodo](https://github.com/hairift/NusaOS/releases/tag/v0.2.1) ke direktori yang sama.
2. Di Linux, jalankan `sha256sum -c SHA256SUMS`. Di PowerShell, bandingkan keluaran `Get-FileHash .\NusaOS.iso -Algorithm SHA256` dengan isi `SHA256SUMS`. Jika berbeda, unduh ulang.
3. Jalankan perintah berikut dari direktori unduhan.

```sh
qemu-system-x86_64 -accel tcg -cpu max -m 4096 -device virtio-scsi-pci,id=scsi -drive file=NusaOS.iso,media=cdrom,if=none,id=cd,format=raw,readonly=on -device scsi-cd,drive=cd,bus=scsi.0,bootindex=1 -vga vmware -nic user,model=e1000 -serial stdio
```

Di Windows gunakan `qemu-system-x86_64.exe` jika QEMU sudah ada di PATH. Pilih BIOS biasa, satu inti, tetikus dan papan ketik PS/2. Untuk sesi tanpa jaringan ganti `-nic user,model=e1000` dengan `-nic none`.

Limine memuat seluruh volume Ext2 sebelum menjalankan kernel. Tunggu hingga panel muncul. Klik di dalam jendela untuk menangkap masukan. Tekan Ctrl+Alt+G untuk melepaskannya pada antarmuka GTK QEMU. Pilih **Keluar ke konsol** untuk mengakhiri Pesisir. Ketik `a` untuk memulainya kembali. Saat selesai, tutup mesin virtual. Semua perubahan pada sesi ISO bersifat sementara.

## Membangun dari sumber

Gunakan Linux x86-64 atau WSL2 dengan direktori kerja di sistem berkas Linux. Sediakan sekitar 10 GiB ruang kosong dan koneksi internet. Bangun dalam mesin pengembangan terpisah karena pemasangan paket ke direktori akar memerlukan hak root. Contoh untuk Debian atau Ubuntu:

```sh
sudo apt update
sudo apt install build-essential git curl wget ca-certificates nasm xorriso e2fsprogs mtools fdisk qemu-system-x86 qemu-utils
git clone https://github.com/hairift/NusaOS.git
cd NusaOS
make kernel
mkdir -p build/uji
sudo make iso
sha256sum NusaOS.iso > SHA256SUMS
make qemu
```

`make kernel` mengambil uACPI dan membuat `target/boot/kernel.bin`. `sudo make iso` menyiapkan Limine, mengunduh sistem dasar musl, memasang paket, membangun aplikasi dan menulis `NusaOS.iso`. Versi revisi paket dalam cabang Alpine 3.21 dapat berubah sehingga hasil kompilasi ulang bisa memiliki nilai SHA-256 berbeda.

## Menguji ISO secara otomatis

Jalankan `python3 tools/uji-boot.py --scsi` setelah merakit ISO. Pengujian membuka panel Tentang, menutupnya, menekan Ctrl+Alt+T lalu mengetik `fastfetch`. Periksa ketiga gambar PPM dan `serial.log` dalam `build/uji`. Jika mesin berhenti sebelum prompt muncul, lihat galat pada log serial.

## Disk virtual yang bisa ditulis

Jalankan `sudo make disk` untuk membuat ulang `disk.img`. Salin disk lama lebih dahulu bila ada data yang ingin disimpan. Uji salinan sementara dengan perintah berikut.

```sh
qemu-system-x86_64 -accel tcg -cpu max -m 4096 -snapshot \
  -drive file=disk.img,format=raw,id=disk,if=none \
  -device ahci,id=ahci -device ide-hd,drive=disk,bus=ahci.0 \
  -vga vmware -nic user,model=e1000 -serial stdio
```

Opsi `-snapshot` membuang perubahan saat keluar. Untuk bereksperimen dengan penyimpanan persisten, hilangkan opsi itu hanya pada salinan disk virtual. Penulisan Ext2 masih eksperimental. `make vmware` mengonversi disk menjadi VMDK. Boot VMDK perlu diuji terpisah.

## Jika terjadi gangguan

- Jika kembali ke konsol, baca `/var/log/Xorg.0.log`. Gunakan VGA VMware dan pastikan `/dev/fb0` tersedia.
- Jika terjadi galat proteksi pada KVM, gunakan opsi TCG di atas.
- Jika unduhan paket terhenti, periksa DNS dan ruang disk, lalu ulangi perintah. Untuk membangun dari kondisi bersih, gunakan klon baru.
- Jika mengubah berkas kepala C, jalankan `make clean` sebelum membangun kembali.
