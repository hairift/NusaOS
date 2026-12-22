#!/bin/bash
# Gunakan berkas biasa untuk MBR dan ESP agar disk fisik tidak tersentuh.
set -euo pipefail
citra=build/disk-baru.img
truncate -s 0 "$citra"
truncate -s 68M "$citra"
cat build/iso/akar.img >> "$citra"
printf 'label: dos\n2048,131072,c,*\n139264,,83\n' | sfdisk --no-reread "$citra"
partisi="$citra@@1048576"
mformat -i "$partisi" -F -T 131072 ::
src/bootloader/limine/limine bios-install "$citra"
mmd -i "$partisi" ::limine ::EFI ::EFI/BOOT
mcopy -i "$partisi" src/bootloader/limine/limine-bios.sys target/boot/limine/limine.conf ::limine/
mcopy -i "$partisi" src/bootloader/limine/BOOTX64.EFI ::EFI/BOOT/
mcopy -i "$partisi" target/boot/kernel.bin ::/
mv "$citra" disk.img
