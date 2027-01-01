<p align="center"><img src="share/icons/reprise_readme_banner.png" alt="Reprise" width="760"></p>

**From scan to score.** Open a PDF or image of sheet music, recognize it (OMR), correct it, and export.

[![License: GPL v3](https://img.shields.io/badge/License-GPL%20v3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0.en.html)

Reprise is a focused music-scanning and correction tool built on
[MuseScore Studio](https://github.com/musescore/MuseScore). It takes a scanned PDF
or image of sheet music, runs optical music recognition (OMR) with
[Audiveris](https://github.com/Amadeus-/audiveris), and gives you a streamlined
workflow to correct the result and export clean **MusicXML** — or hand the score
onward to MuseScore to finish.

> **Pre-release (0.38.0) — work in progress.** Reprise is early software under
> active development. Expect rough edges and changing behavior.

See [`CHANGELOG.md`](CHANGELOG.md) for the version history.

## Relationship to MuseScore

Reprise is a **fork of MuseScore Studio** and is built directly on MuseScore's
notation, engraving, and playback engine — the editing you do in Reprise is
MuseScore-native. All of MuseScore's copyright notices, author credits, and
license terms are preserved in this repository (see
[`LICENSE.txt`](LICENSE.txt) and the per-file source headers). Nothing in
MuseScore's attribution has been removed.

- Upstream project: https://github.com/musescore/MuseScore

Reprise is an **independent fork** and is **not affiliated with, sponsored by, or
endorsed by** MuseScore or Muse Group. *"MuseScore"* is a trademark of its
respective owners; Reprise uses the name only to describe its origin and
compatibility.

## Features

**Working now**
- **Import a PDF or image** — *File ▸ Import Scan* (or the **New** tile) runs Audiveris
  OMR on a PDF or a scan image (PNG/JPG/JPEG/TIFF/BMP/GIF) and opens the recognized score.
  Pick a page range (`all`, `1-5`, `1,3,8`) and a **Recognition quality** — *Faster /
  Standard / Best*. Reprise reads the PDF's own resolution and pre-selects the matching
  quality for you, and **tells you why**: *"Matched to your scan (~N dpi)"* when it detected a
  real scan resolution, or *"Default"* with a *"couldn't detect this PDF's scan resolution"* note
  for a born-digital or unreadable PDF (which pre-selects **Standard / 300 dpi**). Each recognized
  score is **re-engraved with MuseScore's own layout** —
  the scanner's baked-in page geometry is stripped so measures are evenly spaced (not
  stretched to mirror the paper), the title block is clean and un-duplicated, and **lyrics and text use
  MuseScore's default font (Edwin)** at the style's own sizes rather than the scanner's, so the whole score reads
  consistently. Recognized **tempo words** (*Moderato*, *Allegro*, *Tempo Primo*, …) import as proper **tempo marks**
  (bold, system-anchored) even when the scanner attached them to an inner staff, and common credits/subtitles too.
  **Scanned dynamics** (*mf*, *pp*, *sfz*, …) that the scanner mistook for lyrics import as proper **dynamics** on the staff.
- **Unreadable pages don't sink the whole import** — if some pages of a multi-page scan can't be recognized
  (a cover page with no music, or a page whose resolution is too low), Reprise imports the rest of your music and
  lists exactly which pages were skipped and why, in a banner on the **Confirm the basics** dialog (below).
- **Confirm the basics after import** — once a scan finishes, Reprise opens a short **Confirm the basics** dialog so
  you can check or correct what the scanner detected before you start proofing: **Title** and **Composer**, the initial
  **time signature**, the **key signature** (a sharps/flats slider), the **initial tempo** (a tempo word plus a
  note-value + BPM metronome), a **pickup** toggle, and — on its Uncommon/Rare tabs — Subtitle, Arranger, Lyricist,
  Translator and Copyright. **Save and Continue** writes just the fields you changed to the score in a single undo step
  (a changed time signature re-bars the opening; the tempo's metronome drives playback) and remembers what you
  confirmed inside the project; a blank field stays blank. It replaces the old import-finished notice. You can re-open this
  dialog any time while a scan is open — from the **Edit import details** button in the bottom status bar, or **Tools ▸ Edit import details**.
- **Tilted scans are straightened automatically** — Reprise measures each page's rotation and straightens a skewed
  page before recognition, which sharply improves results on crooked scans; already-straight pages are left
  untouched. Your original scan is preserved alongside the straightened one inside your Reprise project (`.repr`),
  and the detected per-page rotation angle is recorded with it.
- **Text & lyric recognition** — titles, lyrics, and tempo markings are read automatically
  during import. The **Tesseract OCR engine is bundled inside Audiveris** — not a separate
  program — and Reprise ships the training data it needs and points it there for you, so
  recognition works out of the box with no extra setup.
- **Recognition options** — an **Options** panel on the Import Scan dialog lets you tune the
  recognition per import: toggle text/lyric OCR on or off, pick the OCR **language**, and opt in
  to **chord-symbol** detection or **lyrics-above-the-staff** scores. Sensible defaults mean you
  can ignore it entirely and still get the full text and lyric recognition.
- **Live recognition progress** — a movable progress window shows each page as Audiveris
  works, with a recognition log and a cancel option, and you can keep using the rest of
  the app while recognition runs.
- **Streamlined, correction-focused UI** — the interface is pared down around
  scanning and correcting: a **Scans** home, a dedicated **Edit** workspace, and
  menus trimmed to what the workflow needs.
- **Manage your recent scans** — the Scans home lists your recent imports labeled with their title, composer, and
  the pages you scanned; clear the whole list or remove individual entries (your files are never deleted —
  only the shortcuts to them are forgotten).
- **See the original alongside your score** — after importing, the original scanned page
  appears in a band above the editable score and smoothly follows along as you move through
  it, highlighting the measure you are on. A floating **detail view** panel shows a magnified
  close-up of the exact note you're on, so you can check each recognized note against the
  original at a readable size. You can zoom either panel in or out with the mouse wheel. Your work saves as a **Reprise project (`.repr`)** that reopens
  with the original scan and this whole proofing view intact.
- **Spot timing problems at a glance** — when the recognized rhythm doesn't add up — a measure that's the wrong
  length for its time signature (a common recognition mis-read), a voice too long for its bar, or an incomplete /
  corrupted measure — a **Timing problems** list appears in the detail-view panel, labelling each problem measure in
  plain language ("Too many beats" / "Too few beats", with the exact counts on hover); click a row to jump to and
  select that measure, which is outlined in red in the editor. Each problem is a collapsible record with one-click **Fix** (extend a short measure to its time signature) and **Ignore** actions, and your collapse/ignore choices are saved with the project. On a clean score the list simply doesn't appear. Because scanned music routinely has irregular measures, Reprise no longer interrupts a scan
  import or project reopen with a generic "this score is corrupted" dialog — those issues show up here instead.
- **Easy setup** — Preferences auto-detects your Audiveris install on first run, with
  manual override. There is no separate Tesseract to install or configure — its OCR engine
  ships **inside Audiveris**.
- **Manage recognition languages** — a **Text recognition** section in Preferences lets you set
  the default OCR language and add, update, or remove language packs. Reprise ships and manages the
  Tesseract training data itself (the OCR engine is bundled inside Audiveris); English works
  offline out of the box, and extra languages download on demand when you ask for them.
- **Fully offline** — no account, sign-in, or network connection required; the
  online/cloud module is compiled out entirely, and every save goes straight to a
  local file (no cloud/computer save-location chooser).
- **Recognized instruments are kept** — the instruments Audiveris identifies during recognition, and their
  transposition, are preserved rather than forced to piano, and you can reassign any part in the **Layout** panel.
- **Built on MuseScore's editor** — full score editing, **MusicXML / MIDI import and
  export**, and **playback**.
- **Report a bug or send feedback** — **Help ▸ Report a bug** and **Help ▸ Send feedback** open a short
  form that sends your report straight to the Reprise tracker. Add a subject and description; a bug report also
  takes a severity, steps to reproduce, and automatically attaches your most recent log, and you can attach a few
  screenshots or a PDF. Reprise fills in your app version, operating system, and the screen you were on for you —
  it never attaches your score or scan. If you're offline when you send, your report is saved and sent
  automatically the next time you're back online.

**Planned**
- Registering the `.repr` file type with Windows at install time — double-click a `.repr`
  to open it in Reprise, with its own icon in Explorer.
- A correction-focused keypad for fast fixes, and richer navigation of flagged measures.
- Richer import/OMR options.

## Known limitations

- **Multi-measure rests show the wrong count.** On scanned parts, the recognition reads the multi-measure-rest
  symbol but not the number printed above it, so each one collapses to a single bar — which makes the total bar
  count (and every bar number after it) shift, so an imported part may not line up with a conductor score or
  rehearsal numbers. This is a limitation of the recognition engine (Audiveris); a fix is already in its
  development branch and will be picked up in a future Reprise update.
- **The time signature may not be recognized on dense or multi-staff scores.** On complex layouts — an organ score
  with several staves per system is a known case — the recognition engine (Audiveris) can fail to read the printed
  time signature, and the score then falls back to a default meter. When that happens, many measures can be flagged
  in the **Timing problems** panel even though the music itself is fine; setting the correct time signature in the
  score resolves both the meter and those flags. This is a limitation of the recognition engine.
- **Password-protected (encrypted) PDFs can't be imported yet.** If a PDF needs a password to open, Reprise
  detects this up front and declines it with a clear message, rather than failing partway through recognition. To
  import such a score, remove the protection first — open the PDF in a viewer and re-save it, or print it to a new
  PDF without a password — then import that unprotected copy. (Unlocking a protected PDF from within Reprise is
  planned for a future update.)

## License

Reprise is licensed under **GPL-3.0-only** — the same license as MuseScore Studio.
See [`LICENSE.txt`](LICENSE.txt). MuseScore's original license and attribution are
retained in full.

## Requirements

- **[Audiveris](https://github.com/Amadeus-/audiveris)** —
  performs the PDF optical music recognition. Reprise auto-detects it at its
  default install location.
- **Tesseract OCR** — **bundled inside Audiveris**, *not* a separate install. The OCR
  engine ships as part of Audiveris, and Reprise provides the training data it needs, so
  text and lyric recognition works out of the box.

## Audiveris engine (our fork)

Reprise's optical music recognition runs on **our fork of [Audiveris](https://github.com/Amadeus-/audiveris)**. Audiveris is licensed
**AGPL-3.0**, and that fork is the complete **corresponding source** for the Audiveris engine
Reprise uses. Our fork carries engine improvements not yet in upstream Audiveris (neither its
release nor its development branch). This is a **living list**, extended as we add fork patches:

- **Image-bounds crash guard** — clamps `AreaUtil.verticalCore` pixel reads to the image
  bounds, preventing an out-of-bounds crash in staff-grid detection on certain scans.
- **Cleaner credit/title import** — omits absolutely-positioned `<credit>` elements (page
  footers, duplicate titles) from the MusicXML export, so they stop piling into the imported
  title frame.
- **Organ grand-staff braces** — adds a `bracedToConnectedPartBelow` recognition switch so a
  detected manual brace is honored even when it is bar-connected to the staff below, fusing
  organ manuals into a single grand staff instead of splitting them.
- **Octave (8va/8vb) lines** — reads the full dashed extent of an octave-shift line so it imports as a
  complete start-and-stop spanner instead of an orphan start that MuseScore silently drops, and attaches
  it to the correct staff of a grand staff.
- **Footer text** — recognizes bottom-of-page footer lines (licenses, attributions, engraving notes) that
  were previously read as scattered lyrics, and emits them as explicitly-typed footer credits. Reprise
  places each one in the score's footer frame, preserving its alignment from where the line sits on the
  page: alignment is read edge-first — a line flush to the left margin renders left (even when its wide
  text happens to straddle the page center), a line right-flush renders right, and only a line indented
  from both margins and sitting roughly page-centered renders centered. The title, composer, and lyricist
  are left undisturbed.

## Building & running

> **Status: WIP / TBD.** Full, platform-general build instructions are still being
> written. Reprise uses the standard MuseScore build system (Qt 6, a C++ toolchain,
> and the `muse` + `muse_deps` git submodules).

The repository includes fork-local Windows helper scripts for a one-click flow:

- `+Build (release)+.bat` — configure and build
- `+Deploy (standalone)+.bat` — make the built executable double-clickable
- `+Run (dev)+.bat` — launch the development build
- `+Update (from upstream)+.bat` — sync from upstream MuseScore

For the underlying build system and dependencies, see MuseScore's
[developer setup guide](https://github.com/musescore/MuseScore/wiki/Set-up-developer-environment).

## Credits

- **[MuseScore Studio](https://github.com/musescore/MuseScore)** — the notation,
  engraving, and playback engine Reprise is built on.
- **[Audiveris](https://github.com/Amadeus-/audiveris)** — optical music
  recognition.
- **[Tesseract](https://github.com/tesseract-ocr/tesseract)** — OCR for text and
  lyrics (bundled within Audiveris).

---

*Reprise is built on MuseScore Studio (GPLv3). "MuseScore" © its authors — see
[`LICENSE.txt`](LICENSE.txt).*
