# Berkontribusi

Mulailah dari [panduan membangun](install.md). Gunakan cabang terpisah untuk satu perbaikan. Tulis nama lokal dan komentar baru dalam bahasa Indonesia. Pertahankan nama simbol yang menjadi bagian dari ABI, protokol, struktur perangkat keras dan pustaka eksternal.

## Melaporkan masalah

Buka [laporan baru](https://github.com/hairift/NusaOS/issues/new). Sertakan versi NusaOS, perintah QEMU, kapasitas RAM, jenis VGA, langkah pemicu dan hasil yang diharapkan. Salin bagian terakhir keluaran serial dan hapus data pribadi. Untuk gangguan grafis, lampirkan tangkapan layar dan bagian relevan dari log Xorg.

## Mengirim perubahan

1. Jelaskan perilaku yang berubah dan alasan teknisnya dalam bahasa Indonesia.
2. Bangun kernel dari kondisi bersih. Jika aplikasi atau panel berubah, bangun ISO juga.
3. Jalankan [pemeriksaan manual](pengujian.md) yang berkaitan. Bedakan hasil nyata dan dugaan.
4. Ajukan permintaan penggabungan ke `main`. Sertakan lisensi untuk aset atau pustaka baru. Jangan sertakan disk virtual, ISO, token atau berkas objek.

Pekerjaan yang terbuka mencakup dukungan GLX, pemeriksaan panggilan sistem, lokalisasi kode lama, pengujian jaringan serta verifikasi UEFI. Perbaikan dokumentasi dan laporan hasil uji juga sangat membantu.
