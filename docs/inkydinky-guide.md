# InkyDinky guide

**InkyDinky** is free, open-source firmware for the **Xteink X3** e-reader. It is built on **CrossInk**, which is built on **CrossPoint Reader**, and adds a calmer, more personal Home screen, decorative frames, a place for everything you keep while reading, and a few clever ways to rediscover your own books.

> **Made for and tested on the Xteink X3.** The code also builds for other CrossInk readers, but those are untested.
> **Unofficial:** you use it at your own risk. Everything here can be undone, as long as you keep your `update.bin`.

---

## 1. What you get

| | What it does |
|---|---|
| **Rehab theme** | A Home screen laid out like a phone, over your book's faded cover: an analog clock and a reading widget, a grid of app icons with labels, and the four buttons in a dock. |
| **Frames** | Decorative borders around Home on every theme, in black and white or four shades of grey. Every theme fits itself inside the frame. 20 frames included. |
| **Live theme picker** | Home itself becomes the preview: flick through themes and frames with your own book on screen. |
| **Rehab sleep screen** | A lock-screen page (faded cover, title, reading widgets) as your sleep screen, inside your frame. |
| **My Board** | Everything you keep while reading in one place: day streak, saved passages, your word list, every word you have looked up, bookmarks and clippings. |
| **Shorts** | A short passage from a random book in your library. Save the ones you like; jump straight into the book at that passage without losing your place. |
| **My Words** | Save words from the dictionary with the book and date; review and look them up again. |
| **Free books, built in** | The OPDS browser comes with Project Gutenberg (English and Italian), Unglue.it and the Internet Archive, ready to browse and download from. |
| **Tidy library** | Books sent from your phone are filed into `/Books/<Author>/` automatically, and a one-time **Sort My Books** tidies an existing card. |
| **Faster library** | Jump to a letter, author, series or genre; mark favourites. |
| **Safer hotspot** | The X3's own Wi-Fi hotspot has a password, shown on screen and in the QR code. |

Everything CrossInk and CrossPoint already do is still there: EPUB, TXT and XTC books, dictionaries, bookmarks and clippings, reading stats, KOReader sync, Calibre, plugins, Wi-Fi transfers and more.

---

## 2. Install

You need an X3 that already runs **CrossPoint or CrossInk**. If it still runs the stock Xteink firmware, install CrossPoint first with its official guide at crosspointreader.com.

1. **Back up the SD card**: copy everything on it into a folder on your computer.
2. **Copy the firmware** (`inkydinky-x3.bin`) to the top level of the card, not inside a folder. **Leave `update.bin` where it is**: it is your way back.
3. **Copy the `frames` folder** from the download to the top level of the card (optional, but you will want it).
4. Put the card in the X3 and **plug it into USB power**, so the battery cannot run out mid-update.
5. On the X3 open **Settings → System → SD Card Firmware Update**, pick the InkyDinky file and confirm. Leave it alone until it restarts (a minute or two).
6. The boot screen now says **InkyDinky**. You are done.

No computer to hand? Open **File Transfer** on the X3, scan its QR code with your phone, and upload the `.bin` and the frames from the phone's browser.

### Going back
Put your original `update.bin` at the top of the card, plug in USB, and run **Settings → System → SD Card Firmware Update** with it, or hold **power + the top-left button** to reinstall from `update.bin`. Your books and settings stay on the card.

---

## 3. First five minutes

1. **Pick a look:** Home → **Theme**. Left and Right show each theme with your own book; **Select** moves on to frames; **Select** again (Done) keeps both. **Back** steps back or cancels.
2. **Try Rehab** with a frame: the phone-style home screen InkyDinky was designed around.
3. **Make page turns faster:** Settings → Reader → Font Options → **Text Anti-Aliasing: Off**. Each page then needs one screen refresh instead of two. Text edges are a little less smooth; turn it back on if you prefer the look.
4. **Get a free book:** Home → **OPDS Browser** → Project Gutenberg.
5. **Open Shorts** from Home and press **Select** a few times.

---

## 4. Home and themes

**Buttons on Home are the same on every theme:**

| Button | Does |
|---|---|
| **Back** | Read the book on screen |
| **Select** | Open the highlighted item (on Minimal and Dashboard: the menu) |
| **Left / Right** | Move (on Minimal and Dashboard: change book) |
| **Hold Select** | Next theme |
| **Hold Back** | Library |

| Theme | Look |
|---|---|
| **Rehab** | A phone-style home screen over your book's faded cover: date and battery on top, an analog clock widget and a reading widget, every menu item as an app icon with its name (two rows; dots when there is a second page), and the four buttons in a dock at the bottom. Left/Right move, Select opens, Back reads. |
| Lyra Carousel | Up to five books facing forward, the side ones smaller and tucked behind, a halo round the book you are reading, and an icon bar |
| Dashboard | Cover plus reading stats |
| Minimal | One big cover |

Menus on Dashboard and Minimal fit every item inside your frame; if a menu still needs a second page, a scroll bar shows on its right.

### Rehab
Home looks like a phone's home screen, over the faded cover of the book you are reading. The **date** is top left and the **battery** top right. Two widgets sit side by side: an **analog clock** and a **reading widget** with your book, how far you are, time left and your day streak. Below them every menu item is an app icon with its name: Library, Files, Faves, Plugins, Stats, My Board, Shorts, Transfer, Theme and Settings. That is two rows of five, or four across inside thick frames so the names always fit; dots show when there is a second page. The four buttons sit in a **dock** at the bottom.

**Left/Right** move through the icons, **Select** opens, **Back** reads, **hold Back** opens the Library. If the clock has never been set (or lost power), the clock widget says **Join Wi-Fi to set the time** instead of showing a wrong time; joining Wi-Fi (File Transfer) sets it.

---

## 5. Frames

A frame is a decorative border drawn around Home, on any theme. Each theme measures the frame and lays itself out inside the clear space, so thin and thick frames both work.

1. Put frames in a folder called **`frames`** at the top of the SD card.
2. Home → **Theme** → choose a theme → **Select** → pick a frame (or *No frame*) → **Done**.

A number at the start of the name sets the order and is hidden: `03 Pearls.bmp` shows as **Pearls**.

**Included:** six black-and-white originals (**Braid, Loops, Pearls, Greek Key, Lotus, Florets**), six engraved black-and-white scenes (**Lighthouse, Ex Libris, Night Library, Botanical, Art Nouveau, Celestial**) and eight four-tone winter frames (**Holly Garland, Snowy Pines, Fair Isle, Christmas Eve, Slim Holly, Slim Pines, Nordic Band, Mini Garland**).

Four-tone frames appear in black and white first and gain their greys a moment later, once you stop pressing buttons.

### Make your own
- **Size:** 528 × 792 pixels, portrait (the X3 screen).
- **Format:** BMP, either 1-bit black and white or 2-bit (four greys). **White is see-through.**
- Keep at least 30 pixels clear at the edges; thicker artwork is measured automatically.
- Tip for AI image tools: ask for "pure black line art on a white background, no shading", then resize to 528 × 792 and save as a 1-bit BMP.

---

## 6. Sleep screen

Settings → Display → Sleep Screen → **Wallpaper: Rehab** shows a lock-screen page (cover, title, widgets) inside your frame while the X3 sleeps, without the time, since the screen does not update while asleep.

---

## 7. My Board

Home → **My Board** gathers everything you keep while reading.

At the top: your **day streak**, how many **words** you have saved and how many **passages**. Underneath:

| Row | What is there |
|---|---|
| **Passages** | Passages saved from Shorts, newest first. **Select** reads one; inside it, **Select** jumps into the book at that passage, **Left** deletes it, **Right** shows the next. |
| **My Words** | Your saved word list, across all books (see §9). |
| **Lookup History** | Every word you have looked up in the dictionary, in any book, with the book and the date. **Select** looks it up again. |
| **Bookmarks & Clippings** | Bookmarks and clippings from every book. |

Everything is stored as plain text on the card (`/.crosspoint/saved_passages.txt`, `my_words.txt`, `lookups.txt`), so you can open it on a computer.

---

## 8. Shorts

Home → **Shorts** shows a short passage from a random EPUB in your library, with the title and author. It is a way to rediscover books you own.

| Button | Does |
|---|---|
| **Select** (or Down) | Another passage |
| **Left — Save** | Keep it on My Board (the hint changes to *Saved*) |
| **Right — Jump to** | Open the book at that passage |
| **Back** | Home |

**Jump to is a visit.** The book opens on the passage's page; press **Back** and you return to *your own* page in that book. Your saved place never moves, even if you read on from the passage. (A book you have never opened simply starts at the passage.)

The first passage from a book you have never opened takes a few seconds while the X3 prepares it.

---

## 9. Dictionary and My Words

The reader supports **StarDict** dictionaries (`.dict` or `.dict.dz`, `.idx`, `.ifo`).

1. Make a folder **`dictionaries`** at the top of the card.
2. Put each dictionary's own folder inside it, for example `dictionaries/WordNet/wordnet.dict`, `wordnet.idx`, `wordnet.ifo`.
3. While reading, open the reader menu → **Look Up Word** and pick a word.

On a definition, press **Right (+ Words)** to save the word with the book and date; the hint changes to *Saved*. Review your words in **My Board → My Words** or from the reader menu. Every lookup also appears in **My Board → Lookup History**.

WordNet (Princeton) is a good free English dictionary. The first lookup can be slow while the reader prepares it.

---

## 10. Free books (OPDS)

Home → **OPDS Browser** lists free catalogs, ready to use:

- **Project Gutenberg**: over 70,000 public-domain books.
- **Project Gutenberg (Italiano)**: Gutenberg's Italian books.
- **Unglue.it**: books under open licences.
- **Internet Archive**: a huge library of free texts.

Browse, pick a book, and it downloads straight to the card. Add your own catalogs (Calibre, a home server) under Settings → System → **OPDS Servers**; remove any you do not want and they stay removed.

---

## 11. Getting books on and keeping them tidy

1. Home → **File Transfer** → join your Wi-Fi, or create the X3's own hotspot.
2. Scan the QR code with your phone and upload books from its browser.
3. EPUBs are filed into **`/Books/Author Name/`** automatically, reusing an author folder whatever spelling the book uses. Sending a book that is already there does not make a second copy, and translators or editors are not mistaken for authors. The X3 then offers to open the new book.

Turn filing off under Settings → System → Files & Cache → **Sort Uploads by Author**. To tidy a card you already have, run **Sort My Books** in the same place; **back up the card first**. Books in `/Read` are left alone, and progress, bookmarks and favourites follow every book.

The X3's hotspot has a **WPA2 password**, shown on screen and in the QR code, so only people you share it with can reach your card.

---

## 12. Library and favourites

- In **Library**, **hold Left or Right** to jump to the previous or next letter, author initial, series or genre.
- **Menu → Jump to** → pick a letter, then an author, series or genre from a list with book counts. Books with several authors appear under each of them.
- **Hold Select** on a book (Library or Browse Files) → **About this book** shows the book's description (its blurb), series, language and how far you have read. It is also in the reader menu under **More**. Up/Down page through a long description.
- **Hold Select** on a book (Library or Browse Files) → **Add to Favourites**. Open **Favourites** from Home, or sort Library by Favourites.

---

## 13. Fonts

**Bitter** is built in and is the default reading font. Add more fonts on the SD card:

- **On the X3:** Settings → Reader → Font Options → **Download Fonts** (over Wi-Fi). 24 families, including Lexend Deca, Literata, Lora, Merriweather, Atkinson Hyperlegible and OpenDyslexic.
- **From your phone:** File Transfer → **Fonts** tab → upload `.cpfont` files.
- **Your own fonts:** convert them with CrossPoint's Font Builder (crosspointreader.com/fonts), then copy them into `/fonts/<Family name>/`.

The X3 uses `.cpfont` files (one file per size), not `.ttf` or `.otf`.

---

## 14. Speed tips

| Want | Do |
|---|---|
| **Faster page turns** | Settings → Reader → Font Options → **Text Anti-Aliasing: Off** (one screen refresh per page instead of two) |
| Fewer black flashes | Settings → Display → **Refresh Frequency** → a higher number (a little more ghosting) |
| Snappier everything | Leave **Plugins** off (Settings → System → Plugins) unless you use one |
| Quicker image-heavy books | Settings → Reader → **Images → Placeholder** |

The first page of each chapter is slower the first time you open it, while the X3 lays the chapter out; it is saved after that.

---

## 15. Troubleshooting

| Problem | Try this |
|---|---|
| Boot screen does not say InkyDinky | The update did not run. Put the `.bin` at the *top* of the card and run SD Card Firmware Update again. |
| Frame list only shows *No frame* | The `frames` folder is not at the top of the card, or it is nested twice (`frames/frames/`). |
| A frame does not appear | It must be exactly 528 × 792 and a `.bmp`. |
| No **Look Up Word** in the reader | No dictionary installed (§9). |
| Shorts says there are no passages | Add some EPUB books; Shorts uses EPUBs only. |
| Page turns feel slow | See §14. |
| Will not start after updating | Put `update.bin` at the top of the card, plug in USB, hold power + the top-left button. |

---

## 16. Credits and licence

InkyDinky is **MIT-licensed**, like the projects it is built on. Huge thanks to the **CrossPoint Reader** team and to **uxjulia (CrossInk)**: InkyDinky stands entirely on their work. Parts of InkyDinky were written with the help of an AI coding assistant (Claude Code) and tested by hand on a real X3.
