#!/usr/bin/env python3
"""Draw firmware screens on the host and save them as PNG files.

Compiles the real activities, themes, fonts and FreeInkUI against small stubs
of the hardware, so a picture shows what the panel shows, pixel for pixel.
"""

import argparse
import filecmp
import os
from pathlib import Path
import shutil
import subprocess
import sys

from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BUILD = HERE / "build"
THEMES = {"classic": 0, "lyra": 1, "lyra3": 2, "roundedraff": 3}


def run(*command: object) -> None:
    result = subprocess.run([str(part) for part in command], cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        sys.exit(f"{result.stdout[-3000:]}\n{result.stderr[-6000:]}")


def update(source: Path, target: Path) -> None:
    """Copy a file only when it changed, so make rebuilds only what it must."""
    if not target.exists() or not filecmp.cmp(source, target, shallow=False):
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)


def generate() -> None:
    fresh = BUILD / "fresh"
    fresh.mkdir(parents=True, exist_ok=True)
    run(sys.executable, "scripts/gen_i18n.py", "lib/I18n/translations", fresh)
    # I18n.h includes the keys beside it, and lib/I18n may hold those of an older firmware build.
    for name in ("I18n.h", "I18n.cpp"):
        shutil.copyfile(ROOT / "lib/I18n" / name, fresh / name)
    for file in fresh.iterdir():
        update(file, BUILD / "gen/i18n" / file.name)

    fonts = BUILD / "gen/fonts"
    fonts.mkdir(parents=True, exist_ok=True)
    run(sys.executable, "lib/EpdFont/scripts/share_builtin_tables.py", "lib/EpdFont/builtinFonts", fonts)


def save_sheet(images: list[Image.Image], path: Path) -> None:
    gap = 24
    columns = min(len(images), 4 if images[0].height > images[0].width else 2)
    width, height = images[0].width + gap, images[0].height + gap
    rows = (len(images) + columns - 1) // columns
    sheet = Image.new("L", (columns * width + gap, rows * height + gap), 150)
    for index, image in enumerate(images):
        sheet.paste(image, (gap + index % columns * width, gap + index // columns * height))
    sheet.save(path)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("filter", nargs="?", default="", help="draw only the screens whose name contains this text")
    parser.add_argument("-o", "--output", type=Path, default=BUILD / "out", help="output directory (default: %(default)s)")
    parser.add_argument("--theme", choices=THEMES, default="lyra")
    parser.add_argument("--english", action="store_true", help="English instead of German")
    parser.add_argument("--landscape", action="store_true")
    parser.add_argument("--buttons", action="store_true", help="the X4 Classic: button hints and no touch")
    parser.add_argument("--empty", action="store_true", help="no recorded data")
    parser.add_argument("--no-clock", action="store_true", help="clock not set")
    args = parser.parse_args()

    generate()
    run("make", "-s", "-C", HERE, f"-j{os.cpu_count()}")

    environment = dict(os.environ, PREVIEW_THEME=str(THEMES[args.theme]))
    for option in ("english", "landscape", "buttons", "empty", "no_clock"):
        if getattr(args, option):
            environment[f"PREVIEW_{option.upper()}"] = "1"
    frames = BUILD / "frames"
    frames.mkdir(exist_ok=True)
    for old in frames.glob("*.pgm"):
        old.unlink()
    subprocess.run([BUILD / "preview", frames, args.filter], env=environment, check=True)

    files = sorted(frames.glob("*.pgm"), key=lambda file: file.stat().st_mtime_ns)
    if not files:
        sys.exit(f"No screen name contains '{args.filter}'")
    args.output.mkdir(parents=True, exist_ok=True)
    images = []
    for file in files:
        image = Image.open(file).convert("L")
        image.save(args.output / f"{file.stem}.png")
        images.append(image)
    save_sheet(images, args.output / "sheet.png")
    print(f"{len(files)} screens and sheet.png in {args.output}")


if __name__ == "__main__":
    main()
