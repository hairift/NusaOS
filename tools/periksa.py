"""Periksa hubungan antarberkas sebelum merakit citra NusaOS."""
import json
import re
import xml.etree.ElementTree as XML
from pathlib import Path

akar = Path(__file__).resolve().parents[1]
panel = XML.parse(akar / "target/root/.jwmrc")
ikon = akar / "desktop/ikon"
for entri in panel.iter():
    if "icon" in entri.attrib:
        XML.parse(ikon / entri.attrib["icon"])
konfigurasi = json.loads(
    (akar / "target/root/.config/fastfetch/config.jsonc").read_text(encoding="utf-8")
)
logo = Path(konfigurasi["logo"]["source"]).relative_to("/opt/nusa")
assert (akar / "desktop" / logo).is_file(), "Logo Fastfetch hilang"
for halaman in [akar / "README.md", *akar.glob("docs/*.md")]:
    for tujuan in re.findall(r"\]\(([^)]+)\)", halaman.read_text(encoding="utf-8")):
        if "://" not in tujuan:
            assert (halaman.parent / tujuan).exists(), (halaman, tujuan)
paket = set((akar / "tools/paket.txt").read_text().splitlines())
assert {"fastfetch", "jwm", "freedoom", "xorg-server", "st", "feh"} <= paket
print("Konfigurasi panel, ikon, tautan lokal, logo dan paket utama tersedia.")
baris = (akar / "desktop" / logo).read_text().splitlines()
assert len(baris) == 18 and max(map(len, baris)) == 47
baris = (akar / "desktop/komodo.txt").read_text().splitlines()
assert len(baris) == 50 and max(map(len, baris)) == 130
assert {"font-jetbrains-mono", "libxi-dev"} <= paket
for item in panel.iter("Program"):
    if item.text and item.text.startswith("latar-nusa "):
        nama = item.text.split()[1]
        berkas = "padar.png" if nama == "padar" else f"latar/{nama}.png"
        assert (akar / "desktop" / berkas).is_file(), nama
