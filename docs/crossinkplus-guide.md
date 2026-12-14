# CrossInkPlus guide

CrossInkPlus is a fork of **CrossInk** (itself a fork of **CrossPoint Reader**) for the Xteink X3. This guide covers installing it, what's new, and how to undo it.

> **Tested on:** Xteink X3 only. The firmware also builds for other CrossInk devices, but those are untested.
> **Unofficial:** you use it at your own risk. Everything below is reversible as long as you keep your `update.bin`.

---

## 1. Install

You need an X3 that already runs **CrossPoint or CrossInk** firmware. If it's still on the stock firmware, install CrossPoint first, using its official guide at crosspointreader.com.

1. **Back up the SD card.** Drag everything on it into a folder on your computer.
2. **Copy the firmware** to the top level of the card (the root, not inside a folder). Keep its name, for example `crossinkplus-x3.bin`. **Leave `update.bin` where it is**; that's your way back.
3. Put the card in the X3 and **plug it into USB power** so the battery can't run out mid-update.
4. On the X3 go to **Settings → System → SD Card Firmware Update**, pick the CrossInkPlus file and confirm. Don't touch it until it restarts (a minute or two).
5. After it restarts you should see **Theme** in the Home menu (it's between *File Transfer* and *Settings*).

### Going back
Put your original `update.bin` at the top of the card, plug in USB, and either run **Settings → System → SD Card Firmware Update** and pick it, or hold **power + the top-left button** to reinstall from `update.bin`. Your books and settings stay on the card.

---

## 2. Themes

Open **Theme** on Home to pick one, or **hold Select (the Menu button) on Home for about a second** to jump to the next. Holding **Back** on Home shows your next recent book.

| Theme | What it is |
|---|---|
| Classic | The original button-list layout |
| Minimal | One big cover with minimal extras |
| Dashboard | Cover plus reading stats |
| Lyra | Current book on top, list underneath |
| Lyra Extended | Three recent books across the top |
| Lyra Carousel | Swipe-style row of covers with an icon bar |
| RoundedRaff | Rounded styling |
| **Cover** (new) | The cover is the page; label and icon cards float on top. Left/Right loop through the cards. |

*Cover* needs a full-size cover image, so the first time you view each book in it, it takes a few seconds to build.

---

## 3. Frames

A frame is a decorative border drawn around Home on **any** theme. Every theme moves its content inside the frame automatically.

1. Put your frames in a folder called **`frames`** at the top of the SD card.
2. On the X3 open **Home → Theme**, scroll to **Frame**, and pick one (or *No frame*).

A leading number sets the order and is hidden, so `03 Pearls.bmp` shows as **Pearls**.

This kit includes six original frames: **Braid, Loops, Pearls, Greek Key, Lotus, Florets**.

### Making your own
- **Size:** 528×792 pixels (the X3 screen), portrait. Other sizes are skipped.
- **Format:** black-and-white **BMP** (1-bit is best). **White is see-through.**
- **Keep the artwork within 30 pixels of the screen edge.** The layouts reserve exactly that much room.
- Name it anything ending in `.bmp`.

A tip for AI image tools: ask for "pure black line art on a pure white background, no grey, no shading", then resize to 528×792 and convert to a 1-bit BMP.

---

## 4. My Words (saved words)

You need a dictionary on the card first (see §8).

1. While reading, open the reader menu and choose **Look Up Word**, then pick a word.
2. On the definition, press the **+ Words** button. The hint changes to **Saved**.
3. Review your list from **Home → My Board → My Words** (or the reader menu). Each entry shows the word, the book and the date. Open one to look it up again, or delete it.

The list is a plain tab-separated text file at `/.crosspoint/my_words.txt`, so you can edit or copy it on a computer.

---

## 5. Favourites

Hold **Select** on a book in **Library** or **Browse Files** and choose **Add to Favourites**. Open **Favourites** from Home, or sort Library by *Favourites*. Favourites follow a book if you rename or move it.

---

## 6. Library shortcuts

- In **Library**, **hold Left or Right** to jump to the previous or next letter, author initial, series or genre.
- Choose **Menu → Jump to**, then pick a letter, then an author, series or genre from a list with book counts.
- Books with several authors appear under each author.

---

## 7. Phone uploads and tidying

1. Open **Home → File Transfer** and join your Wi-Fi (or create the X3's hotspot).
2. On your phone, open the address shown on the X3 and upload a book.
3. EPUBs are filed into **`/Books/Author Name/`**, reusing an existing author folder whatever the spelling, and the reader asks **Open this book?**
4. Sending a book that's already filed doesn't make a second copy, and translators or editors aren't treated as authors.

Turn this off under **Settings → System → Files & Cache → Sort Uploads by Author**. To tidy books already on the card, run **Sort My Books** in the same place. **Back up the card first.** Books in `/Read` are left alone, and progress, bookmarks and favourites follow each book.

**Hotspot security:** the X3's hotspot now has a WPA2 password, shown on screen and in the QR code, so only people you share it with can reach the upload page.

---

## 8. Getting a dictionary

The reader supports **StarDict** dictionaries (files ending `.dict` or `.dict.dz`, `.idx`, `.ifo`).

1. Create a folder **`dictionaries`** at the top of the card.
2. Put the dictionary's folder inside it, for example `dictionaries/WordNet/wordnet.dict`, `wordnet.idx`, `wordnet.ifo`. Don't nest it twice.
3. **Settings → Reader → Dictionary** lets you choose between several.

WordNet (from Princeton) is a free English dictionary that works well. The first lookup can be slow while the reader prepares it; later ones are quick.

---

## 9. Troubleshooting

| Problem | Try this |
|---|---|
| No **Theme** item on Home | The update didn't run. Check the `.bmp`/`.bin` file is at the *top* of the card and run the SD Card Firmware Update again. |
| The Frame list only shows "No frame" | The `frames` folder isn't at the top of the card, or it's nested twice (`frames/frames/`). |
| A frame doesn't appear | It must be exactly 528×792 and a `.bmp`. |
| Cover theme is slow the first time | It's building a full-size cover image. It's quick afterwards. |
| No **Look Up Word** in the reader | No dictionary is installed. See §8. |
| Won't start after updating | Put `update.bin` at the top of the card, plug in USB, and hold power + the top-left button. |

---

## 10. Known limits

- Tested on the Xteink X3 only.
- Frames show on Home only, in portrait.
- The Cover theme is for button devices (not touch), and the first load per book takes a few seconds.
- On Cover, text at the very bottom of a cover can peek out between the icon cards and the button hints.

---

## 11. Credits and licence

CrossInkPlus is **MIT-licensed**, like the projects it's built on. Thank you to the **CrossPoint Reader** team and to **uxjulia (CrossInk)**, whose work this stands on. Parts of CrossInkPlus were written with the help of an AI coding assistant (Claude Code) and tested by hand on a real X3.
