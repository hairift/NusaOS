#!/bin/bash
set -euo pipefail
mkdir -p build/gim
tar -xf build/alpine-*.tar.gz -C build/gim
cp /etc/resolv.conf build/gim/etc/
chroot build/gim apk add build-base sdl2-dev sdl2_mixer-dev sdl2_net-dev libpng-dev autoconf automake libtool
curl -fsSL https://github.com/chocolate-doom/chocolate-doom/archive/refs/tags/chocolate-doom-3.1.0.tar.gz -o build/doom.tar.gz
echo "f2c64843dcec312032b180c3b2f34b4cb26c4dcdaa7375a1601a3b1df11ef84d  build/doom.tar.gz" | sha256sum -c -
tar -xf build/doom.tar.gz -C build/gim/tmp
if [[ ! -e build/gim/dev/null ]]; then mknod -m 666 build/gim/dev/null c 1 3; fi
chroot build/gim sh -c 'cd /tmp/chocolate* && autoreconf -fi && ./configure && make -j4'
cp build/gim/tmp/chocolate*/src/chocolate-doom build/root/usr/bin
chroot build/root apk add sdl2 sdl2_mixer sdl2_net
