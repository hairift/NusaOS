#!/bin/bash
set -euo pipefail
akar=build/root
limine=src/bootloader/limine
iso=build/iso
mkdir -p "$iso"/{limine,EFI/BOOT} "$akar/opt/nusa"
cp -r desktop/. "$akar/opt/nusa/"
cp -r target/{etc,files,root,fonts,lorem.zip} "$akar/"
cp desktop/os-release "$akar/usr/lib/os-release"
ln -sfn /bin/bash "$akar/bin/sh"
ln -sfn /usr/share/zoneinfo/Asia/Jakarta "$akar/etc/localtime"
cp target/boot/kernel.bin "$iso/"
cp "$limine"/limine-{bios.sys,bios-cd.bin,uefi-cd.bin} "$iso/limine/"
cp "$limine/BOOTX64.EFI" "$iso/EFI/BOOT/"
cp target/boot/limine/limine.conf "$iso/limine/"
echo '    module_path: boot():/akar.img' >> "$iso/limine/limine.conf"
mkdir -p "$akar/tmp/.X11-unix"
chmod 1777 "$akar/tmp/.X11-unix"
if mountpoint -q "$akar/proc"; then exit 1; fi
truncate -s 0 "$iso/akar.img"
mke2fs -q -F -t ext2 -b 4096 -O ^dir_index -L NusaOS -d "$akar" "$iso/akar.img" 1152M
if [[ ${1:-} == disk ]]; then exec bash tools/disk-nusa.sh; fi
xorriso -as mkisofs -V NUSAOS -b limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label "$iso" -o NusaOS.iso
"$limine/limine" bios-install NusaOS.iso
