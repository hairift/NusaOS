#!/bin/bash
set -euo pipefail
if (( EUID != 0 )); then
    echo "Jalankan sudo make iso di lingkungan Linux khusus pengembangan."
    exit 1
fi
mkdir -p build/{root,gim}
arsip=alpine-minirootfs-3.21.10-x86_64.tar.gz
if [[ ! -f build/root/etc/alpine-release ]]; then
    curl --retry 3 -fSL "https://dl-cdn.alpinelinux.org/alpine/v3.21/releases/x86_64/$arsip" -o "build/$arsip"
    echo "d225c786541b5ae5ba006ef541701d9ecc7e732bd16317c08adfb93212345efa  build/$arsip" | sha256sum -c -
    tar xf "build/$arsip" -C build/root
fi
akar=build/root
cp /etc/resolv.conf "$akar/etc/"
mapfile -t paket < tools/paket.txt
if grep -q "^quakespasm=" "$akar/etc/apk/world"; then
    chroot "$akar" apk add -X https://dl-cdn.alpinelinux.org/alpine/v3.22/community -X https://dl-cdn.alpinelinux.org/alpine/edge/testing "${paket[@]}"
else
    chroot "$akar" apk add "${paket[@]}"
fi
if [[ ! -x "$akar/usr/bin/chocolate-doom" ]]; then
    bash tools/permainan.sh
fi
bash tools/kubus.sh
# Kedua aplikasi ini belum tersedia di cabang 3.21.
chroot "$akar" apk add -X https://dl-cdn.alpinelinux.org/alpine/v3.22/community -X https://dl-cdn.alpinelinux.org/alpine/edge/testing netsurf=3.11-r1 quakespasm=0.97.0-r0
cp desktop/os-release "$akar/usr/lib/os-release"
mkdir -p "$akar/usr/local/bin"
install -m755 desktop/terminal-nusa desktop/latar-nusa "$akar/usr/local/bin/"
cp -r src/software "$akar/tmp/"
chroot "$akar" bash -ec '
cd /tmp/software
gcc -O2 test/main.c test/utils.c -o /usr/local/bin/testing
gcc -O2 drawimg/main.c -o /usr/local/bin/drawimg
gcc -nostdlib -static badtest/badtest.c badtest/start.S -o /usr/local/bin/a
gcc -Wall -O2 pesisir.c -I/usr/include/freetype2 -lXft -lX11 -lpng -o /usr/local/bin/nusa-info
'
cp -r target/root/. "$akar/root/"
chroot "$akar" env HOME=/root jwm -p
