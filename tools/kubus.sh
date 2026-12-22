#!/bin/bash
# Jalankan perender perangkat lunak tanpa ketergantungan GLX.
set -euo pipefail
versi=b234c4fd1184a380dca07a021dd8e6759fbcf6fa
sumber=build/kubus
akar=build/root
if [[ ! -d $sumber/.git ]]; then git init -q "$sumber"; fi
git -C "$sumber" fetch --depth=1 https://github.com/ClassiCube/ClassiCube.git "$versi"
tempat=$(mktemp -d "$akar/tmp/kubus.XXXXXXXX")
git -C "$sumber" archive "$versi" src third_party Makefile misc license.txt credits.txt | tar xf - -C "$tempat"
chroot "$akar" sh -ec "cd /${tempat#"$akar"/}
make PLAT=linux -j4 CFLAGS='-O1 -DCC_GFX_BACKEND=1 -fvisibility=hidden' LIBS='-lX11 -lXi -lpthread -ldl -lm'
cp ClassiCube /usr/bin/"
mkdir -p "$akar/usr/share/doc/ClassiCube" "$akar/root/Kubus/texpacks"
cp "$tempat"/{license,credits}.txt "$akar/usr/share/doc/ClassiCube/"
cp "$tempat/misc/cc_textures.zip" "$akar/root/Kubus/texpacks/default.zip"
rm -rf -- "$tempat"
