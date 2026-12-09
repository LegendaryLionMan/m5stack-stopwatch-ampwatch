"""tools/release_package.py — Package verified AMP Watch ESP32-S3 release binaries and SHA256SUMS."""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
BUILD_DIR = ROOT / ".pio" / "build" / "m5stack-stopwatch"


def find_esptool_python() -> Path:
    candidates: list[Path] = []
    if pio := (shutil.which("pio") or shutil.which("platformio")):
        pio_dir = Path(pio).resolve().parent
        candidates.extend([
            pio_dir / "python.exe",
            pio_dir / "python",
            pio_dir / "python3",
            pio_dir.parent / "python.exe",
            pio_dir.parent / "bin" / "python3",
        ])
    for rel in ("Scripts/python.exe", "bin/python", "bin/python3"):
        candidates.append(Path.home() / ".platformio" / "penv" / rel)
    candidates.append(Path(sys.executable))
    for exe_name in ("python3", "python"):
        if found := shutil.which(exe_name):
            candidates.append(Path(found))

    for candidate in candidates:
        if not candidate.is_file():
            continue
        probe = subprocess.run([str(candidate), "-c", "import serial"], capture_output=True)
        if probe.returncode == 0:
            return candidate
    return Path(sys.executable)


def find_esptool_py() -> Path:
    pkg_dir = Path.home() / ".platformio" / "packages" / "tool-esptoolpy"
    candidate = pkg_dir / "esptool.py"
    if candidate.is_file():
        return candidate
    for p in (Path.home() / ".platformio" / "packages").rglob("esptool.py"):
        if p.is_file():
            return p
    raise FileNotFoundError("Could not locate tool-esptoolpy/esptool.py under ~/.platformio/packages.")


def find_boot_app0() -> Path:
    pkg_dir = Path.home() / ".platformio" / "packages" / "framework-arduinoespressif32"
    candidate = pkg_dir / "tools" / "partitions" / "boot_app0.bin"
    if candidate.is_file():
        return candidate
    for p in (Path.home() / ".platformio" / "packages").rglob("boot_app0.bin"):
        if p.is_file():
            return p
    raise FileNotFoundError("Could not locate boot_app0.bin under ~/.platformio/packages.")


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def package_release(version: str, out_dir: Path, build: bool) -> list[Path]:
    ver = version if version.startswith("v") else f"v{version}"
    if build:
        pio = shutil.which("pio") or shutil.which("platformio")
        if not pio:
            raise FileNotFoundError("PlatformIO CLI ('pio') is required to build firmware.")
        subprocess.run([pio, "run", "-e", "m5stack-stopwatch"], cwd=ROOT, check=True)

    bootloader = BUILD_DIR / "bootloader.bin"
    partitions = BUILD_DIR / "partitions.bin"
    firmware = BUILD_DIR / "firmware.bin"
    for req in (bootloader, partitions, firmware):
        if not req.is_file():
            raise FileNotFoundError(f"Missing build artifact: {req}. Run 'pio run -e m5stack-stopwatch' first.")

    esptool_py = find_esptool_py()
    boot_app0 = find_boot_app0()

    out_dir.mkdir(parents=True, exist_ok=True)
    factory_bin = out_dir / f"ampwatch-{ver}-factory.bin"
    app_bin = out_dir / f"ampwatch-{ver}-firmware.bin"
    owner_card = out_dir / "quick-reference.html"
    checksums = out_dir / "SHA256SUMS.txt"

    subprocess.run(
        [
            str(find_esptool_python()),
            str(esptool_py),
            "--chip",
            "esp32s3",
            "merge_bin",
            "-o",
            str(factory_bin),
            "--flash_mode",
            "qio",
            "--flash_freq",
            "80m",
            "--flash_size",
            "16MB",
            "0x0000",
            str(bootloader),
            "0x8000",
            str(partitions),
            "0xe000",
            str(boot_app0),
            "0x10000",
            str(firmware),
        ],
        cwd=ROOT,
        check=True,
    )

    shutil.copy2(firmware, app_bin)
    shutil.copy2(ROOT / "quick-reference.html", owner_card)

    artifacts = [factory_bin, app_bin, owner_card]
    lines = [f"{sha256_file(p)}  {p.name}" for p in artifacts]
    checksums.write_text("\n".join(lines) + "\n", encoding="utf-8")
    artifacts.append(checksums)
    return artifacts


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", required=True, help="Release tag (e.g. v1.1.0).")
    parser.add_argument("--out-dir", type=Path, default=None, help="Output folder (default: .tmp/release/<version>).")
    parser.add_argument("--build", action="store_true", help="Compile m5stack-stopwatch before packaging.")
    args = parser.parse_args(argv)

    ver = args.version if args.version.startswith("v") else f"v{args.version}"
    out_dir = args.out_dir or (ROOT / ".tmp" / "release" / ver)
    artifacts = package_release(ver, out_dir, args.build)
    print(f"Packaged release {ver} into {out_dir}:")
    for p in artifacts:
        print(f"  {p.name} ({p.stat().st_size:,} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
