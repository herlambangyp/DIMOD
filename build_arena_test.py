
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
SOURCE = ROOT / "mods" / "arena_single_spawn_test" / "data"
DESKTOP = Path.home() / "Desktop"
OUTPUT = DESKTOP / "Data3.pak"

TARGET = "data/dlc/ai/spawners/arena_a_simpleprogram.scr"

if not SOURCE.is_dir():
    raise SystemExit(f"[ERROR] Folder tidak ditemukan: {SOURCE}")

script = SOURCE / "dlc" / "ai" / "spawners" / "arena_a_simpleprogram.scr"

if not script.is_file():
    raise SystemExit(f"[ERROR] Script tidak ditemukan: {script}")

DESKTOP.mkdir(parents=True, exist_ok=True)

with ZipFile(OUTPUT, "w", ZIP_DEFLATED) as archive:
    for file in SOURCE.rglob("*"):
        if file.is_file():
            archive_name = file.relative_to(SOURCE.parent).as_posix()
            archive.write(file, archive_name)

with ZipFile(OUTPUT, "r") as archive:
    files = archive.namelist()

    if TARGET not in files:
        OUTPUT.unlink(missing_ok=True)
        raise SystemExit("[ERROR] Struktur archive tidak sesuai!")

print("[SUCCESS] Data3.pak berhasil dibuat.")
print(f"Lokasi: {OUTPUT}")
print("Isi archive:")
for name in files:
    print(f"  {name}")
