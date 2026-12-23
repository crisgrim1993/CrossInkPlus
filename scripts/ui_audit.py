#!/usr/bin/env python3
"""UI audit: run the Home gallery in the simulator with every frame, then check it.

For each frame (and no frame) it captures every Home theme and the key screens,
then:
  * builds one contact sheet per frame (all screens) for a human or model to review;
  * flags pixels drawn on top of a frame's artwork (outside the clear area the
    firmware measures, where the frame itself is white);
  * flags screens that are unusually dark (smudgy covers, inverted panels);
  * writes report.md summarising the findings.

Example:
  python3 scripts/ui_audit.py --frames-dir /path/to/frames --books "a.epub|Title|Author;..." --out /tmp/audit
The simulator must already be built: pio run -e simulator-X3
"""
from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
WIDTH, HEIGHT = 528, 792
HINT_ZONE = 64  # bottom rows where button hints are drawn over thick frames
INSET = 30  # firmware minimum inset (HomeFrame INSET)


def load_frame(path: Path) -> Image.Image:
    """Frames may be 2-bit BMPs, which PIL cannot open: read 1/2/4/8-bit palette BMPs here."""
    try:
        return Image.open(path).convert("L")
    except OSError:
        pass
    import struct

    data = path.read_bytes()
    offset = struct.unpack_from("<I", data, 10)[0]
    header = struct.unpack_from("<I", data, 14)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    colours = struct.unpack_from("<I", data, 46)[0] or (1 << bpp)
    pal_start = 14 + header
    palette = []
    for i in range(colours):
        b, g, r, _ = data[pal_start + 4 * i: pal_start + 4 * i + 4]
        palette.append((r * 299 + g * 587 + b * 114) // 1000)
    top_down = height < 0
    height = abs(height)
    row_bytes = ((width * bpp + 31) // 32) * 4
    img = Image.new("L", (width, height), 255)
    px = img.load()
    per_byte = 8 // bpp
    mask = (1 << bpp) - 1
    for row in range(height):
        y = row if top_down else height - 1 - row
        base = offset + row * row_bytes
        for x in range(width):
            byte = data[base + x // per_byte]
            shift = 8 - bpp * (x % per_byte + 1)
            px[x, y] = palette[(byte >> shift) & mask]
    return img


def clear_rect(frame: Path) -> tuple[int, int, int, int]:
    """Mirror HomeFrame::measureInsets: the centred column the layout may use."""
    img = load_frame(frame)
    if img.size != (WIDTH, HEIGHT):
        return (INSET, INSET, WIDTH - INSET, HEIGHT - INSET)
    px = img.load()
    centre = WIDTH // 2

    def dark(x: int, y: int) -> bool:
        return px[x, y] < 250

    reach = []
    for y in range(HEIGHT):
        left = 0
        for x in range(centre, -1, -1):
            if dark(x, y):
                left = x + 1
                break
        right = WIDTH
        for x in range(centre, WIDTH):
            if dark(x, y):
                right = x
                break
        reach.append(min(centre - left, right - centre))
    min_half = WIDTH * 55 // 200
    mid = HEIGHT // 2
    half = reach[mid]
    if half < min_half:
        return (INSET, INSET, WIDTH - INSET, HEIGHT - INSET)
    top = bottom = mid
    up = down = True
    uy, dy = mid - 1, mid + 1
    while up or down:
        if up:
            if uy < 0 or min(half, reach[uy]) < min_half:
                up = False
            else:
                half = min(half, reach[uy])
                top = uy
        if down:
            if dy >= HEIGHT or min(half, reach[dy]) < min_half:
                down = False
            else:
                half = min(half, reach[dy])
                bottom = dy
        uy -= 1
        dy += 1

    def edge(v: int) -> int:
        return v + 6 if v > INSET else INSET

    t, b, l = edge(top), edge(HEIGHT - 1 - bottom), edge(centre - half)
    return (l, t, WIDTH - l, HEIGHT - b)


def intrusion(capture: Path, frame: Path | None) -> int:
    """Black pixels outside the clear area where the frame itself is white."""
    if frame is None:
        return 0
    cap = Image.open(capture).convert("L")
    fr = load_frame(frame).resize(cap.size)
    l, t, r, b = clear_rect(frame)
    cp, fp = cap.load(), fr.load()
    count = 0
    for y in range(cap.height - HINT_ZONE):
        for x in range(cap.width):
            if l <= x < r and t <= y < b:
                continue
            if fp[x, y] >= 250 and cp[x, y] < 128:
                count += 1
    return count


def darkness(capture: Path) -> float:
    img = Image.open(capture).convert("L")
    hist = img.histogram()
    return sum(hist[:128]) / (img.width * img.height)


def run_gallery(env: str, book: str, books: str, frame: Path | None, out: Path) -> bool:
    out.mkdir(parents=True, exist_ok=True)
    cmd = [sys.executable, str(ROOT / "scripts/run_simulator_smoke_test.py"), "--env", env, "--no-build", "--book",
           book, "--home-gallery", "--home-books", books, "--status-bar-captures", str(out), "--timeout", "800"]
    if frame is not None:
        cmd += ["--home-frame", str(frame)]
    log = out.with_suffix(".log")
    with log.open("w") as handle:
        result = subprocess.run(cmd, stdout=handle, stderr=subprocess.STDOUT, cwd=ROOT, timeout=1000)
    return result.returncode == 0


def contact_sheet(shots: list[Path], target: Path, cols: int = 6) -> None:
    if not shots:
        return
    ims = [Image.open(s).convert("L") for s in shots]
    w, h = ims[0].size
    rows = (len(ims) + cols - 1) // cols
    sheet = Image.new("L", (cols * (w + 16), rows * (h + 16)), 150)
    for i, im in enumerate(ims):
        sheet.paste(im, ((i % cols) * (w + 16), (i // cols) * (h + 16)))
    sheet.resize((sheet.width // 3, sheet.height // 3)).save(target)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--env", default="simulator-X3")
    parser.add_argument("--book", required=True, help="EPUB the gallery opens")
    parser.add_argument("--books", required=True, help='Home books: "path|Title|Author;..."')
    parser.add_argument("--frames-dir", help="Folder of frame BMPs to audit (each one is a gallery run)")
    parser.add_argument("--frame", action="append", default=[], help="A single frame BMP (repeatable)")
    parser.add_argument("--no-plain", action="store_true", help="Skip the run without a frame")
    parser.add_argument("--out", required=True)
    parser.add_argument("--dark-limit", type=float, default=0.55, help="Flag screens darker than this share")
    parser.add_argument("--intrusion-limit", type=int, default=40, help="Flag more stray pixels than this")
    args = parser.parse_args()

    frames: list[Path | None] = [] if args.no_plain else [None]
    if args.frames_dir:
        frames += sorted(Path(args.frames_dir).glob("*.bmp"))
    frames += [Path(f) for f in args.frame]
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    lines = ["# UI audit", "", "| Frame | Screen | Darkness | Stray pixels on frame | Flag |", "|---|---|---|---|---|"]
    flagged = 0
    for frame in frames:
        name = frame.stem.replace(" ", "_") if frame else "no-frame"
        target = out / name
        if not run_gallery(args.env, args.book, args.books, frame, target):
            lines.append(f"| {name} | (gallery failed, see {target.with_suffix('.log').name}) | | | FAIL |")
            flagged += 1
            continue
        shots = sorted(target.glob("*.pgm"))
        contact_sheet(shots, out / f"sheet-{name}.png")
        for shot in shots:
            # The frame picker shows other frames, so its screens are not checked against this one.
            home_screen = shot.stem.startswith(("framed-", "home-", "live-theme", "sleep-"))
            stray = intrusion(shot, frame) if (frame and home_screen) else 0
            dark = darkness(shot)
            flag = []
            if dark > args.dark_limit:
                flag.append("dark")
            if stray > args.intrusion_limit:
                flag.append("over frame")
            if flag:
                flagged += 1
            lines.append(f"| {name} | {shot.stem} | {dark:.2f} | {stray} | {', '.join(flag)} |")
    lines += ["", f"{flagged} flagged. Contact sheets: sheet-*.png (review each by eye for overlaps, cut-off text, "
              "menus that don't fit, smudgy covers)."]
    (out / "report.md").write_text("\n".join(lines) + "\n")
    print(f"{flagged} flagged; report at {out / 'report.md'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
