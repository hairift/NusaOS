SHELL := /bin/bash
.PHONY: iso kernel disk qemu clean aplikasi vmware
.NOTPARALLEL:

iso: kernel aplikasi
	bash tools/citra.sh

kernel:
	bash tools/kernel/uacpi.sh
	$(MAKE) -C src/kernel -j4

aplikasi:
	bash src/bootloader/assert.sh
	bash tools/rakit.sh

disk: kernel aplikasi
	bash tools/citra.sh disk

qemu:
	qemu-system-x86_64 -accel tcg -cpu max -m 4096 -device virtio-scsi-pci,id=scsi -drive file=NusaOS.iso,media=cdrom,if=none,id=cd,format=raw,readonly=on -device scsi-cd,drive=cd,bus=scsi.0,bootindex=1 -nic user,model=e1000 -vga vmware -serial stdio

vmware:
	qemu-img convert -f raw disk.img -O vmdk disk.vmdk

clean:
	$(MAKE) -C src/kernel clean
	rm -f target/boot/kernel.bin
