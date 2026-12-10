---
title: Custom Themes
nav_order: 9
---

# Custom Themes (layout files)

The **Custom** theme reads its Home layout from a small file on the SD card, so a new look needs a file and no firmware update.

1. Make a folder called `themes` at the top of the SD card.
2. Copy one or more `.json` layout files into it. A number at the start of a file name sets the order and is hidden, so `02 Soft Books.json` appears as **Soft Books**.
3. On the device open **Home > Theme**. Each layout file is listed under UI Theme. Choose one.

Custom is for button devices. It works with any frame, which is chosen separately in the same screen.

## What a layout file can say

Every key is optional. A file starts from the Quiet look and changes only what it names. Unknown keys are ignored, and a wrong value keeps the default, so a typo never breaks Home. A file that is not valid JSON, or is larger than 2 KB, is skipped (the device shows Quiet instead and logs why).

| Key | Values | What it does |
| --- | --- | --- |
| `name` | text | A label for you. The picker shows the file name. |
| `page` | `"quiet"`, `"cover"` | `quiet` is a white page with the cover fitted above the title. `cover` makes the cover fill the page. |
| `sideBooks` | `true`, `false` | Shows the previous and next book beside the cover (quiet only). Left and Right then switch between your three most recent books, like the Lyra Carousel, and carry on into the icons. Select opens the book that is in the middle. |
| `titleBox` | `true`, `false` | Draws the title block inside a rounded box. |
| `author` | `true`, `false` | Shows the author. |
| `progress` | `true`, `false` | Shows the progress bar and the percentage. |
| `menu` | `"row"`, `"cards"` | `row` is the Lyra Carousel's row of icons with the selected name above it (the default for every new page). `cards` is a row of boxed icon cards. |
| `cards` | `3`, `5`, `7` | How many boxed icon cards are visible at once (cards menu only). |
| `cardLabel` | `true`, `false` | Shows the selected card's name under the row. |
| `dots` | `true`, `false` | Shows the position dots. |
| `icons` | `"carousel"`, `"classic"` | Cards menu only: the Lyra Carousel icon set, or the original Cover set. |

Space that a hidden part would have used goes to the cover.

## Examples

A white page with the neighbouring books:

```json
{ "name": "Quiet Books", "page": "quiet", "sideBooks": true }
```

Only the cover and the title, with three cards:

```json
{ "name": "Bare", "page": "quiet", "sideBooks": false, "author": false, "progress": false, "dots": false }
```

The cover filling the page with seven cards:

```json
{ "name": "Cover Wide", "page": "cover", "titleBox": true, "menu": "cards", "cards": 7, "icons": "classic" }
```
