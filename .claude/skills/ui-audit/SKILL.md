---
name: ui-audit
description: Hunt for visual and layout bugs across every Home theme, frame and key screen of the InkyDinky/CrossInk firmware before a release. Use after any UI, theme, frame, font or layout change, when the user reports a graphic glitch, or before building a release candidate.
---

# UI Audit

Graphic bugs on this firmware come from a handful of causes: a frame shrinking
the clear area, text that does not fit its box, menus with more items than rows,
images shrunk from already-dithered bitmaps, and the clock or status bar
colliding with page content. Check every theme against every frame, not just the
one you changed.

## 1. Run the audit

Build the simulator, then run the gallery for no frame and every frame:

```bash
pio run -e simulator-X3
python3 scripts/ui_audit.py --book <book.epub> \
  --books "a.epub|Title|Author;b.epub|Title|Author;c.epub|Title|Author;d.epub|Title|Author" \
  --frames-dir <folder of 528x792 frame BMPs> --out <scratch>/audit
```

Use real-looking fixture books with matching titles and covers (never a real
book's title on another book's cover). Four or more books exercise the
Carousel's side books.

The script writes `report.md` (automatic flags) and `sheet-<frame>.png`
(every captured screen for that frame).

## 2. Read the automatic flags

- **over frame**: pixels drawn where the frame is white outside the measured
  clear area (the firmware stamps the frame last, so this is content leaking
  into the border). Fix the layout to use `getScreenSafeArea` / `HomeFrame::insets`.
- **dark**: more than ~55% of the screen is black. Usually a cover shrunk with
  nearest-neighbour from a 1-bit bitmap, or an inverted panel. `GfxRenderer`
  averages and re-dithers when shrinking in BW mode; check the draw goes
  through `drawBitmap`/`drawBitmap1Bit`, not a custom loop.

## 3. Review every contact sheet by eye

Open each `sheet-*.png` (Read tool) and check, screen by screen:

| Check | Typical cause |
|---|---|
| Text overlapping text (date over time, labels over icons) | Two elements placed from the same top Y |
| Text cut off or ellipsised badly | Fixed widths inside a narrowed (framed) area |
| Menu with items missing at the bottom, no scroll bar | Row height not fitted to the clear area |
| Item touching or crossing the frame artwork | Layout ignoring `HomeFrame::insets` |
| Covers dark, blotchy or with lost detail | Shrinking dithered bitmaps without averaging |
| Wrong or placeholder data (Jan 01 2000, 00:00) | Clock not set; must show nothing instead |
| Button hints not over the physical buttons | Hint positions derived from a narrowed rect |
| Selected item not obvious | Missing highlight in that theme |

Also look at the frame-specific shapes: corner ornaments (an elf, baubles)
shrink the clear area from the middle row outward, so the top of the page may
start lower than expected.

## 4. Report and fix

List each finding with the frame, screen, what is wrong and the likely cause,
then fix, rebuild, and re-run the audit for the affected frames. A release is
ready when `report.md` has no flags you have not explained and every sheet has
been reviewed.

On device, confirm the fixes with the same frame and theme: the simulator shows
black and white only, so check four-tone frames' greys on the X3 itself.
