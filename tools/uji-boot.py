"""Uji boot ISO melalui QEMU tanpa memasang disk pengguna."""
import argparse
import socket
import subprocess
import tempfile
import time
from pathlib import Path

opsi = argparse.ArgumentParser()
opsi.add_argument("iso", type=Path, nargs="?", default=Path("NusaOS.iso"))
opsi.add_argument("--ram", type=int, default=4096)
opsi.add_argument("--batas", type=int, default=900, help="Batas total dalam detik")
opsi.add_argument("--scsi", action="store_true", help="Pakai pembaca CD virtio-scsi")
arg = opsi.parse_args()
iso = arg.iso.resolve(strict=True)
hasil = Path("build/uji")
hasil.mkdir(exist_ok=True, parents=True)
catatan = hasil / "serial.log"
mulai = time.monotonic()


def tunggu(syarat, nama):
    while not syarat():
        if mesin.poll() is not None:
            raise RuntimeError("QEMU berhenti saat menunggu " + nama)
        if time.monotonic() - mulai > arg.batas:
            raise TimeoutError("Batas waktu terlewati saat menunggu " + nama)
        time.sleep(1)
    print(f"{time.monotonic() - mulai:.0f} detik — {nama}", flush=True)


def baca():
    isi = catatan.read_text(errors="replace") if catatan.exists() else ""
    if "Kernel panic" in isi or "Killing task" in isi:
        raise RuntimeError(isi[-1000:])
    return isi


def perintah(teks):
    monitor.sendall((teks + "\n").encode())
    time.sleep(0.5)


def rekam(nama):
    tujuan = (hasil / (nama + ".ppm")).resolve()
    tujuan.unlink(missing_ok=True)
    perintah(f'screendump "{tujuan}"')
    tunggu(lambda: tujuan.exists() and tujuan.stat().st_size > 1000, nama)


with tempfile.TemporaryDirectory() as direktori:
    soket = Path(direktori) / "monitor"
    media = ["-cdrom", str(iso)]
    if arg.scsi:
        media = ["-device", "virtio-scsi-pci,id=scsi",
                 "-drive", f"file={iso},media=cdrom,if=none,id=cd,format=raw,readonly=on",
                 "-device", "scsi-cd,drive=cd,bus=scsi.0,bootindex=1"]
    catatan.unlink(missing_ok=True)
    mesin = subprocess.Popen([
        "qemu-system-x86_64", "-accel", "tcg", "-cpu", "max",
        "-m", str(arg.ram), "-vga", "vmware", "-nic", "user,model=e1000",
        "-display", "none", "-serial", f"file:{catatan}", "-no-reboot",
        "-monitor", f"unix:{soket},server,nowait", *media
    ])
    try:
        tunggu(soket.exists, "monitor")
        with socket.socket(socket.AF_UNIX) as monitor:
            monitor.connect(str(soket))
            tunggu(lambda: "REACHED SYSTEM" in baca(), "kernel")
            tunggu(lambda: "[proses] /usr/bin/jwm" in baca(), "pengelola jendela")
            time.sleep(50)
            rekam("desktop")
            perintah("sendkey ctrl-alt-i")
            tunggu(lambda: "[proses] /usr/local/bin/nusa-info" in baca(), "panel informasi")
            time.sleep(25)
            rekam("tentang")
            perintah("sendkey alt-f4")
            time.sleep(3)
            perintah("sendkey ctrl-alt-t")
            tunggu(lambda: "[proses] /usr/bin/st" in baca(), "terminal")
            time.sleep(36)
            for tombol in [*"fastfetch", "ret"]:
                perintah("sendkey " + tombol)
            tunggu(lambda: "[proses] /usr/bin/fastfetch" in baca(), "Fastfetch")
            time.sleep(25)
            rekam("fastfetch")
            baca()
            print("Periksa tampilan berkas PPM di", hasil)
    finally:
        mesin.terminate()
        try:
            mesin.wait(timeout=10)
        except subprocess.TimeoutExpired:
            mesin.kill()
            mesin.wait()
