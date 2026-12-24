# CrossPoint Reader — Durable Context

Keep this file focused on repo-specific gotchas that are worth reusing in future sessions.

## FreeInk SDK

Refer to https://freeink.org/llms.txt for guidance.

## Simulator

- Simulator patches belong in the adjacent `crossink-simulator` repo.
- The valid local simulator env in this repo is `simulator`, and `pio run -e simulator` currently builds cleanly.
- The simulator `PNGdec` stub in `crossink-simulator/src/PNGdec.h` needs to mirror the real API shape used by app code, including `hasAlpha()` and `getTransparentColor()`, even though decode still fails intentionally.
- Known simulator limits:
  - No image rendering: `platformio.ini` ignores `hal`, `PNGdec`, and `JPEGDEC`, so image decoders are intentionally absent.
  - JPEGDEC stub always fails; `JPEGDEC fallback: open failed (err=-1)` is expected in simulator.
  - `esp_deep_sleep_start()` is a no-op in simulator.
  - `HalStorage` uses POSIX file access under `./fs_` and allows multiple readers, unlike real hardware.

## Real Hardware / Storage

- SdFat on hardware allows only one open reader per file path at a time. If a fallback needs to reopen the same file, close the first handle before reopening.

## Rendering / Reader Pipeline

- `lib/Epub/Epub/Page.cpp`: images must render only in `GfxRenderer::BW`; grayscale passes are text anti-aliasing passes only.
- Kindle EPUBs may contain paired high-res and old-Kindle fallback images. `ChapterHtmlSlimParser` should skip `<img>` nodes with `data-AmznRemoved-M8` to avoid duplicate stacked images.
- After image/layout pipeline changes that affect cached EPUB output, clear the affected `.crosspoint/epub_<hash>/` cache if behavior looks stale.

## UI Consistency

- Use FreeInkUI SDK components and input routing for list-style screens where possible. Row rendering, touch targets,
  hit testing, and pagination should share the same FreeInkUI list configuration instead of custom touch scaling.

## Heap Baselines (X4 hardware, SD card font)

- A normal resume-into-partial reading session runs at ~85-90KB free / ~49KB maxAlloc by
  the first watermark crossing (Epub metadata + x-locations + resident glyph caches).
  Do not read mid-range heap numbers as session degradation without checking the scenario.
- SD-font section builds cost ~38-50KB at cold start; the 4-style advance-table prewarm
  (~30KB incl. 16KB contiguous scratch) dominates and is skipped below 80KB free.

## Misc Repo Gotchas

- POSIX TZ signs are inverted from ISO 8601 in `TimeStore::applyTimezone()`: `"UTC-1"` means UTC+1.
- `LyraTheme::drawHeader()` does not call `BaseTheme::drawHeader()`, so header changes in the base theme must be duplicated in Lyra if needed.

## InkyDinky (this fork)

InkyDinky is this repo's firmware for the Xteink X3 (fork of CrossInk). Release 1.0 on branch `fix/review-fixes`.

Owner's standing rules:
- "qa" means quick answer: short, no preamble.
- Commit and push only when the owner says "push"; a Stop hook asks every turn, so answer that the work waits for "push".
- Readers must never need GitHub to install or use it.
- AI-made or stock-derived frames go in the release pack only with the owner's OK, never in the repo.
  No "Escher" in names; Elf frames are dropped.
- Plan before big changes.

Product facts:
- Themes: Rehab (enum QUIET), Lyra Carousel, Dashboard, Minimal.
- "Check for updates" is hidden: the online updater follows CrossInk's releases. Updates ship as a new .bin
  through SD Card Firmware Update. CrossInk 2.0's What's New stays in Settings only
  (`RELEASE_NOTES_SHOW_ON_FIRST_RUN`).
- User guide: `docs/inkydinky-guide.md`.

Frames (`/frames/*.bmp` on the card, 528×792, 1- or 2-bit):
- `src/util/HomeFrame.cpp` measures the clear column from the centre outward. The column must stay ≥55% of the
  screen wide, and each inset is capped at `ScreenInsets::MAX_FRAME_INSET` (176). A frame whose opening is
  shorter than that makes themes draw over the art.
- Prompt standard for AI art: portrait 2:3, line art on white, no gradients. Empty double-bordered box with
  left/right edges 20–22% in, top 17–20%, bottom 80–82%. Nothing may cross into the box; keep the bottom
  6% light (button hints sit there).
- Check new frames with `scripts/ui_audit.py` (ui-audit skill).

Cloud build gotchas:
- `simulator-X3` and `default` share `.pio/build`; after a `platformio.ini` change each build wipes the other.
  Do simulator work first and build the firmware last.
- Release version: `CROSSINK_RELEASE_VERSION=1.0 pio run -e default`.
- Simulator needs `libsdl2-dev libwolfssl-dev libssl-dev`; clang-format must be version 21.
