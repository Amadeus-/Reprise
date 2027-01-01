# Changelog

All notable changes to Reprise are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and Reprise aims to follow [Semantic Versioning](https://semver.org/). Everything
below `1.0.0` is pre-release.

## [Unreleased]

## [0.38.0] — 2027-01-01

### Added
- **Footer text on a scanned page is now recognized and placed in the score's footer, instead of being lost or scattered into the lyrics.** License lines, attributions and engraving notes printed along the bottom of the first page — the kind of text optical recognition used to mis-read as stray single-staff lyrics — are now captured as footer text and placed in the score's footer frame (just above the page's copyright line), with their left / center / right alignment carried over from the scan. The title, subtitle, composer and lyricist frame is still built exactly as before, so adding a footer never wipes or suppresses the title block. (Footer recognition itself happens in the Audiveris engine fork; this release adds the Reprise side that routes the footer into MuseScore's native footer frame.)

### Internal
- The scan pre-processor now carves an explicit footer credit out of its title/metadata rebuild so a footer-only scan can never trigger the rebuild that would otherwise drop the title, composer and lyricist (the 2027-01-01 metadata-wipe case), and preserves the footer credit's position so its alignment survives to import.
- The MusicXML importer gate that builds the default title frame now keys off "no non-footer credits" rather than "no credits at all", and the header/footer split routes an explicit footer credit into the footer frame deterministically by its credit type rather than by guessing from its vertical position. Tracked as a new §8 divergence in the shared upstream import code, to be re-checked on each upstream sync.
- New developer/test read-only automation tool `score.get-frame-texts` exposes the title/footer frame texts, their styles and alignment over the test-only MCP surface, so the footer import can be driven and verified headlessly. Absent from normal release builds.

## [0.37.0] — 2026-12-31

### Added
- **The proofing band now reveals the bottom of the scanned page when you hover near the bottom of the score, mirroring the top-edge behavior.** Just as hovering the title area above the first system slides the original-scan band up to show the page's top, hovering in the empty margin below the last system now slides the band down to show the page's bottom margin/footer of the final page. The band header reads "Page N · footer" while you are there. It only triggers in that below-the-last-system region of the page — hovering over empty canvas beyond the page does nothing — and is a no-op on a short page that has no footer margin below its last system.
- **The "Edit Import Details" button is now available throughout an import, not only after it has been saved.** Since imports open as an unsaved working document, the status-bar **Edit Import Details** button (and the matching Tools-menu action) used to stay hidden until the import was saved to a `.repr` — so it was unavailable during a normal import, especially after cancelling the save-collision prompt. It now appears for any open imported scan, saved or not, and disappears only on a plain score or when nothing is open.

## [0.36.0] — 2026-12-31

### Added
- **The Scans list can now be sorted by clicking its column headers.** Click **Name**, **Modified**, or **Size** at the top of the Scans list to sort by that column; click the same header again to flip between ascending and descending. The active column shows a small up/down arrow so you can see how the list is ordered. Name sorts alphabetically (ignoring case), Modified sorts by the file's real modification time, and Size sorts by the true file size — not by the shortened "2 days ago" / "1.2 MB" text, so the order is always correct.

### Changed
- **The Scans list now shows your most-recently-modified scan at the top by default, instead of the most-recently-opened.** Opening a scan without changing it no longer bumps it to the top of the list; the default order is now Modified (newest first). The grid view follows the same default order, with the **New Scan** card kept at the top. You can still re-sort by any column at any time.
- **Removed the duplicate "New Scan" button at the bottom of the Scans page, reclaiming vertical space.** The blue **New Scan** button in the bottom-right corner is gone; the **+ New Scan** entry pinned at the top of the list does the same thing, and dropping the bottom bar lets the Scans list show roughly one more row at a glance.
- **Clearer wording for the re-import name-collision prompt.** When a scan import's save would land on a name your scores folder already holds, the prompt now presents the three choices as a tidy bulleted list — **Cancel** (open the import without saving it so you can save it under a different name), **Replace** the existing import with the new version, or **Save** this import **as new copy** — with the key action words emphasized. Behavior is unchanged; only the message text and layout changed.

### Internal
- Annotated the Home Scans page view-type default (List) in `projectconfiguration.cpp` as a tracked §8 divergence from upstream (which defaults to Grid), to be re-checked on each upstream sync.

## [0.35.2] — 2026-12-31

### Changed
- **The re-import name-collision prompt has clearer wording, with the key action words emphasized.** When a scan import's save would land on a name your Scores folder already holds, the prompt now reads "Your Scores folder already has a saved Reprise file for this scan." and asks whether you want to **save** it as a **new, separate copy**, **replace** the existing import, or **cancel** (keep the import open unsaved so you can save it under a different name) — with each of those action words shown in bold to match the buttons. Behavior is unchanged; only the message text changed.
- The reusable branded confirmation dialog now renders its message as rich text, so any confirmation can emphasize words in bold (and break lines) in its message — a generic improvement that benefits all future confirm dialogs.

## [0.35.1] — 2026-12-30

### Changed
- **Importing a scan no longer immediately saves a file — your first save happens when you click "Save and Continue."** Previously, finishing a scan import wrote a `.repr` file into your Scores folder straight away, before you had confirmed anything. Now the import opens as an ordinary unsaved working document: nothing is written to disk until you click **Save and Continue** on the "Confirm the basics" dialog, at which point Reprise saves it silently to your Scores folder, named after the scanned file. Everything the import captured — the original scan, the recognition settings, and the details you confirm — is still bundled into that first save. Until you save, the document reads as unsaved, so pressing Save (or closing) prompts you for a location, as with any new score.
- **Re-importing a scan whose name is already taken now asks what you want to do.** When that first "Save and Continue" save would land on a name your Scores folder already contains, Reprise shows a prompt with three choices: **Save as new copy** (the highlighted, safe default — writes a numbered copy `name (2).repr`, `name (3).repr`, … so your earlier result is untouched), **Replace** (overwrite the existing score in place — a deliberate, non-default choice), or **Cancel** (save nothing for now and keep the import open as an unsaved document, so you can Save or Save As wherever you like). A first import, or any import whose name is still free, saves silently with no prompt as before.
- The name-collision prompt is a new **reusable branded confirmation dialog** — a generic Reprise-styled Yes/No/choice window (navy header with the Reprise mark, cream card, a drop shadow and hairline edge, with accented, destructive and plain buttons) that any future confirmation can reuse by just supplying a title, a message and a set of buttons. The re-import collision prompt is its first use.
- The `--test` automation mode now redirects the silent import save to a throwaway temp sandbox (instead of skipping it), so the whole save-and-collision flow — including the new branded prompt — runs and is testable headlessly without ever touching your real Scores folder. Two developer/test automation tools (`reprise.confirm-dialog-get-state` and `reprise.confirm-dialog-invoke`) read the branded dialog and choose a button; they are part of the developer/test surface only and are absent from normal release builds.

## [0.34.2] — 2026-12-29

### Fixed
- **New builds now open maximized, like the previous build left them, instead of opening smaller each time.** The main window's maximized state was being misread on restore, so a freshly built Reprise opened windowed and a little smaller every time. It now re-maximizes on first launch when the last session was maximized (and still opens maximized on a brand-new profile), while a window you deliberately left at a chosen size and position is preserved.
- **Running the built-in `--test` capture mode no longer shrinks your real window.** The headless `--test`/automation mode parks the window off-screen and un-maximizes it; a graceful shutdown of such a session used to save that shrunken, off-screen geometry into your shared workspace, which is what made each new build open smaller. A `--test` session now restores your real saved window geometry on exit, so it leaves your persisted window size and position untouched.

### Changed
- **The Correction keypad's Insert mode is now a unified "pen."** In **Insert** mode the duration, rest and dot buttons no longer act on the selection one at a time — they *arm* a pen, and the armed modifiers light up together (click a duration, then click rest, and both stay lit). The armed pen shows live as MuseScore's note ghost tracking the mouse — a pitched note, a rest, or a dotted value — and a click on the staff drops exactly that at the clicked beat and pitch, growing the measure and shifting the following notes (timewise insert) rather than overwriting. Placing a pitched note, a rest, or a dotted note is a single undo step each. **Modify** mode is unchanged: the duration, rest and dot buttons still correct the selected note or rest immediately.
- **Insert mode can now be entered with nothing selected.** Previously the Insert button was greyed out until a note or rest was selected; now you can arm the pen and start placing straight away (MuseScore resolves a starting position on its own). Clearing the selection while placing no longer drops you out of Insert — the pen stays armed. Switching back to Modify, or closing the panel or score, still leaves note input cleanly, so the editor is never left stranded in note-input entry.
- The Modify / Insert switch is now a single joined pill (a segmented control) with the active mode filled, so it reads clearly as one binary choice distinct from the action buttons below it. A hairline separator and a little extra spacing now set it apart from the note-button grid beneath, so it reads as its own either/or control rather than the first button of the pad.
- The `reprise.keypad-state` automation tool now also reports the armed pen (its duration, whether it is a rest, and its dot count) alongside the Modify/Insert mode and live note-input state, and a developer/test placement driver lets an agent exercise the native note-placement path headlessly. These are part of the developer/test automation surface only and are absent from normal release builds.

### Fixed
- **The pen's rest and dot buttons now light in exact step with what will be placed.** In Insert mode the rest button (and the dot and duration buttons) sometimes showed the wrong highlight — lit when the pen was not a rest, or unlit when it was — because the rest highlight was driven by the keypad's own copy of the arm state rather than by MuseScore's live note-input state. The highlight now reads the authoritative note-input state directly, so toggling the rest or dot, re-entering Insert, or toggling rest from MuseScore's own note-input toolbar all keep the keypad buttons correctly lit.

## [0.33.0] — 2026-12-29

### Added
- **A Modify / Insert mode toggle on the Correction keypad.** The keypad now has a two-button mode switch at the top. In **Modify** mode (the default, unchanged) the duration and rest buttons change the selected note or rest. In **Insert** mode the keypad enters MuseScore's timewise insert: a duration button sets the note value to place and you click the staff to drop a pitched note (the measure grows to make room and following notes shift right, rather than overwriting), and the rest button inserts a rest of the chosen duration at the selection, growing the measure to fit. Each insert is a single undo step. Switching back to Modify, clearing the selection, or closing the panel/score always leaves insert mode cleanly, so the editor is never left stranded in note-input entry.

### Changed
- The `reprise.keypad-state` automation tool reports the keypad's current mode (modify/insert), whether note input is active, and the active note-input method, so an agent-tester can confirm the toggle enters and leaves insert mode and never leaks note-input state. It is part of the developer/test automation surface only and is absent from normal release builds.

## [0.32.2] — 2026-12-29

### Fixed
- **A short bar that ends a section — the bar whose length completes that section's own opening pickup, right before a new section restates its time signature — is no longer wrongly flagged as a timing problem.** Scores that are built in sections (for example a verse that ends and an "Alternate Refrain" that restates the time signature) often shorten the last bar of a section so it completes the pickup that opened that section. Reprise used to list that bar as "too few beats." Now, when a short bar ends a section (the next bar re-announces the time signature and the bar carries a section-ending barline or break) and its length exactly completes its section's opening pickup, Reprise recognises it as a deliberate section close and leaves it alone. A bar with too many beats is still flagged, a lone short bar with no following section marker is still flagged, and a short bar that does not complete its own section's opening pickup is still flagged.
- **Clicking Fix or Trim on a Timing problems row no longer yanks the mouse pointer across the screen.** The one-click **Fix** and **Trim to time signature** buttons used to move the OS cursor into the editor onto the bar they changed. They now mark the fixed bar with the same brief blue flash but leave the pointer where it was — a button click no longer steals the cursor. Double-clicking a problem row still moves the pointer onto that bar, as before.
- **The Timing problems list and the proofing view now show the same bar number the editor shows.** When a score opens with a pickup (anacrusis) bar, the navigator and the proofing follow band / magnifier used to count the pickup as measure 1, so every number was one higher than the editor's. They now show the editor's measure number (which does not count the pickup), so the bar number you read while proofing matches the open score. Navigation and fixes still key off the stable internal position, so nothing jumps to the wrong bar.

### Added
- **The `reprise.timing-problems` automation tool now reports, per measure, the editor's displayed number, the end-barline type, and whether the next measure restates the time signature**, so an agent-tester can confirm the displayed number matches the editor and can see the section boundary that drives the new section-final exclusion. The `reprise.proofing-debug-regularize` tool now also reports the before/after pointer position and whether the fixed-bar flash fired, so the no-pointer-warp behaviour can be checked without a screenshot. These are part of the developer/test automation surface only and are absent from normal release builds.

## [0.32.1] — 2026-12-29

### Fixed
- **A measure split across a phrase boundary — a bar that ends early so the next phrase can start with its own pickup — is no longer wrongly flagged as a timing problem.** When a piece breaks a measure in two at a phrase boundary (the first part completes the current bar, the second part is a short pickup into the next phrase), both halves are shorter than the time signature on purpose. Reprise used to list each of them as "too few beats," cluttering the Timing problems list with false alarms. Now, when two neighbouring bars are both short, share the same time signature, and together add up to exactly one full bar, Reprise recognises the pair as a deliberate split and leaves both alone. A genuinely short bar that has no matching neighbour (a real dropped beat) is still flagged, and a bar with too many beats is still flagged — only true completion-and-pickup pairs are excused.

### Added
- **A new read-only automation tool, `reprise.timing-problems`, that reports the per-measure timing status an agent-tester needs.** For each irregular measure it returns the measure number, its actual length and nominal time signature, whether it is flagged as a problem, and — when it is not flagged — the reason it was excused (a leading pickup, a completion-and-pickup pair, or the final bar completing the opening pickup). This lets an automated check confirm both that genuine errors are still caught and that legitimate pickups are correctly excused. The tool is part of the developer/test automation surface only and is absent from normal release builds.

## [0.32.0] — 2026-12-28

### Added
- **A "Remove beats" button on the Correction keypad, and a "Trim to time signature" button on an over-full Timing problems row, for cutting the extra beats out of a measure that has too many.** When a scanned measure ends up with more beats than its time signature allows, you can now shorten it instead of only being able to add beats to a short one. On the keypad, select the beats you want to remove inside a measure and click **Remove beats** — the measure gets shorter and everything after it stays put. The button stays greyed out unless your selection is safely inside a single measure, so it can never delete a whole measure or merge two bars. On a "Too many beats" row in the Timing problems list, a one-click **Trim to time signature** selects exactly the excess beats past the time signature and removes them, bringing the measure back to its nominal length — the counterpart to the **Fix** button that already extends a measure with too few beats. Both actions are a single undo step and never touch the following measures.

## [0.31.2] — 2026-12-28

### Changed
- **The Correction keypad's augmentation-dot button now shows a plain dot instead of a dotted-quarter-note icon.** The button already toggled a single dot on whatever note or rest is selected, of any duration — but its icon was a dotted quarter note, which read as "quarter-only." It now shows a plain augmentation dot (like a dot key on a scanning program's keypad), so it clearly means "add or remove a dot." Its behaviour is unchanged.

## [0.31.1] — 2026-12-28

### Changed
- **The right-hand proofing column is now one panel: a "Full detail view / Correction keypad" toggle on top, with the "Timing problems" list pinned below both.** Previously the Full detail view (magnified scan) and the Correction keypad were two separate tabs, and the Timing problems list lived only inside the Full detail view tab. Now a toggle at the top switches just the upper area between the magnified scan and the keypad, while the Timing problems list stays visible underneath whichever one you pick — so you can read a problem and reach for either the scan or the keypad without losing the list.
- **Clicking a row in the Timing problems list now also switches the top area to the Correction keypad.** Picking a problem measure (which already jumps the view to it) now brings the correction tools up in front of you, ready to fix it.

### Fixed
- **The Correction keypad's augmentation-dot button now makes clear it dots a note of any duration, not just a dotted quarter.** The button already added or removed a single dot on whatever note or rest is selected — a half note became a dotted half, an eighth a dotted eighth, and so on — but its icon (a dotted quarter, the standard dot icon) made it look quarter-only. Its tooltip now spells out that it toggles a single dot on the selection of any duration.

## [0.31.0] — 2026-12-27

### Added
- **A Sibelius-style on-screen correction keypad for fixing a scanned measure against the original.** A new "Correction keypad" panel in the right-hand proofing column (beneath the Full detail view and Timing problems list) gives a clickable pad of note durations (whole through 32nd), augmentation dot, rest, tie, accidentals (flat/natural/sharp, plus double-flat and double-sharp), triplet (with an "Other…" button for any other ratio), and voices 1–4. Select a wrong note or rest in the score — the Timing problems list already jumps you to the bad measure — then click the correct value on the keypad to fix it in place, one undo step per click. The buttons light up to show the selected note's current duration, dot, rest, accidental and voice, and the whole pad is greyed out until a note or rest is selected, so clicking it never switches the score into note-entry mode. The keypad only exposes the same per-note edits you could already make by keyboard — it never auto-fixes or re-bars a measure — so corrections stay faithful to the scan.

## [0.30.2] — 2026-12-27

### Fixed
- **The "group into grand staff" hint and the per-part group checkboxes on the Instrument Names tab are now hidden when fewer than two single-staff parts are available to group.** Previously, a scan with only one single-staff part (for example a keyboard grand staff plus a single pedal line) still showed the "tick two or more single-staff parts" hint and a group checkbox on the lone part, even though there was nothing to group it with. The hint and checkboxes now appear only when at least two single-staff parts can actually be joined.

## [0.30.1] — 2026-12-27

### Added
- **The "Confirm import details" dialog now remembers the long (staff) and short instrument names you set independently, per field, and only re-applies a remembered name to the same instrument.** Renaming a part on the Instrument Names tab remembers its staff name and its short name separately — so setting just the short name on a part whose long name is still a generic default (like "Piano") is now remembered too, instead of being discarded. A remembered name is only ever auto-filled back onto a part that is genuinely the same instrument, so a name you set on one instrument can never carry over onto a different part on a later import.

## [0.29.0] — 2026-12-26

### Added
- **The Instrument Names tab can now group single-staff parts into one braced grand staff, and split a grand-staff part back into separate single-staff parts.** Tick two or more single-staff parts and use "Group into grand staff" to join them under one brace; use a grand-staff part's "Split" button to separate it again. Your notes stay on their own staves — only the part and brace structure changes — and every group or split can be undone any time before you Save. Each row now also shows its clef inline, with a hover tooltip giving the clef(s), first note, pitch range, measures with notes, and detected instrument, to help you tell the staves apart.

## [0.28.0] — 2026-12-26

### Changed
- **Scans of organ and keyboard music whose braces connect down to the staff below now import as a single grand-staff part instead of being split into fragments.** Reprise passes Audiveris a switch that fuses a brace that is both internally connected and connected to the staff below, so an organ's manuals arrive as one braced part rather than several per-system pieces. It only affects such braces, so ordinary scores are unchanged.

## [0.27.0] — 2026-12-26

### Added
- **The import "Confirm import details" dialog's Instrument Names tab can now remove extra parts and shows what each part contains.** Each part lists whether it is "empty" (no notes) or has "notes in N measures" plus its staff count, and carries a Remove control: an empty part drops in one click, while a part with notes asks you to confirm first; a removed part is struck through with an "Undo remove" you can use any time before Save, and the last remaining part can never be removed. When Reprise suspects it read more parts than the original score has (an empty part alongside others), the tab shows a banner pointing you at the Remove controls. Marked parts are deleted when you click Save and Continue.

## [0.26.2] — 2026-12-26

### Fixed
- **Scan import now only remembers an instrument name when the instrument was confidently recognized (and never a bare number or "No. N" label), so an unrecognized scan can't poison the remembered names for future imports.** Previously a single-staff scan whose only label was something like "No. 4" could be recorded against the default Piano template and then auto-filled onto every later import that landed on plain Piano.

## [0.26.1] — 2026-12-25

### Fixed
- **Scan import now recovers gracefully if a temporary intake file is written empty.** A transient disk/temp-folder write failure could leave the file Audiveris reads at 0 bytes, which made recognition finish with no output and no retry; Reprise now detects the empty file, falls back to the original scan, and if nothing usable remains reports a clear "please try importing again" message instead of failing silently.

## [0.26.0] — 2026-12-25

### Added
- **The notation status bar now has an "Export to file or notation software" button.** It sits at the bottom of the window, immediately left of "Edit import details…", and is shown whenever a score is open. Clicking it opens the same File ▸ Export dialog — with its "Export to file" / "Send to notation software" mode selector — giving a persistent, always-visible way to reach Export while editing, now that the left-nav Export entry is unreachable once a score is open.

## [0.25.1] — 2026-12-25

### Fixed
- **Help ▸ About and the feedback report's version stamp now refresh the Audiveris and Tesseract versions when you change the Audiveris path.** Previously they kept showing the previously-detected engine's versions until you restarted Reprise; now the next time About is opened (or a report is sent) they reflect the newly configured install. Recognition itself already used the new path immediately — this was display-only.

## [0.25.0] — 2026-12-24

### Added
- **The File ▸ Export dialog now has a mode selector: "Export to file" (the default) and "Send to notation software".** In **Send to notation software** mode the format options are replaced by four buttons — **Send to Sibelius**, **Send to Finale**, **Send to MuseScore**, and **Send to Dorico** — that hand the current (proofed, in-memory) score straight to an installed desktop notation app as uncompressed MusicXML and then close the dialog. Each button is grayed out unless that app's path is set in **Preferences ▸ Reprise ▸ Notation Software** and still present on disk.

### Changed
- **The Export dialog now opens on uncompressed MusicXML by default** instead of PDF. It still remembers the last format you exported to for the rest of the session.

## [0.24.1] — 2026-12-24

### Fixed
- **File ▸ Save As (and Save a Copy / Save Selection) now work on a project with no unsaved changes.** They were silently doing nothing until you made an edit. Also corrected the MCP save-as / save-at command ids.

## [0.24.0] — 2026-12-24

### Removed
- **The top-level Extensions menu is gone from the menu bar.** The Plugins/Extensions feature is unchanged and remains available from the Home ▸ Plugins tab.
- **File ▸ Save a Copy is gone from the File menu.** Save and Save As are unchanged.

## [0.23.0] — 2026-12-24

### Added
- **Preferences ▸ Reprise has a new "Notation Software" section for Sibelius, Finale, MuseScore, and Dorico.** Each of the four optional apps gets a row with an executable picker and a **Detect** button (on macOS you pick the `.app`). Reprise detects them once, the first time the page opens, and never silently refills a field you clear afterward — **Detect** fills it on demand. Detection returns blank if the app isn't installed and the newest install if several are; MuseScore detection understands versions 3, 4, and 5 and never picks Reprise itself.

### Changed
- **The Audiveris row is now labelled "Audiveris executable"**, and it re-detects when you open the page if the saved path is blank *or no longer points at a working Audiveris* (self-heals).
- **The divider lines between Preferences ▸ Reprise sections now have 35% less padding** above and below.

## [0.22.25] — 2026-12-24

### Fixed
- **Recent-scan cards on the Home page now show the first page of the score for Reprise scans (`.repr`).** Previously every `.repr` card showed the generic placeholder image even though its first-page thumbnail was already saved inside the file. The thumbnail is now read from the embedded score; if a scan has no thumbnail, the placeholder is kept as before. Regular `.mscz` cards are unchanged.

## [0.22.24] — 2026-12-24

### Changed
- **The About dialog (Help ▸ About) is tidier and its attribution is regrouped.** The logo now sits closer to the top edge, and the **Version**, **Build date**, and **Visit Github** lines are spaced more tightly. The **Built on MuseScore Studio** line was removed from the **Components** block, which now lists only **Qt**, **Audiveris**, and **Tesseract**. The bottom attribution is now one three-part block: *Reprise is built on **MuseScore Studio** 5.* (with MuseScore Studio linking to the MuseScore project), then the MuseScore and Reprise copyright lines (*MuseScore is Copyright © 1999-2026 MuseScore Limited and others. Reprise is Copyright © 2026 Andrew McMahan.*), then *Both are published under the **GNU General Public License version 3**.* (linked to the license text). The upstream MuseScore copyright and GPLv3 attribution are preserved.

## [0.22.23] — 2026-12-23

### Changed
- **The Basic Settings tab of the import-confirm dialog is now fully keyboard-navigable.** Pressing **Tab** on the **Basic Settings** tab now walks every control in reading order — Title, Composer, initial time signature, initial key signature, initial tempo word, metronome note value, metronome BPM, the pickup checkbox, and then (only when **First measure is a pickup** is checked) the pickup note-value picker and the "Other…" free-text length — before landing on **Cancel** and **Save and Continue**; **Shift+Tab** reverses. Previously Tab reached only the Title, Composer, tempo-word, and BPM text fields on this tab and skipped the dropdowns, slider, and checkbox. The pickup sub-controls join and leave the Tab chain live as the pickup checkbox is toggled, so Tab never stops on a hidden control. The footer **Cancel** / **Save and Continue** buttons are now Tab-reachable on the **Basic Settings** and **Uncommon Settings** tabs too (previously only on **Instrument Names**), so every tab's Tab chain ends at those buttons. The Instrument Names and Uncommon Settings tabs' existing navigation is unchanged.

## [0.22.22] — 2026-12-23

### Added
- **The Import-Scan options dialog now opens as a branded Reprise card.** When you import a PDF or image scan, the options dialog (file summary, page range, recognition-quality tiers, and the collapsible **Options** panel) now appears as a **frameless floating card** — a drop shadow and a 1px hairline edge under a navy **REPRISE** header with the mark and an **Import Scan** title — matching Reprise's other dialogs (Confirm / Feedback / Progress / Error) instead of a plain operating-system window. Because the card is frameless it has no system title bar, so you can **drag the navy header to move the window**; the header's **×** cancels, exactly like **Cancel** or **Escape**. All of the original options and controls are unchanged — this is purely how the dialog is framed. The dialog body keeps the app theme's colors, so every control stays legible in both the light and dark themes.
- **The previous native options dialog is preserved and instantly restorable.** The original operating-system-framed options dialog is kept intact. A single runtime preference, **`reprise/ui/importPdfOptionsFrameless`** (default **on** = the new card), chooses which one opens. Turning it **off** restores the native dialog on the next launch — no rebuild required.

## [0.22.21] — 2026-12-23

### Changed
- **A feedback report now records the detected OMR engine versions.** When you send a bug report or suggestion (**Help ▸ Report a bug** / **Send feedback**), the submission now carries two extra fields — your detected **Audiveris** version and the bundled **Tesseract** version — read from your actually-installed Audiveris (the same cheap local jar/manifest read the About **Components** block uses, no Audiveris launch). The tracker maps them onto the issue so a report says which engine versions produced the result. When Audiveris isn't installed or can't be found, both are sent empty (recorded as unknown). A report that can't send while you're offline captures these versions at the moment you report, so when the queued report sends later it carries the versions you had then rather than re-reading your install at send time.

## [0.22.20] — 2026-12-23

### Changed
- **Help ▸ About now shows the detected engine versions.** The **Components** block lists the version next to each already-linked engine name — e.g. **Audiveris 5.11.0** and **Tesseract 5.5.2** — read from your actually-installed Audiveris: the Audiveris version comes from the `Implementation-Version` in its `app/audiveris.jar` manifest, and the Tesseract version from the `tesseract-X.Y.Z-…jar` it bundles, both read directly off the detected install without launching Audiveris. When Audiveris isn't installed or can't be found, each line reads "not detected" (and briefly "checking…" while the read runs) instead of a number. The Qt version (shown live) and the "Built on MuseScore Studio 5.0" line are unchanged.

## [0.22.19] — 2026-12-23

### Changed
- **The Reprise language sub-sections are indented under their headings.** On **Edit ▸ Preferences ▸ Reprise ▸ Text recognition**, the content below the **Installed languages** and **Add a language** headings is now **inset to the right** of those heading labels by the standard muse sub-content indent, so each list reads clearly as a child of its heading instead of starting flush with it. Under **Installed languages**, the aligned table (language name · status · **Update** / **Remove**) shifts right as a unit with its columns still aligned across every row; under **Add a language**, the language picker, **Add** button, the status line, and the Tesseract info note shift right to match. The **Installed languages** and **Add a language** heading labels and the **Default language** row stay at the content margin.

## [0.22.18] — 2026-12-23

### Changed
- **The Reprise preferences page now matches muse's native pages more closely.** On **Edit ▸ Preferences ▸ Reprise**: the three top-level sections (**Recognition**, **Text recognition**, **Imported scores**) are now divided by full-width **section separator lines**, the same idiom muse uses on its Canvas and General pages. Inside **Text recognition**, the divider under **Default language** is now a distinct within-section **sub-divider** — shorter (half width, left-aligned) and lighter — so it no longer reads as a full section break between it and the **Installed languages** management below. All of the value **dropdowns** (**Scan resolution**, **Default language**, **Lyrics font**, **Lyrics font size**, and the **Add a language** picker) are now **slimmed to match the slim in-page buttons**, so controls on the page share a consistent height. The gap **after each section heading** before its first control is **tightened** for a denser, more balanced page.

## [0.22.17] — 2026-12-23

### Changed
- **The Reprise text-recognition language area is tidier.** On **Edit ▸ Preferences ▸ Reprise ▸ Text recognition**: the transient status line (e.g. "French is ready.", "Russian removed.") now **auto-dismisses after about four seconds** instead of lingering — a new message restarts the timer so each one gets its full window. The **Installed languages** list is now an **aligned table**: with many languages installed, the language name, "Installed"/"Installed (default)" status, and the **Update**/**Remove** buttons line up in columns across every row (each column sized to its widest cell) instead of each row sizing to its own content and going ragged; the English default row has no **Remove** button and its cell is simply left empty without breaking the alignment. All of the **in-page Reprise preferences buttons** are now **slimmer and consistent** (tighter height and horizontal padding) for a denser page — the **Add**/**Update**/**Remove** language buttons, the **Detect** button, and the **Clear remembered instrument names** button all share the same tight size (the OK/Cancel/Reset footer keeps the standard size). The Audiveris folder-chooser button keeps the standard size (it is a shared framework control that is not resizable here).

## [0.22.16] — 2026-12-23

### Changed
- **The Reprise preferences rows are laid out consistently.** On the **Reprise** preferences page, label→control positioning now matches muse's native inline form rows instead of leaving stranded gaps. In **Imported scores**, the **Lyrics font** family picker and the **Lyrics font size** dropdown share one label column, so the two dropdowns line up right after a single standard gap (the font-family dropdown is no longer stranded far to the right). In **Text recognition**, the **Default language** label, its dropdown, and the "Used by default when you import a scan" hint now sit inline on one row instead of the label stacking above the dropdown, and each **Installed languages** entry is a compact inline status row (name · status · buttons) with standard spacing instead of wide table-like columns.

## [0.22.15] — 2026-12-23

### Changed
- **The Reprise preferences controls are sized to their content.** On the **Reprise** preferences page, the short value dropdowns no longer use arbitrarily wide fixed widths: the **Lyrics font size** (Imported scores), **Scan resolution** (Recognition), and **Default language** / **Add a language** (Text recognition) dropdowns are now only as wide as their widest listed option plus the standard dropdown chevron and padding. The **Add**, **Update**, and **Remove** language buttons are sized to their text label plus standard button padding instead of the default wide button floor. The lyrics font-family picker keeps its standard column width (matching muse's own typeface picker) since installed font names vary in length.

## [0.22.14] — 2026-12-22

### Changed
- **The Reprise import "Lyrics font size" control is now a dropdown of standard point sizes.** In **Edit ▸ Preferences ▸ Reprise ▸ Imported scores**, the lyrics font size is chosen from a Word-style list of point sizes — **8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72** (default **10**) — in place of the former up/down number box. A previously stored size that isn't on the list shows as its nearest listed size. The lyrics font family control and the import-only apply behavior are unchanged.

## [0.22.13] — 2026-12-22

### Changed
- **MuseHub crosslinks stay disabled after the upstream rewrite.** An upstream merge added a new `MuseHubLauncher` subsystem that re-enabled outbound Muse/MuseHub crosslinks. Reprise restores its standing no-outbound-crosslink stance: `MuseSoundsConfiguration::museHubUrls()` now returns no URLs, and `MuseHubLauncher::open()`/`openSoundLibrary()` no-op when there is nothing to open. The affected affordances (the mixer **Get sounds** / **Get FX** menu items, the first-launch **Free MuseSounds** button, and the MuseSampler-update dialog) remain visible but inert — clicking them does nothing and no browser, app, or MuseSounds Manager is launched.

## [0.22.12] — 2026-12-22

### Added
- **A top-level Preferences menu.** The main menu bar now has a **Preferences** entry between **Extensions** and **Help**, opening the same Preferences window. **Edit ▸ Preferences** is unchanged — both routes stay available.

## [0.22.11] — 2026-12-22

### Changed
- **The top menu bar is trimmed to what Reprise needs.** In the **View** menu, the **Timeline**, **Mixer**, and **Piano keyboard** panel toggles and the **Playback setup** item are removed, and **View ▸ Show** no longer lists **Sound flags**. In the **Tools** menu, **Resequence rehearsal marks** and **Copy lyrics** are removed. In the **Help** menu, **Online handbook**, **Ask for help**, and **Clear online-sounds cache** are removed, and **Help ▸ Diagnostics** is trimmed to only **Save diagnostic files** (the Reload-playback-cache and System paths/graphics/profiler entries are gone). The full developer diagnostics menu is unchanged in developer builds.

## [0.22.10] — 2026-12-22

### Changed
- **The Preferences window is trimmed to what Reprise needs.** In **Edit ▸ Preferences**, the **Video** category is removed entirely, and several sections that don't apply to the offline scan-proofing editor are gone: **Save & publish** keeps only auto-save (the cloud "Save to cloud" and "Publish to MuseScore.com" sections are removed); **Audio & MIDI** no longer shows the **Online sounds** section; **Import** no longer shows the character-set, **MEI**, or **MNX** sections; and **General** no longer shows the automatic-update section. The **Score** and **Percussion** categories remain visible but are grayed out (not selectable) and now sit at the bottom of the category list.

## [0.22.9] — 2026-12-22

### Changed
- **The Reprise preferences page is refined.** In **Edit ▸ Preferences**, the **Reprise** entry now sits at the top of the list, above **General**. On the Reprise page, the **Audiveris program** row now stretches its path box to fill the width, with the folder and **Detect** buttons pushed to the right edge. The **Scan resolution** control now sits directly beside its label, and is a dropdown of the supported resolutions — **200**, **300**, or **400 dpi** (default **300**) — in place of the former up/down number box. The Preferences dialog now opens on the **Reprise** page by default, instead of **General**.

## [0.22.8] — 2026-12-22

### Added
- **A new Reprise preferences section for imported scores.** Open **Edit ▸ Preferences ▸ Reprise** to find two new controls. **Clear remembered instrument names** makes Reprise forget the instrument (staff) and short names it has learned from your earlier scans, so future imports stop auto-filling them — this affects future imports only, never a score you have already opened or saved, and it asks you to confirm first. **Lyrics font** lets you choose the font family and size Reprise uses for the lyrics of each sheet you import; it applies only to newly imported scans (not to the global default style or to scores you already have), and left at the default it changes nothing.

## [0.22.7] — 2026-12-22

### Changed
- **The "Scans" tab now uses a scanner icon.** On the home screen's left menu, the **Scans** entry shows a scanner-style icon in place of the generic picture placeholder, so it reads at a glance as the place for your scanned sheet music.

## [0.22.6] — 2026-12-22

### Added
- **The "Confirm import details" window now remembers where you move it.** If you drag the window to a spot that suits you, Reprise reopens it in the same place on your next import — across sessions. It still opens centered the first time, and if a remembered spot would land off-screen (for example after unplugging a monitor) the window is nudged back onto your screen.

## [0.22.5] — 2026-12-22

### Fixed
- **A blank "Short name" is now honored.** In the "Confirm import details" window's **Instrument Names** tab, if you clear a part's **Short name** and leave it empty, Reprise now shows no instrument label on the systems after the first — instead of repeating the full staff name on every system. The long (staff) name still appears on the first system as before.

## [0.22.4] — 2026-12-22

### Fixed
- **The "Import Scan" window shows the scan's full file path.** The **File:** line in the import options window now shows the complete location of the file you picked — including the drive letter (for example `C:\Scores\song.pdf`) — instead of a path that was missing its drive letter.

## [0.22.3] — 2026-12-22

### Changed
- **The original-scan band's page/measure readout is easier to read.** The small "Page N · measure N" line next to the **Original scan** title is now a touch bolder in contrast so it reads clearly on the light theme, while staying visibly secondary to the band title (and it still reads well in the dark theme).

### Fixed
- **Import dialog close buttons sit flush against the right edge.** The close (✕) on the "Recognizing sheet music", "Recognition failed" and "Confirm import details" windows is now aligned to the dialog's right edge, matching the feedback window.

## [0.22.2] — 2026-12-21

### Changed
- **Tidied the About dialog.** The version line now shows a clean version number, the internal revision line was removed, and the dialog's spacing and overall size were tightened to fit its content. The "Visit" line and each component name (Reprise, Qt, MuseScore Studio, Audiveris, Tesseract) are now hyperlinks to their projects.

## [0.22.1] — 2026-12-21

### Added
- **The original-scan band now follows the title block too.** When you hover over — or select — the title, composer or any text in the header area above the first line of music, the "Original scan" band jumps to the top of the first page and highlights the whole region above the first staff, with the label reading **Page 1 · header**. Previously the band only followed the measures of the music itself, so there was no quick way to line the top of the scan up against the title block you were proofing.

### Fixed
- **A pedal (or other unlabeled) part no longer pre-fills with a wrong instrument.** When a scan has a part the recognizer couldn't name — such as an organ pedal line — it sometimes arrived carrying one of the scanner's arbitrary default voice names (**Voice Oohs**, **Choir Aahs** or **Synth Voice**). Reprise used to treat those as a real instrument and mark the part a confident **guessed** choice; it now recognizes them as placeholders and marks the part **please assign** (amber) instead, so you're prompted to choose the right instrument rather than starting from a confidently wrong one.

## [0.22.0] — 2026-12-21

### Added
- **Choose the instrument for each part when you import a scan.** The "Confirm import details" dialog now has a working **Instrument Names** tab that lists every part in your scan. Reprise reads the part name from the page and, when it recognizes the instrument, pre-fills it for you and marks the row **guessed**; parts it can't match confidently keep what the scanner read and are marked **please assign**. Each part has a **Choose…** button that opens the full instrument picker, and your pick is marked **you picked**. When you press **Save and Continue**, each part you changed is reassigned to the instrument you chose. Parts you leave alone are untouched.
- **Transposing instruments stay true to the printed page.** When you assign a **transposing instrument** (for example a B♭ clarinet, E♭ alto saxophone or F horn), the written notes stay exactly as printed on the scan while the sounding pitch — and the written key signature — are corrected automatically, so playback and the concert-pitch toggle are right. Chord symbols transpose along with the instrument.
- **Each part now has both a full and a short staff name, and you can edit both.** The Instrument Names tab shows a **Staff name** box (the full name on the first system) and a **Short name** box (the abbreviation on later systems) for every part, side by side. Reprise fills both in for you from the scan and the chosen instrument — keeping a real scanned name such as **I Soprano** or **Tenor** as the full name, and building a sensible short such as **S. I** / **S. II** from the instrument's abbreviation plus any part number (short-then-numeral, to match the parts that have a standard abbreviation) — and refreshes them when you pick a different instrument, unless you have edited a box yourself. You can correct a garbled name right in the box (for example change **Voice Oohs** to **Voice**); if you clear the **Short name**, the full name is used on every system. When you press **Save and Continue**, each part's full and short staff names are set to exactly what the boxes show — for **every** part, whether you edited it or left the names Reprise filled in — so the names you see in the dialog are the names you get in the score.
- **The Instrument Names list is grouped by section.** When a scan has parts that only appear partway through — for example a verse for voice and piano followed by an SATB alternate refrain on a later page — the tab separates them under labeled dividers (such as **Pages 1–2** and **Page 3 only**), so a multi-section score is easy to read at a glance. Parts that play from the opening are listed first. A score with a single section is shown as a plain list, with no dividers.
- **Your instrument choices and names are remembered.** When you reopen a scanned project and edit its import details, the Instrument Names tab shows the instruments and staff names exactly as you last confirmed them — including the parts you picked yourself — instead of re-guessing from scratch. Reprise also remembers the staff and short names you prefer for each instrument **across all your scans**: edit a part's **Staff name** or **Short name** and save, and the next time you import that instrument it fills in your preferred names for you (so if you always shorten **Piano** to **Pno**, you set it once). Part numbers are handled automatically — a remembered **Sop.** becomes **Sop. I** / **Sop. II** for each numbered part — your latest edit always wins, and a name you type by hand is never overwritten.

### Changed
- **You can look over your score while the "Confirm import details" dialog is open.** The dialog no longer locks the rest of Reprise, so while you are choosing instruments (or checking any detail) you can scroll, zoom and pan the music behind it to see exactly what was recognized. The dialog stays in front so you never lose it, and the score is held read-only while it is open — you can look but not accidentally edit — so nothing you do to inspect it can change the music before you press **Save and Continue**.
- **Reprise's import dialogs now sit on a raised card.** The "Confirm import details", feedback, recognition-progress and recognition-failed windows float on a clearly outlined card with a soft, downward-weighted drop shadow and a 1px hairline border, so they stand out from the window behind them instead of blending into it.
- **Tall import dialogs always stay fully on-screen.** When a scan has many parts, the "Confirm import details" dialog (and the feedback form) cap their height to fit your display — taking into account where the window sits — and scroll the details in the middle while the title bar and the buttons at the bottom stay put. Switching to a taller tab re-fits the window instead of overflowing, and a window positioned too low nudges up so the bottom buttons are never pushed off-screen. A slim scrollbar appears as soon as there is more content than fits, rather than only once you start scrolling.
- **No more "best guess" helper text in the import dialog.** The amber banner (and the matching in-tab note) that said the instruments were a best guess has been removed. Each part is already marked **guessed**, **please assign** or **you picked**, so the standing banner was redundant; the dialog now goes straight from its subtitle to the tabs.

### Fixed
- **Keyboard Tab now walks every control in the Instrument Names tab.** Pressing Tab used to get stuck on the first part's **Choose…** button; it now steps top-to-bottom through every part's **Choose…** button, **Staff name** field and **Short name** field in order, and on to **Cancel** and **Save and Continue** (Shift+Tab reverses), with a focus outline so you can see which control is selected.
- **The "Confirm import details" dialog no longer floats on top of your other apps.** It used to stay in front of everything on screen; now it stays above the Reprise window only — in front while you are in Reprise, and behind other apps when you switch away, returning to the front when you come back to Reprise.
- **Instrument auto-guess.** An unrecognized or placeholder part now correctly keeps the instrument the importer detected, instead of being falsely pre-filled as a confident "Grand Piano" guess. The written transposition key is honored when matching (Clarinet in B♭ → B♭ clarinet), and prefix, period and alias name forms are handled.
- **Feedback dialog — keyboard navigation and button alignment.** Tab now moves through the feedback form's fillable fields and the Send button — Subject → What happened → Steps to reproduce → Send (Shift+Tab reverses; the Suggestion form skips the bug-only Steps field). Send shows a focus outline when it is selected, so you can see that pressing Enter will submit. And the close (✕) and Send buttons now sit flush against the dialog's right edge.

## [0.21.0] — 2026-12-10

### Added
- **Developer-only automation tooling for testing Reprise (no user-facing change).** This release adds an internal test-automation and introspection layer used only during development and automated verification. It is available solely when Reprise is launched with the developer `--test` flag and is completely absent from a normal release build — there is nothing new for you to see or use, and no change to how Reprise imports, edits, proofs, or saves your music. (Under `--test` it lets development tooling inspect and drive the interface — read control, focus, selection and preference state, dump the UI and keyboard-navigation trees, send synthetic key and mouse input, run a small curated set of safe navigation and selection commands, read the log, cancel an in-progress import, and capture screenshots — strictly for development and testing.)

## [0.20.9] — 2026-12-10

### Changed
- **In the feedback window, the Tab key now moves through every field and button in order.** Pressing Tab in the Report a bug / Send feedback form used to jump only between the subject and description boxes. Now it steps through all of the controls in order — subject, the description (and, for a bug report, severity and steps to reproduce), then **Add files**, **Cancel** and **Send** — so you can fill in and send a report entirely from the keyboard.

## [0.20.2] — 2026-12-07

### Changed
- **After importing a scan, Reprise now starts you on the first note of the opening measure.** When an import finishes, the first note (or rest) of the first measure is selected automatically, so you have a clear place to begin proofing and the proofing band and magnifier line up on the start of the piece right away — instead of the score opening with nothing selected.

## [0.20.1] — 2026-12-07

### Changed
- **Feedback you send while offline is now saved and sent automatically once you're back online.** If a bug report or suggestion can't be sent because you have no internet connection, Reprise now keeps it — including your screenshots or PDF and the attached log — and sends it for you the next time you're online, instead of asking you to type it all again. Where you used to see a "couldn't send" error, you now see **"Saved — will send when you're back online."**, and the report goes out on its own shortly after your connection returns (and at the latest the next time you open Reprise). A report the tracker itself declines still shows its message right away so you can fix it.

## [0.20.0] — 2026-12-07

### Added
- **Report a bug or send feedback from the Help menu.** Two new items, **Help ▸ Report a bug** and **Help ▸ Send feedback**, open a short in-app form that sends your report straight to the Reprise feedback tracker. You give a subject and description; a **bug report** adds a **severity** (low / medium / high / critical), a separate **steps to reproduce** field, and automatically attaches your most recent log so the problem has context. You can also attach a few **screenshots or a PDF** (up to 5 files, 10 MB each). Reprise fills in your app version, operating system, and the screen you were on automatically, and never attaches your score or scan. When your report is sent you get a reference number; if it can't be sent (for example you're offline) the form stays put with a clear message so nothing is lost. (Sending needs an internet connection.)

## [0.19.18] — 2026-12-06

### Changed
- **The "Edit import details" button has moved to where it is easier to find.** The button added in 0.19.17 sat at the far right end of the bottom status bar; it now sits beside the workspace and view controls — immediately to the left of the **Workspace** control, as the first of that right-hand group — so it is closer to the other scan controls and easier to spot. It still appears only while a scanned project is open and re-opens the "Confirm import details" dialog for the current scan.

## [0.19.17] — 2026-12-05

### Added
- **Re-open the import-details dialog from the bottom status bar.** An **Edit import details** button (with a pencil icon) now sits in the status bar at the bottom of the window, next to the workspace, concert-pitch and page-view controls. It appears only while a scanned project is open and re-opens the "Confirm import details" dialog for the current scan — the same action as Tools ▸ "Edit import details…", now one click away.

## [0.19.16] — 2026-12-05

### Fixed
- **A restored compound time signature (such as 12/8) no longer breaks the opening rests.** When Reprise fills in a compound meter the recognizer dropped (added in 0.19.13), the piece's opening empty bars were still sized for the old 4/4 default — so the opening multi-measure rest split into separate one-bar rests and the first bar was wrongly flagged as a pickup, with "too few beats" warnings. Reprise now resizes those leading full-measure rests to the restored meter, so the opening multi-measure rest stays a single group and no false pickup or "too few beats" warnings appear. (Only the dropped-meter case is affected; scores whose meter the recognizer read correctly are unchanged.)

## [0.19.15] — 2026-12-04

### Changed
- **Password-protected (encrypted) PDFs are now declined up front with a clear message.** If you try to import a PDF that needs a password to open, Reprise detects it immediately and tells you in plain language that the PDF is protected and how to fix it (remove the password by re-saving or printing to a new PDF, then import again), instead of letting recognition run and fail with a confusing error. (Unlocking a protected PDF from within Reprise is planned for a future update.)

## [0.19.14] — 2026-12-04

### Fixed
- **Opening an older or damaged Reprise project is now more robust.** A project file whose internal data was truncated, hand-edited, or written by an older build could have a missing or malformed section (for example the proofing coordinate map). Reprise now tolerates these gracefully — it falls back to sensible defaults and still opens the project — instead of failing to open it. (No change to how a normal, current project opens.)

## [0.19.13] — 2026-12-03

### Fixed
- **A dropped compound time signature (such as 12/8) is now restored on import.** When the recognizer can't read a two-numeral meter it leaves the opening of the piece with no time signature, so it previously defaulted to 4/4. Reprise now infers a compound meter from the first full bar's note grouping and fills it in, while leaving any time signatures the recognizer did detect untouched. (This restores the meter and barlines only — the note grouping within a bar may still need a manual touch.)

## [0.19.12] — 2026-12-03

### Fixed
- **Tools ▸ "Edit import details…" is now available immediately after an import.** It was staying grayed out until the imported file was closed and reopened; it now enables as soon as the import is saved, so you can re-open the import-details dialog right away.

## [0.19.11] — 2026-12-03

### Changed
- **The Help ▸ About dialog now shows Reprise branding and the bundled component versions.** About now uses the Reprise logo and links to the Reprise project, and lists the versions Reprise is built on: Reprise itself, Qt, the MuseScore Studio base, and the Audiveris optical-music-recognition engine (with Tesseract bundled inside it).

## [0.19.10] — 2026-12-03

### Changed
- **The pickup length in the "Confirm import details" dialog is now a note-value dropdown.** Instead of typing a fraction, you pick the pickup length from a dropdown of note values (Quarter, Dotted quarter, Eighth, Dotted eighth, Half, Dotted half) shown with a note glyph. For an unusual pickup, choose "Other…" to reveal a free-text field and enter any length as a fraction (for example 5/8).

## [0.19.9] — 2026-12-03

### Added
- **Re-open the import-details dialog any time from Tools ▸ "Edit import details…".** The post-import "Confirm import details" dialog (the editor for title, composer, subtitle, key, time signature, tempo and pickup) can now be re-opened on demand for an open scan, so you can revise those details later instead of only right after importing. It is enabled for scan projects and greyed out otherwise.

### Changed
- **Renamed the post-import "Confirm the basics" dialog to "Confirm import details"** (the dialog header and its Edit-menu undo entry) for clearer wording.

## [0.19.8] — 2026-12-03

### Fixed
- **The proofing band and the "Recognizing sheet music" window now show the real page number.** When you imported specific pages of a multi-page PDF (for example page 5, or pages 6-8), the proofing band and magnifier showed the wrong page (page 1, or pages 1-3) and the progress window read "pages 1" regardless. Reprise now tracks each page's real source-page number, so the band header, the magnifier, and the progress label all show the actual page(s) - "Page: 5", "Pages: 6-8", or "Pages: 1-10" - and the correct page is remembered when you reopen a saved project.

## [0.19.7] — 2026-12-02

### Fixed
- **Scanned title, composer and lyricist no longer overlap or scatter in the title frame.** On some scans the recognized
  title block landed with the composer stacked on top of the "Text by…" line, or — on busy pages — scattered and garbled
  across the top of the score. Reprise now hands the recognized title, subtitle, composer and lyricist to MuseScore as
  score metadata rather than as placed scan text, so MuseScore lays out a clean title frame in its own style: the title
  centered, the composer on the right and the lyricist on the left, with no overlap. An arranger ("arr. …") line still
  rides along with the composer, and the recognized text remains editable in the **Confirm the basics** dialog. (Text the
  scanner read incorrectly is still shown as recognized — only its placement is fixed — so you can correct it there.)

## [0.19.6] — 2026-12-01

### Fixed
- **Scanned footers and typesetter lines no longer clutter the title frame.** On some scans every piece of recognized page
  text — including a bottom-of-page footer (for example a "Typeset using LilyPond… / Placed in the public domain…" block)
  and a duplicate of the title — used to pile into the title frame at the top of the score, overlapping the real title and
  composer. Reprise now drops bottom-of-page footers and typesetter/engraving boilerplate (LilyPond, Mutopia, "public
  domain", "free to distribute") before building the title frame, and keeps the scan's page size so the remaining credits
  land in their correct title / subtitle / composer / lyricist roles. Real titles, subtitles and composer lines are
  preserved.

## [0.19.5] — 2026-12-01

### Added
- **Import notices are back on the Confirm dialog.** Three notices that the old "Import finished" window used to show are now
  shown at the top of the "Confirm the basics" dialog, each only when it applies: a note when a multi-movement scan could
  not yet be combined into one score, a note when only the notes could be read (the text and lyrics couldn't), and a nudge
  to check the instruments in the Layout panel (F7) when they look like a best guess.

### Changed
- **Title and Composer pre-fill from more places.** When a scan stores the title or composer only in the page's title
  frame (not the standard metadata), the Confirm dialog now reads it from there instead of showing "unset" — so a title
  like "O Holy Night" that lives in the frame is pre-filled for you to confirm.

### Fixed
- **The Title pre-fills correctly when the scanner swaps it with the instrumentation.** Some scans file an instrumentation
  caption (for example "Voice and Piano") where the real title belongs and put the real title elsewhere, so the Confirm
  dialog used to pre-fill the Title with "Voice and Piano". Reprise now recognizes an instrumentation caption, moves it to
  the **Subtitle** (when the Subtitle is empty), and pre-fills the Title with the real title — so a song like "Hard Times
  Come Again No More" shows its real name. The correction is written to the score when you choose Save and Continue.

## [0.19.3] — 2026-11-30

### Added
- **"Confirm the basics" dialog after every scan import.** When a scan finishes importing, Reprise now opens a short
  dialog so you can confirm or correct what the scanner detected before you start proofing. It replaces both the old
  "Import finished" notice and the silent auto-close of the progress popup, and it is modal — the import isn't treated
  as finished until you resolve it. The fields are grouped into three tabs:
  - **Common:** Title, Composer, the initial **time signature**, the **key signature** (a sharps/flats slider), the
    **initial tempo** (a tempo word plus a note-value + BPM metronome), and a **pickup (anacrusis)** toggle with its
    beat length.
  - **Uncommon:** Subtitle, Arranger, Lyricist.
  - **Rare:** Translator, Copyright.
  When pages were skipped during recognition, a **skipped-pages banner** (with a Copy button) appears at the top of the
  dialog.
- **Save and Continue applies your confirmations to the score.** Only the fields you actually changed are written, as a
  single undo step: the text credits (to the score's metadata and, where they have a title-frame style, the title
  frame); a real **re-bar** for a changed initial time signature (scoped to before the next time signature, so later
  meter changes are preserved); the key signature on every staff; the tempo mark (its metronome drives real playback);
  and the pickup measure. A blank field is written as blank — Reprise never injects placeholder or default text.
- **Your confirmations are remembered.** What you confirmed, and what the scanner originally detected, is saved inside
  the Reprise project (`.repr`), and the Scans-list card updates to reflect the Title/Composer you confirmed.
  Cancelling writes nothing.

## [0.18.10] — 2026-11-29

### Changed
- **Gradual tempo changes (*rit.*, *accel.*, …) anchored to an inner staff now become proper gradual tempo lines
  too.** A scanned gradual-tempo word that the scanner attached to a lower part/staff is re-anchored to the top staff
  on import, so it promotes to a bold, system-anchored **gradual tempo change** (a *ritardando*/*accelerando* line)
  instead of plain staff text — the gradual-tempo analog of 0.18.6's tempo-word re-anchor. Italic *rit.*/*accel.* are
  included; a direction placed below the staff is left as staff text.

## [0.18.9] — 2026-11-29

### Changed
- **The Import Scan dialog shows the auto-selected recognition tier as an inline badge again.** The "why this tier"
  indicator is back on the chosen tier's row — an accent *Matched to your scan (~N dpi)* when Reprise detected the
  scan resolution, or a neutral *Default* when it couldn't. The badge is right-aligned and the tier's subtitle elides
  beside it, so the long matched text fits without clipping or widening the dialog.

## [0.18.8] — 2026-11-29

### Changed
- **OCR'd dynamics now import as proper dynamics instead of lyrics.** The scanner often mis-reads a staff dynamic
  (*mf*, *pp*, *sfz*, …) as a sung lyric syllable; Reprise now recognizes a dynamic that was mis-filed as a lyric and
  imports it as a real dynamic on the staff. Single-letter *f* / *p* convert only when they stand alone (so real
  single-letter lyrics are left untouched); multi-letter dynamics always convert.

## [0.18.7] — 2026-11-29

### Changed
- **"Tempo Primo" / "Tempo Prima" are now recognized as tempo marks on import.** A spelled-out *Tempo Primo* (or
  *Tempo Prima*) now imports as a bold, system-anchored tempo mark, like the roman-numeral *Tempo I* already did.

## [0.18.6] — 2026-11-28

### Changed
- **Tempo words anchored to an inner staff now become proper tempo marks too.** A scanned tempo word (*Moderato*,
  *Allegro*, …) that the scanner attached to a lower part/staff is re-anchored to the top staff on import, so it
  promotes to a bold, system-anchored tempo mark — completing the 0.18.5 behavior (which only covered tempo words
  already on the top staff).
- **Imported text uses the score's own font sizes.** The scanner's per-element OCR-measured font size is dropped on
  import, so lyrics, tempo marks and other text follow the clean style sizes (bold/italic styling is preserved).

## [0.18.5] — 2026-11-28

### Changed
- **Recognized tempo words import as proper tempo marks.** Via MusicXML text-type inference, tempo words on the top
  staff (*Moderato*, *Allegro*, *Andante*, …) now import as bold, system-anchored **tempo marks** instead of plain
  staff text; common credits/subtitles are inferred, metronome fraction glyphs are converted, and Audiveris's
  "This music has been legally downloaded" notice is dropped. (A tempo word the scanner anchors to a lower staff
  stays staff text — MuseScore only promotes tempo on the top staff.)

## [0.18.4] — 2026-11-28

### Changed
- **Imported lyrics now use the score's default font (Edwin)**, consistent with the rest of the score, instead of the
  scanner's sans-serif. Reprise applies MuseScore's default typeface to a scan import (the font analog of re-engraving
  with MuseScore's own layout).

### Fixed
- **A fresh scan import now saves the detected per-page deskew angles into the `.repr`** (provenance). Previously the
  straightening angle was recorded only when a project was re-saved after reopening; a first import left it empty.

## [0.18.3] — 2026-11-27

### Added
- **The Import Scan dialog now tells you why a recognition quality was auto-selected.** When Reprise detects a scan's
  real resolution it shows *"Matched to your scan (~N dpi)"*; when it can't (a born-digital PDF with no scanned image,
  or an unreadable file) it shows *"Default"* with a *"couldn't detect this PDF's scan resolution"* note.

### Changed
- **An undetectable PDF now pre-selects Standard (300 dpi)** instead of the last-used quality, so a born-digital or
  unreadable PDF no longer silently inherits a prior *Best (400 dpi)* choice.

## [0.18.2] — 2026-11-25

### Added
- **Your proofing view is remembered per project.** When you close a Reprise project, the original-scan band zoom,
  the magnifier zoom, and the measure you were on are saved into the `.repr` and restored the next time you open it.

### Changed
- **The original-scan band opens at 50% by default** (was 100%).

### Fixed
- **Collapsing or ignoring a timing problem no longer marks the project as modified** — navigating, zooming, and
  collapsing rows no longer trigger a "save changes?" prompt on close.

## [0.18.1] — 2026-11-25

### Changed
- **Clicking a timing problem's chevron now jumps to it too** — selecting the measure and following it in the
  original-scan band, not just expanding/collapsing the record (matching a row click).
- **The original-scan band zooms out further** — its minimum zoom is now 25% (was 50%).
- **Smaller "ignored" check mark** in the Timing problems list.

## [0.18.0] — 2026-11-25

### Added
- **Timing problems are now collapsible two-line records.** Each problem shows a disclosure chevron and the measure
  description, with its action buttons on a second line. Records start collapsed; clicking a row expands it and jumps
  to that measure.
- **Fix and Ignore actions.** A "Too few beats" measure offers **Fix** (extend it to the time signature) and
  **Ignore**; other problems offer **Ignore**. Ignoring dims the record in place, marks it with a small check, and its
  button becomes **Restore**; the panel count reflects the remaining (non-ignored) problems.
- **Collapse and ignore states are saved in the project (`.repr`)** and restored when you reopen it.

### Changed
- **A working cursor shows during brief loads** — clicking a Timing problems row, and opening a recent scan from the
  Scans home, now show a busy cursor so it's clear something is happening.

## [0.17.13] — 2026-11-24

### Added
- **The navigator warp now shows a focus cue where the pointer jumps.** Double-clicking a problem measure pulses its
  red highlight a couple of times; a one-click Fix flashes the corrected measure in accent blue, then fades.

## [0.17.12] — 2026-11-24

### Added
- **Double-clicking a timing-problem row — or clicking its Fix button — moves the pointer onto that measure in the
  editor.** This re-syncs the original-scan band and detail view to the measure (via hover-follow). A single click
  still just selects and follows, without moving the pointer.

## [0.17.11] — 2026-11-24

### Fixed
- **Clicking a timing-problem row again re-centers the original-scan band on that measure.** Previously, after you
  moved the mouse over other measures (which makes the band follow the mouse), clicking the same row again did nothing
  until you first clicked a different row; now it always jumps the band back to that measure.
- **The score tab no longer shows the ".repr" file extension.** The tab now reads, e.g., "hardtimes-a4" instead of
  "hardtimes-a4.repr", matching the window title.

## [0.17.10] — 2026-11-24

### Changed
- **The "Original scan" band's page/measure caption is easier to read.** The "Page X of N · measure Y" text beside
  the "Original scan" label now uses the primary text color instead of a lighter gray, so it reads clearly on the
  light theme's cream header. The bold "Original scan" label still stands out as the heading.

## [0.17.9] — 2026-11-24

### Added
- **One-click "Fix" on a timing problem.** On a measure flagged "Too few beats" in the Timing problems panel, a
  **Fix** button extends the measure to its time signature by adding rests — you then replace a rest with the note
  Reprise couldn't read (it does not guess it). Fix is disabled on "Too many beats" and repeat rows, since removing
  beats could delete notes. A single undo reverts the change.

## [0.17.8] — 2026-11-24

### Fixed
- **The resize divider between the original-scan band and the score no longer drags on hover.** It now moves only
  while you hold the mouse button down, as expected.
- **The Scans list shows only Reprise projects (`.repr`).** Other files you may have opened no longer appear as scan
  entries.
- **Opening a project that has no scan clears the detail view** instead of leaving the previous scan's band and
  detail view showing.

## [0.17.7] — 2026-11-24

### Changed
- **Reprise opens maximized on first launch.** A fresh install now opens maximized instead of a small default
  window. Once you resize or move the window, your size and position are remembered and restored as before — a
  returning window is never force-maximized over your saved layout.

## [0.17.6] — 2026-11-24

### Changed
- **Timing problems read in plain language.** Each row now says "Too many beats" or "Too few beats" instead of a raw
  time fraction; the exact counts are available on hover.
- **Clicking a Timing problems row selects and scrolls to that whole measure** in the editor.
- **A flagged measure is marked in red** — a red outline around it in the editor, and a red highlight in the
  original-scan band and detail view — to set it apart from a normal (blue) selection.
- **The Timing problems panel now has a neutral gray background**, distinct from the cream of the read-only
  original-scan and detail views, so it reads as interactive.

## [0.17.5] — 2026-11-23

### Fixed
- **Opening a multi-page project no longer freezes for several seconds.** The original-scan band and detail view now
  render each scanned page only when you first move to it, instead of rendering every page up front — so a project
  opens quickly no matter how many pages it has (a long scan that used to lock the window for several seconds now
  opens in about a second).

## [0.17.4] — 2026-11-23

### Added
- **The Timing problems list now flags wrong-length measures.** A measure whose actual length doesn't match its time
  signature — a common sign of a recognition rhythm mis-read — is now listed (e.g. "m. 38 — Wrong length 7/8 of
  3/4"), with click-to-jump like the other entries. Pickup/anacrusis bars and a matching completing final bar are
  excluded so they aren't flagged.

### Changed
- **The Full detail view opens a bit wider by default** so the Timing problems rows read fully.

## [0.17.3] — 2026-11-23

### Changed
- **Recent-scan names no longer run off the line.** On the Scans page, the composer/credit text inside a recent
  scan's name is now capped with an ellipsis so a long credit block doesn't fill the whole row (the title and page
  range still show in full).
- **The detail view opens narrower by default.** The right-hand detail (magnifier) column now starts at about half
  its previous width, leaving more room for the score and the original-scan band. You can still drag it wider.

## [0.17.2] — 2026-11-23

### Added
- **A heads-up when the recognized instruments look like a guess.** When import can't confidently identify the
  instruments — for example when the parts all collapse to one placeholder voice — the **Import finished** window now
  suggests opening the **Layout** panel (press **F7**) to set them. Confidently-recognized scores, including a plain
  piano duet, don't show the note.

## [0.17.1] — 2026-11-23

### Changed
- **The Timing problems list now lives in the detail-view panel and only appears when there's something to fix.**
  Instead of its own separate panel, timing problems show as a section directly below the detail view, and that
  section disappears entirely when a score has no timing problems — so a clean score stays uncluttered.

## [0.17.0] — 2026-11-23

### Added
- **A "Timing problems" panel.** Reprise now lists measures whose recognized rhythm doesn't add up — a voice too
  long for its bar, or an incomplete / corrupted measure — showing the measure, the staff, and what was found vs
  what was expected. Click a row to jump straight to that measure in the score, the original-scan band, and the
  detail view. A clean score shows "No timing problems found," and the list refreshes as you edit.

### Changed
- **No more generic "this score is corrupted" pop-up on scan import or project reopen.** Scanned music routinely has
  incomplete or irregular measures, so that dialog was just noise on an import; the new Timing problems panel
  surfaces the genuine issues instead. (Ordinary MuseScore / MusicXML files you open still warn as before.)

## [0.16.18] — 2026-11-23

### Changed
- **Imported scores now keep their recognized instruments.** Reprise no longer forces every part to Grand Piano on
  import — the instruments Audiveris identifies during recognition (and their transposition) are preserved, and you
  can reassign any part in the **Layout** panel. (The all-Grand-Piano default was a temporary stopgap until the
  recognized instruments could be trusted to stand.)

## [0.16.17] — 2026-11-23

### Changed
- **Straightening a tilted scan is now decided per scan, not per page.** If any page of a scan is noticeably
  tilted, Reprise straightens the whole scan before recognition; if the scan is straight (or only very slightly
  tilted) it is handed to recognition untouched and the engine handles minor skew itself. This avoids needless
  image resampling on straight scans, and fixes a problem where straightening only some pages of a multi-page
  scan could crash recognition and fall back to a lower-quality result.

### Fixed
- **Skew detection now measures the scan correctly.** PDFs were being measured against a blank background, so even
  a perfectly straight page could read as tilted and get needlessly straightened; Reprise now flattens each page
  onto white before measuring, so straight scans are correctly left alone and tilted scans get a true angle.
- **A failed recognition on a straightened scan now recovers automatically.** If recognition errors out on a
  straightened scan, Reprise retries with the original un-straightened scan (and its existing padding recovery)
  rather than giving up on the import.

## [0.16.16] — 2026-11-22

### Added
- **Open a scan straight from File ▸ Open, or by drag-and-drop.** File ▸ Open now accepts PDFs and images and runs
  them through the full Import Scan flow (with the options dialog), and you can drag a scan onto the window to
  import it. The New Scan tile and the Import Scan… menu still work exactly as before.

## [0.16.15] — 2026-11-22

### Changed
- **Opening a Reprise project no longer freezes for several seconds.** The scan rendering that used to block
  opening a project (especially a multi-page one) now runs off the opening path and only as needed — so the
  editor comes up quickly and the detail view fills in just after — and a busy cursor shows while a project loads.

## [0.16.14] — 2026-11-22

### Fixed
- **Large scans no longer fail with a "too large" error after straightening.** Deskewing a near-maximum-size scan
  could push the straightened image just over Audiveris's size limit and abort the import; Reprise now caps the
  import resolution per page so the straightened render stays under the limit — only when needed, so normal-size
  scans are unaffected.

## [0.16.13] — 2026-11-22

### Added
- **Fine zoom and drag-to-pan in the proofing panels.** Hold **Shift** while mouse-wheeling over the original-scan
  band or the detail view for fine (1% per notch) zoom, and **left-click-drag** inside either panel to reposition
  the scan where you want it. Your pan is kept as you zoom and resets when you move to a new measure.

### Changed
- **The normal wheel-zoom step in the proofing panels is now 5% per notch** (was 8%), for smoother control.

## [0.16.12] — 2026-11-22

### Fixed
- **Deskewed projects no longer crash on open.** A deskewed Reprise project (`.repr`) saved without recorded skew
  angles could crash the app instantly when reopened; Reprise now reads that optional data defensively. All
  previously-deskewed projects are openable again.

## [0.16.11] — 2026-11-22

### Fixed
- **The original-scan band and detail view now follow across pages of a multi-page scan.** Moving to a measure on
  a later page switches the panels to that page's scan. (After the cream tint was added in 0.16.10 they had been
  staying on page 1's image when you crossed onto a later page.)

## [0.16.10] — 2026-11-22

### Changed
- **The cream read-only tint now covers the scan itself.** The original-scan band and detail view tint the scan's
  paper cream (notes stay dark), so the panels read cream everywhere, not just in the margins.
- **Smaller mouse-wheel zoom step** in the proofing panels, for finer control.
- **Snappier hover-follow** — the band and detail view keep up as you move the mouse across measures (the follow
  delay used to restart on every move and only caught up once the mouse stopped).

### Fixed
- **The band and detail view now open already showing the first measure**, instead of staying empty until you
  hover over the score.
- **The original-scan band no longer comes up blank on open** (a compositing quirk left its scan unpainted until
  something forced a redraw).

## [0.16.9] — 2026-11-22

### Changed
- **File ▸ Save As now offers MusicXML, and drops the experimental folder format.** You can save directly as a
  Reprise project (`.repr`), a MuseScore file (`.mscz`), Compressed MusicXML (`.mxl`), or Uncompressed MusicXML
  (`.musicxml`). The old "Uncompressed MuseScore folder [experimental]" option has been removed.

## [0.16.8] — 2026-11-22

### Changed
- **The original-scan band and detail view now carry a warm, read-only tint.** Both proofing panels use a soft
  cream/ivory background (theme-aware) that sets them apart from the white editable score and makes clear they're
  for reference, not editing. The scan itself keeps its true colors — only the panel background and the detail
  view's frame are tinted.

## [0.16.7] — 2026-11-22

### Added
- **Zoom the original-scan band and the detail view with the mouse wheel.** Scroll the wheel over the following
  original-scan band or the floating detail view to zoom its scan in or out. The view stays centered on the
  measure/note you're on and keeps your chosen zoom as you move through the score, and a small percentage readout
  appears while you zoom. Each panel keeps its own independent zoom.

## [0.16.6] — 2026-11-22

### Added
- **Recent scans now show the title, composer, and pages at a glance.** Each entry in the Scans home reads
  *"Title (Composer) [pages]"* — e.g. *"Dynamics 1 (Leon Vinken) [all]"* — using the score's own title and
  composer, falling back to the file name when no title is available and omitting the composer when there isn't
  one. The page part reflects what you imported (`[all]` / `[pages 1–2]` / `[page 5]`).

## [0.16.5] — 2026-11-22

### Added
- **Tilted scans are straightened automatically before recognition.** Reprise now measures each page's skew and,
  when a page is rotated, straightens it before running recognition — which markedly improves results on tilted
  scans (far fewer misread measures, barlines, and key signatures). Pages that are already straight are left
  untouched. A "Straightening the scan…" step appears in the progress window while it runs, the proofing view shows
  the straightened page with its highlight boxes aligned, and your untouched original scan is preserved alongside
  the straightened version inside the Reprise project (`.repr`).

## [0.16.4] — 2026-11-21

### Changed
- **Recovery retries now explain themselves.** When Audiveris trips on a page and Reprise re-runs to recover the
  rest of the music, the progress window shows a gold "A page had trouble — retrying to recover your music…" banner
  during the recovery pass — instead of silently appearing to process the pages a second time.

### Fixed
- **The progress window's recognition log can be copied.** The Details log now supports drag-selection, Ctrl+A /
  Ctrl+C, and a Copy button — matching the "Recognition failed" window.

## [0.16.3] — 2026-11-21

### Added
- **Scans with a few unreadable pages now import the rest of your music.** If some pages of a multi-page scan
  can't be recognized — a cover or title page with no music, a page whose resolution is too low, or an oversized
  page — Reprise now skips just those pages, imports the good ones, and shows an **Import finished** summary
  listing exactly which pages were skipped and why (with a **Copy** button). Previously a single bad page could
  fail the whole import. If a skipped page falls *between* good pages (so the remaining music can't yet be joined
  into one score), Reprise says so rather than silently dropping part of the music. An import where *no* page can
  be read still shows the "Recognition failed" window.

### Fixed
- **The "pages skipped" summary always appears, and on its own.** The Import finished notice now shows whenever
  pages were skipped, regardless of the "Close this window after importing" setting, and the progress window is
  dismissed first — so you see a single clean notice instead of two stacked windows.

## [0.16.2] — 2026-11-21

### Changed
- **Recognition failures now explain themselves in plain English.** When a scan can't be recognized, the
  "Recognition failed" window leads with a calm, specific reason and suggestion — e.g. *"This page's resolution is
  too low for the staff size. Try a higher resolution scan (around 300 DPI), or use a scan that has one score page
  per page of the PDF/image."* — instead of a technical error dump. The full Audiveris log is tucked behind a
  **"Details"** disclosure (collapsed by default), with a **Copy** button, an **"Open log file"** button, and
  Ctrl+A / Ctrl+C selection. Specific messages cover a too-low-resolution scan, a no-music/cover page, and an
  oversized image.

## [0.16.1] — 2026-11-21

### Fixed
- **The New Scan / import folder no longer resets to Documents.** Reprise remembers your last import folder and
  opens the picker there. Previously it fell back to Documents if that folder didn't pass an existence check — which
  could fail for a OneDrive / cloud folder even when it's available. It now trusts a remembered absolute folder and
  lets the file dialog open it.

### Changed
- **New Scan and File ▸ Open default to your Scores folder** (where Reprise projects are saved) when there's no
  remembered folder yet, instead of top-level Documents.

## [0.16.0] — 2026-11-20

### Added
- **Custom `.repr` project format — scans now save and reopen with the full proofing view intact.** Importing a
  scan auto-saves a Reprise project (`.repr`) to your Scores folder; reopening it (from the Scans list or
  File ▸ Open) restores the original-scan band and the magnifier as they were, so you can pick proofing back up
  where you left off. A `.repr` bundles the editable score, the original scan, and the proofing coordinate-map;
  re-importing the same scan creates a numbered copy rather than overwriting. Open/Save/Save-As use `.repr`;
  Export produces MusicXML and MuseScore `.mscz`. Scores saved before this version still open (score only,
  without the proofing view).

## [0.15.1] — 2026-11-20

### Changed
- **Only one recognition runs at a time.** Starting an import while another is still being recognized is now
  blocked -- the New Scan button and the File menu item grey out during recognition, and a second request is
  refused with "A recognition is already in progress" -- so you no longer end up with two progress windows at once.

### Fixed
- **Recognition failures now open a dedicated "Recognition failed" window** instead of the progress window turning
  into the error display. The new window has its own title, the selectable Audiveris log, and a Copy button; the
  progress window closes first.

## [0.15.0] — 2026-11-20

### Added
- **Two-pane proofing view: the magnified "Full detail view".** A floating, dockable panel shows a
  magnified close-up of the original scan at the note you have selected, with the exact note head boxed,
  so you can check each recognized note against the original at a readable size. View-only.
  - Built on a per-note coordinate map (`IProofingMapService` now holds per-note pixel boxes derived from
    the Audiveris `.omr`, matched by a diatonic step+octave / clef-aware / positional key): the matched
    note head is boxed; a note with no reliable match (e.g. a user-added grace note, which Audiveris does
    not recognize) falls back to a dashed measure-level marker instead of pointing at the wrong place.
- **The original-scan band now scrolls smoothly to follow your position** — animated when the window is
  visible, and instant when it is minimized (so it follows reliably in every window state).

## [0.14.0] — 2026-11-20

### Added
- **Two-pane proofing view (first half): the original scan now shows alongside your score.** After an import, a readable,
  view-only band appears above the editable score showing the original scanned page. As you move through the recognized
  score the band auto-scrolls to the matching system and highlights the measure you are on, so you can compare the
  recognition against the original -- the core PhotoScore-style proofing workflow. One-way: the band follows the score;
  clicking the band does not move the cursor.
  - Built on a new import-time coordinate map (`IProofingMapService`): each measure's pixel rectangle on the source page
    is captured from the Audiveris `.omr` and kept with the open score, so the band lines up with the re-engraved MuseScore
    measures. Measures are aligned positionally (pickup = measure 0); the source page renders via Qt::Pdf (PDF) or
    `QImageReader` (images).
  - The band is a dock panel in the notation page, hidden for scores with no proofing map, so normal scores are unaffected.
  - The close-up magnifier ("Full detail view", a floating window) and persisting the proofing map with saved projects are
    planned next.

## [0.13.1] — 2026-11-19

### Fixed
- **New-Scan picker never falls back to the process working directory.** `ImportPdfController::defaultImportPdfDir()`
  now treats a stored `lastImportPdfDir` that is non-absolute (e.g. a stale `"."` left by a relative/MCP import) the
  same as empty and falls through to the platform Documents folder. Previously such a value passed `exists()` and
  resolved against the process CWD (`build.release`), so the picker could open there instead of the user's folder.
  `QFileInfo::isAbsolute()` is used so both path separators are handled (muse `io::*` splits on `/` only). Hardens the
  0.12.14 settings-identity pin.

## [0.13.0] — 2026-11-19

### Added
- **Two agent-facing MCP "drive" tools let an agent navigate the Reprise UI and capture dialogs in-process — without
  bringing the window to the foreground and without synthetic mouse input** (the Firefox-bridge model). Both run
  synchronously on the Qt GUI thread via the same `commandDispatcher()->onRequest<Cmd>` dispatch path the existing capture
  tools use, so neither needs focus.
  - **`reprise/navigate`** (new) opens a named app-shell screen via `interactive()->open(UriQuery(...))`. Its required
    `target` is one of `scans` (`musescore://home?section=scores`), `plugins` (`musescore://home?section=plugins`),
    `learn` (`musescore://home?section=learn`), `home` (`musescore://home`, default section scores) or `notation`
    (`musescore://notation`, the score page). It returns `ok`, `page` (the resolved URI) and `error`; an unknown target
    returns `ok=false` with an error naming the valid targets. The handler lives on `ImportPdfController`.
  - **`reprise/capture-screenshot`** gains a third `target`, **`dialog`**, alongside `window` and `score`. It grabs the
    topmost open dialog/popup `QQuickWindow` (owned popups/dialogs/menus are NOT part of the main-window grab) to a PNG,
    reusing the bounded exposed-window wait idiom from `captureImportDialog`. Unlike that tool it does NOT close the
    dialog afterwards — it captures one the agent opened separately and may still want. If the top window is the main
    window or null it returns `ok=false` with "no dialog or popup is open".

## [0.12.22] — 2026-11-19

### Fixed
- **The "Clear recent scans" confirmation dialog's affirmative button is no longer blank.** The confirm dialog raised by
  the Scans page overflow menu passed the bare standard `IInteractive::Button::Clear` enum to `question()`. In muse,
  `Interactive::buttonData()` only assigns label text to a handful of standard buttons (Ok/Save/Cancel/Discard/Yes/No/...);
  `Button::Clear` falls through to an empty-text `ButtonData`, so the button rendered with no caption. The affirmative button
  is now built fork-side as a custom `ButtonData` with explicit text ("Clear recent scans"), `accent = true`, and
  `AcceptRole`, while Cancel reuses the labeled standard `buttonData(Button::Cancel)`. The default button stays Cancel and
  the confirm behavior is unchanged (the resolve handler still matches `Button::Clear` because the custom button keeps that
  id).

## [0.12.21] — 2026-11-19

### Fixed
- **The desktop window title bar no longer leaks the open score's raw filename on the Scans home page.** The title is
  produced by `MainWindowTitleProvider`, which keyed only off "is a project current" — so once a score became the current
  project, its raw file name (for example `rochut-p5-300dpi-padded.reprise-stripped.musicxml`, extension and internal
  `.reprise-stripped` marker included) stayed in the title bar even after navigating back to the Scans/Home page, where it
  was never Reprise-branded. The provider now also tracks the current *main page* (via `IInteractive::isOpened()` against the
  notation page URIs, which is stable under transient dialogs/popups). The title now reads exactly **`Reprise`** on the
  Home/Scans page or with no score open, and **`<clean name> — Reprise`** (em dash) only while a score is being edited on
  the notation page. The `<clean name>` uses the same shared clean-name transform as the Scans list
  (`repriseCleanDisplayName()`: last-dot extension strip that keeps internal dots, then a trailing `.reprise-stripped`
  removal), so `rochut-p5-300dpi-padded.reprise-stripped.musicxml` shows as `rochut-p5-300dpi-padded — Reprise`. The
  unsaved-changes indicator (the separate `fileModified` state fed to `MainWindowBridge`) is unchanged.

## [0.12.20] — 2026-11-19

### Added
- **The "Scans" home page can now clear its recent-scans list.** A new "..." overflow button in the page's top-right
  toolbar (beside the search box and the grid/list view toggle) opens a menu with **Clear recent scans**. Choosing it
  shows a light confirmation — "Clear recent scans history?" / "This won't delete your files." — and, on confirm, forgets
  every entry in the list. This is non-destructive: it only clears the recent-opened *references* (via MuseScore's existing
  `IRecentFilesController::clearRecentFiles()`); the scanned files on disk are never read or deleted. The per-item
  right-click context menu's **Remove from recent files list** (stock MuseScore, backed by `removeRecentFile()`) continues
  to forget a single entry the same non-destructive way.

## [0.12.19] — 2026-11-19

### Changed
- **The "Scans" home list now shows a clean base name in the NAME column.** Each entry previously displayed the full file
  name, including the `.musicxml`/`.mscz`/`.mxl` extension and Reprise's internal `.reprise-stripped` marker (for example
  `Tchaikovsky Waltz of the Flower.reprise-stripped.musicxml`). The list now derives the shown text with Qt's
  `QFileInfo::completeBaseName()` (last-dot logic, so internal dots such as those in `Saint Saens... Hostia. Christmas
  Oratorio` are preserved) and then strips a trailing `.reprise-stripped`, leaving just `Tchaikovsky Waltz of the Flower`.
  This is display-only: the underlying path used to open, sort, and identify each entry — and the files on disk — are
  untouched. Markers that are part of the real name, such as a `-padded` suffix, are kept.

## [0.12.18] — 2026-11-19

### Fixed
- **The Import Scan dialog's "File:" line now shows just the file's name, not a path.** The read-only header was built with
  MuseScore's `io::filename()` helper, whose path splitter only recognizes the `/` separator. On Windows a file picked
  through the native dialog arrives with `\` separators, so the helper failed to find the final separator and returned the
  whole path with only the drive letter stripped (for example `\Users\you\scans\rochut-p5-300dpi.png`) instead of the
  basename. The line now derives the name with Qt's `QFileInfo`, which handles both `/` and `\` on every platform, so it
  reads a clean `rochut-p5-300dpi.png`. Applies to both the interactive import and the MCP dialog-capture path.

### Changed
- **The left "Scans" sidebar item has a clearer icon.** It previously reused the generic music-notes glyph (shared with
  the editor); it now uses an image/picture glyph, which better signals that this is where scanned PDFs and images are
  brought in.

### Docs
- **`CONTRIBUTING.md` now points contributors to Reprise.** It directed people to MuseScore's Contributing wiki page;
  it now sends issues and pull requests to the Reprise repository, while still pointing changes to the underlying
  notation/engraving/playback engine upstream to MuseScore and asking that MuseScore's copyright and license headers be
  kept intact.

## [0.12.17] — 2026-11-19

### Fixed
- **A second scan imported without closing the first no longer leaves its progress popup stuck forever.** When you import a
  scan while a score is already open, MuseScore opens the new score in a separate window (a separate program instance), and
  the recognition popup lives in the original instance. The popup's "Done" step — which fills in the measure count, applies
  the temporary Grand-Piano default, and auto-closes the popup — was driven only by the imported score becoming the current
  score *in the popup's own instance*. On that second import the score opens elsewhere, so that signal never arrives: the
  popup sat on the last recognition line ("finishing the page") indefinitely and never closed (no crash, just a stuck
  popup). Reprise now also finalizes "Done" directly from the import's own open result, so a second (or third, …) import in
  one session reliably reaches "Done" and auto-closes. Because that score opened in another window, the popup shows a plain
  "Done" without the measure count, and the Grand-Piano default is not applied from here (it would otherwise be applied to
  the wrong score — the one still open in this window). The first import of a session is unchanged: it still opens in-window
  and shows the full "Done — recognized N measures across M pages" line with the Grand-Piano default applied. Real open
  failures and the settled auto-close (no close-time crash) are preserved.

## [0.12.16] — 2026-11-19

### Changed
- **The recognition progress popup's "Details" expander now shows its open/closed state with a rotating chevron, and the
  redundant "Show/Hide recognition log" text is gone.** The "Details" control alone expands and collapses the recognition
  log, so the separate "Show recognition log" / "Hide recognition log" label beside it was removed. The icon to the left of
  "Details" is now a disclosure chevron that points right when the log is collapsed and rotates down (with a smooth
  animation) when it is expanded — the same affordance the intake "Import Scan" dialog's "Options" section uses — so the
  state is self-evident. The recognition log itself, Cancel/Close, the auto-close on success, and the modeless draggable
  popup behavior are unchanged.

## [0.12.15] — 2026-11-19

### Fixed
- **Scans whose systems are indented are no longer mis-imported as only their first movement.** Audiveris treats an
  indented system (a system that starts further to the right than its neighbours) as the beginning of a new *movement*,
  and when a scan contains more than one such movement it exports a separate MusicXML (`.mxl`) file per movement. Reprise
  assumes a single `.mxl` and imports only the first one, so everything after the first indented system was silently
  dropped. Reprise now passes Audiveris `ProcessingSwitches.indentations=false` on *every* import — both PDF and image,
  unconditionally, regardless of the recognition/OCR options — which disables indentation-based movement splitting so
  Audiveris emits one combined `.mxl` and the whole scan is imported.

## [0.12.14] — 2026-11-19

### Changed
- **The last-used "New Scan" import folder is now permanently protected from being reset by future app-identity changes.**
  This is hardening, not a fix for an active bug: at the current version the remembered import folder already persists
  across launches *and* across version upgrades, because Reprise stores it in the normal user-settings file whose location
  is keyed by the application name — and that name is now the stable, version-independent constant `RepriseDevelopment`.
  Earlier in the fork's life the application identity changed several times (MuseScore Studio 5 → Reprise 5 → Reprise), and
  each change moved the settings file and so appeared to "reset" the remembered folder on a new build. That churn has
  settled, so the folder already sticks today; this release simply *pins* the settings identity to that constant (mirroring
  upstream's own fix for the same class of problem) so that a future rebrand, version bump, or other identity change can
  never again orphan a user's settings. The pinned name equals the name in use today, so no existing settings are moved or
  lost. The remembered folder continues to be written with the same cross-instance-synced setter as before.
- **The "New Scan" dialog's first-run / empty fallback folder is documented as the platform's top-level Documents folder.**
  When no import folder has been remembered yet (or the remembered one no longer exists), the dialog opens at the operating
  system's Documents folder — Windows `C:\Users\<you>\Documents`, macOS `~/Documents`, Linux `~/Documents` — resolved
  per-OS, never the program's working directory. No behavior change; the cross-platform intent is now stated in the code.

## [0.12.13] — 2026-11-18

### Changed
- **The "Recognizing sheet music" progress popup no longer blocks the rest of Reprise.** Recognition can take minutes, so
  the popup is now modeless instead of modal: while it is up you can click, move, and minimize the main Reprise window and
  keep working. The popup floats above the Reprise main window (and only the main window — it is not globally on top of
  other applications): it stays above the score so it is never lost behind it, follows normal window order (it goes behind
  when you switch to another app), and minimizes and restores together with Reprise. After "Done" the score behind it
  stays clickable. The dark header strip (the Reprise mark and the "Recognizing sheet music" title) is now a drag handle
  you can use to move the popup; the body controls (Details, the recognition log, the "Close this window after importing"
  checkbox, Cancel, and Close) stay fully clickable and are never a drag surface. The popup re-centers over the main
  window every time it opens and never remembers a dragged position. Everything else is unchanged: same look, same
  controls, the same auto-close on success, and Cancel.

## [0.12.12] — 2026-11-18

### Fixed
- **A slow import that eventually opens successfully is no longer wrongly reported as failed.** 0.12.3 added a graceful
  "could not produce a usable score" error for scans whose recognised MusicXML is too corrupt or incomplete to open, but
  it detected that failure with a fixed 8-second wall-clock timer — and a large multi-sheet score can take much longer
  than that to open (one Pastoral scan takes ~18 s, partly because the #711 pad-and-retry runs Audiveris twice). A fully
  successful but slow import could therefore trip the timer and be shown as a failure even as the score opened. Reprise
  now takes the real open result directly from MuseScore's open path instead of racing a clock: a declined open reports
  its error the instant it resolves, and a slow-but-valid open is simply one still in progress — it is never mis-flagged,
  however long it takes. A genuinely corrupt or unopenable scan still shows the same graceful error (never a silent
  "Done" and never a crash), and the 0.12.2 empty-recognition refusal is unchanged.

## [0.12.11] — 2026-11-18

### Fixed
- **TIFF scans are now padded with a white margin before recognition, just like every other image.** 0.12.10 added
  the Audiveris #711 edge-crash white-margin pad for PNG/JPG/BMP/GIF (and a retry pad for PDFs) but had to leave TIFF
  unpadded because the Qt kit shipped no TIFF plugin. With that plugin now present, TIFF gets the same protection:
  - **Single-page TIFF:** padded exactly like any other image (centered, unscaled, on a 100-pixel white border).
  - **Multi-page TIFF:** every page is decoded, each padded with the same border, and the pages are re-assembled into a
    single multi-page file that Audiveris reads — so all pages are recognized, in order, with the edge-crash fix applied
    to each. (The padded pages are carried in a PDF, because the Qt TIFF plugin cannot write a multi-page TIFF; the page
    content is unchanged, only a white border is added.)
  The oversized-scan guard now measures the padded TIFF size too, skipping the margin for any page already near the
  20-megapixel limit. And if anything about the TIFF pad is uncertain — a page cannot be decoded, the page count cannot
  be confirmed — Reprise falls back to feeding Audiveris the original TIFF, which it reads natively, so a multi-page TIFF
  import can never drop, reorder, or corrupt a page.

### Fixed
- **Scans whose top or bottom staff sits right at the page edge no longer crash recognition.** Audiveris has a known
  bug (#711) where a staff touching the image border trips an internal edge probe
  (`AreaUtil.verticalCore` → `ArrayIndexOutOfBoundsException`) and aborts the whole scan. The maintainer's workaround is
  to pad the image with a white margin, which Reprise now does automatically:
  - **Image scans (PNG/JPG/BMP/GIF):** before recognition, the image is composited, centered and unscaled, onto a
    slightly larger white canvas (a 100-pixel border on every side) and that padded copy is what Audiveris reads. The
    music content is untouched — only a white border is added — so recognition quality is unchanged.
  - **PDF scans:** the original PDF is tried first. Only if it crashes with the #711 signature does Reprise re-render
    the PDF to grayscale page images (matching Audiveris's own rasterization), add the same white margin, re-assemble a
    padded PDF, and re-run recognition once. Normal PDFs are completely unaffected.
  The fix keeps full scan resolution (the margin never lowers the DPI), and the oversized-scan guard now measures the
  padded size, automatically skipping the margin on a scan that is already near the 20-megapixel limit rather than
  rejecting it. (Multi-page TIFF padding is a separate follow-up.)

## [0.12.9] — 2026-11-18

### Fixed
- **Saving to a path with Windows backslash separators produced a `.mscz` that could not be reopened.** When a
  save target used `\` separators (as an MCP `save-at` argument could), the written archive's internal `.mscx`
  entry name and the `container.xml` rootfile became the whole drive-stripped path instead of a plain basename,
  and the two disagreed on separators — so the reader could not find the root `.mscx` and the file silently
  failed to reopen (also leaving a `*.mscz_saving` orphan). Reprise now normalizes separators at the save
  chokepoint (covering Save, Save As, Save at, and autosave) and at the MCP save-at/open entry points, so
  backslash paths round-trip correctly. (Note: the underlying cause is upstream — muse's
  `FileInfo::completeBaseName` splits on `/` only; flagged for an upstream fix.)

## [0.12.8] — 2026-11-18

### Removed
- **The "How would you like to save?" cloud/computer chooser is gone.** Reprise is a free, offline app with
  no cloud account, so the save-location chooser (and its "To the cloud (free)" / "On your computer" cards)
  no longer served a purpose. **Save**, **Save As**, and the first save of an imported score now go straight
  to a local file — the normal system **Save** dialog opens directly, with no extra screen in between.
- **The leftover "Save to cloud" command.** Its menu entry was already removed earlier; the inert command
  behind it (and its plumbing) is now deleted too.

### Changed
- **Save As on an imported scan now suggests the original scan's name in your Scores folder.** An imported
  score is opened from a temporary working file, so Save As previously defaulted to that temp folder and
  offered an awkward internal name (ending in `.reprise-stripped`). It now suggests **`<original scan
  name>.mscz`** in your **Scores** folder instead. (This only changes the suggested path in the Save dialog;
  nothing about the score's saved/unsaved state or autosave changes.)

### Added
- **The recognition error log is now selectable and has a "Copy" button.** When Audiveris cannot recognize a
  scan, the error popup's log text can be selected with the mouse, and a new **Copy** button copies the whole
  error message plus the recognition log to the clipboard in one click — ready to paste when asking for help.

## [0.12.7] — 2026-11-18

### Fixed
- **The import progress popup could crash (SIGSEGV) when it auto-closed after a successful import.** With
  "Close this window after importing" enabled, the popup closed itself (`root.hide()`) ~1.4 s after the
  recognized score opened — but at that moment the project-open was often still rebuilding the notation
  view and its docks, churning the interactive window stack. The popup's self-close then raced that churn
  and, intermittently, the popup's close was delivered twice to the framework, tripping an internal
  assertion (`Interactive::onClose`, `objectId.isValid()`) and crashing the app with a SIGSEGV. The
  auto-close is now performed by the application-level import controller, which outlives the popup: it
  closes the popup's own window only while it is still on the interactive stack (so the close is never
  double-delivered) and then waits for the window to be fully torn down, draining any racing teardown —
  the same settle-on-close technique used for the intake-dialog fix. Both settings still behave as before
  (auto-close on, or the user closing the window manually), and the score opens correctly either way.

## [0.12.6] — 2026-11-18

### Changed
- **Imported scans are now re-engraved with MuseScore's own layout.** Audiveris bakes the *scan's*
  geometry into its MusicXML — per-measure widths, system and page breaks, absolute pixel positions,
  and page/system/staff layout blocks — which MuseScore faithfully reproduced, so a recognized score
  mirrored the paper original (stretched, sparse bars such as a lone over-wide measure on its own
  line, and uneven scan-mirrored spacing). Reprise now post-processes the recognized MusicXML before
  it opens, stripping that geometry (plus slur bezier control points and per-measure widths) so
  MuseScore engraves a clean, evenly spaced layout of its own. Applied to every import; all notes,
  rests, lyrics, dynamics, slurs, text, and metadata are preserved exactly.

### Fixed
- **The title block no longer doubles or overlaps on imported scans.** Audiveris emits the title,
  subtitle, composer, and arranger as *scan-positioned* credits, several of which landed in the same
  title-frame slot and overprinted each other (e.g. "Organ Transcription" over "from the Nutcracker
  Suite", and the arranger over the composer). Reprise now de-duplicates the scan credits into one
  clean text per slot, promotes the real title into the score's Title property, and drops stray scan
  artifacts (page numbers, stray marks, organ-manual registration labels), leaving a single tidy
  title block.

## [0.12.5] — 2026-11-17

### Fixed
- **The intake dialog could still show "multiple" instead of the real page count for edited, re-saved
  PDFs**: the page counter was a no-dependency byte-scan of the page-tree root's `/Count`, which cannot
  read PDF-1.5+ files whose cross-reference table and objects are stored in **compressed streams** — the
  common shape of a PDF that has been opened, edited, and saved again (e.g. a score synced through a
  cloud drive). For those files the scan bailed out and the dialog fell back to showing the page range,
  so a ten-page score read as **"multiple"** rather than **10**. Reprise now reads the page count with
  **Qt PDF (`QPdfDocument`)**, which is authoritative for **every** PDF, including the compressed
  variety; the byte-scan is kept as a fallback for the rare case Qt PDF cannot open a file. The safe
  contract is unchanged (a confident single page hides the range; any remaining uncertainty shows the
  range so pages are never dropped), and the TIFF multi-frame path is untouched (Qt PDF handles PDFs
  only; images still use the image readers).

## [0.12.4] — 2026-11-17

### Fixed
- **The intake dialog could show the wrong page count for some PDFs**: the page counter scanned the
  file for `/Type /Page` objects and counted every one it found. A PDF saved with incremental updates
  (e.g. an Acrobat-revised file synced through OneDrive) can leave stale, duplicate page objects
  behind, so that scan over-counted — one such four-page score reported **8** pages, which then
  mislabelled the page-range field. Reprise now reads the authoritative page count from the page-tree
  root's `/Count`, resolved through the document's **current** revision (its last trailer → `/Root` →
  `/Pages`), so incremental updates no longer inflate the number. The safe fallback is unchanged: if
  the count cannot be determined with certainty, the page range is shown so pages are never dropped,
  and the TIFF multi-frame path is untouched.

## [0.12.3] — 2026-11-17

### Fixed
- **An import whose recognised score is too corrupt or incomplete to open now shows a clear error
  instead of a silent "Done"**: some scans recognise a valid part structure yet produce data-corrupt
  MusicXML (measures with wrong total durations), which MuseScore's reader then declines to open.
  Post-0.12.2 that no longer crashed, but the progress popup still flipped to **Done** while no score
  appeared and nothing told the user why. Reprise now treats the score as finished only once it
  actually opens: it waits for the open to resolve and, if no score ever becomes current, surfaces a
  graceful error — "Reprise could not produce a usable score from this scan" — in the progress popup
  and via `reprise.get-import-errors`. This complements the 0.12.2 zero-part guard (empty recognition)
  by catching **any** reason the recognised score fails to open, and never false-flags a valid open.

## [0.12.2] — 2026-11-17

### Fixed
- **Importing a scan that recognises no visible parts no longer crashes**: some scans (e.g. a
  multi-stave choral score where whole staves rest for long stretches) made Audiveris emit
  per-measure "hidden empty staff" markers, which switch MuseScore's **hide empty staves** style on
  during import. On layout a system could then end up with **zero visible parts**, and the engraving
  instrument-name positioner indexed an empty list — a hard crash (SIGSEGV) in a release build.
  Reprise now guards that layout path (an empty group/part is skipped instead of dereferenced), and
  additionally refuses a genuinely empty recognition (zero recognised parts) gracefully with a clear
  message — surfaced in the progress popup and via `reprise.get-import-errors` — instead of opening a
  broken score.

## [0.12.1] — 2026-11-15

### Changed
- **Language lists now put English first**: the Preferences **Installed languages** list and
  **Default language** dropdown, and the intake dialog's **Text language** dropdown, now list
  **English** first (the built-in baseline) with every other language alphabetized by its friendly
  display name below it; the **Add a language** picker is likewise alphabetized by display name.
  Previously the lists sorted purely alphabetically, so English fell between German and French.

### Removed
- **The "?" help icons on the Import Scan Options panel**: the faint question-mark glyphs (and their
  hover tooltips) next to **Recognize text & lyrics** and **Lyrics appear above the staff
  (uncommon)** are gone — the labels stand on their own.

## [0.12.0] — 2026-11-15

### Added
- **Language-pack management in Preferences**: the Reprise Preferences page gains a **Text
  recognition** section that manages the OCR language packs Reprise ships and reads. Pick the
  **Default language** used when importing a scan; see the **Installed languages** (each with an
  **Update** button, and a **Remove** button except for the built-in English baseline and the
  current default); and **Add a language** from a curated set (German, French, Italian, Spanish,
  Latin, Portuguese, Dutch, Russian, Polish). Each add/update downloads the pack on demand from the
  Tesseract project's main `tessdata` repository (the legacy-capable combined model Reprise's OCR
  needs), installing it to Reprise's own `tessdata` folder where Audiveris reads it. Downloads are
  explicit and user-initiated only — English works fully offline out of the box, with no
  background fetch or phone-home. The intake dialog's language dropdown now defaults to the
  configured default language.
- **Agent-facing MCP helpers** `reprise.list-languages`, `reprise.add-language`, and
  `reprise.remove-language` (sharing the exact install/remove/enumerate code path as the
  Preferences buttons), plus `reprise.capture-preferences` to grab the Preferences page headlessly.

### Removed
- **The standalone Tesseract path setting** (and its Detect button and auto-detection) from
  Preferences. The Tesseract OCR engine is bundled inside Audiveris, and Reprise ships and manages
  the training data itself — so there was never a separate Tesseract program to point at. The
  shipped `tessdata` folder beside the executable is now the sole OCR data source.

## [0.11.0] — 2026-11-14

### Added
- **Intake "Options" panel to configure recognition**: the Import Scan dialog gains a collapsed
  **▸ Options** disclosure (default collapsed, present for both a single image and a PDF) that
  reveals a master **Recognize text & lyrics** toggle with indented sub-options — a **Text
  language** dropdown (populated from the Tesseract language packs installed in Reprise's own
  `tessdata` folder, shown as friendly names; `osd` is excluded as it is not a text language), an
  **Also detect chord symbols** toggle, and a **Lyrics appear above the staff (uncommon)** toggle.
  The sub-options grey out when the master is off. These are wired to Audiveris per-import: turning
  the master off skips the OCR step entirely for a faster notes-only import; the others pass the
  matching Audiveris recognition switches. Defaults mirror Audiveris's own (text on, English, chords
  off, lyrics below), so the default import is unchanged and still recovers the full lyric set.
- **Recognition options on the headless `reprise.import-pdf` tool**: new optional `recognizeText`
  (bool, default true), `language` (string, default `eng`), `chordSymbols` (bool, default false),
  and `lyricsAboveStaff` (bool, default false) arguments feed the same per-import Audiveris
  recognition switches as the GUI panel, so an import can be driven and verified headlessly.

## [0.10.0] — 2026-11-14

### Added
- **Automatic text & lyric OCR — titles, lyrics, and tempo markings are now recognized**: Reprise
  ships its own Tesseract **legacy+LSTM** training data (`eng` + `osd`) beside the executable and
  points Audiveris at it (`TESSDATA_PREFIX`, resolved at runtime from the running exe's own
  `tessdata` folder). Audiveris performs its text recognition (its TEXTS step) by initializing
  Tesseract in **legacy** mode, which the system "fast" LSTM-only `eng.traineddata` cannot satisfy —
  so without this, every OCR run failed silently (`No OCR'd lines`) and no lyrics, titles, or tempo
  text ever reached the score. With the combined legacy data shipped in-tree, OCR works out of the
  box and self-contained, independent of any system Tesseract install. On a Foster vocal score this
  recovers ~195 lyric syllables plus the title and composer.

## [0.9.9] — 2026-11-14

### Fixed
- **Import Scan dialog could crash (SIGSEGV) when closed and reopened before the close fully
  settled**: closing the intake dialog and opening it again while the first close was still in
  flight tripped `Interactive::onClose`'s `objectId.isValid()` assert, because the reopen parented
  onto the still-closing dialog window. The dev `reprise.capture-import-dialog` tool triggered it on
  repeated calls in one app session (the second call crashed). The dialog now sequences the reopen
  after the close completes — it pumps the event loop until the prior dialog is fully off the
  interactive stack (its objectId invalidated) before opening again — so back-to-back captures, and
  a fast user cancel → reopen of the real Import Scan dialog, no longer race.

## [0.9.8] — 2026-11-14

### Changed
- **Import Scan intake dialog trimmed of redundant captions**: the single-image state no longer
  shows the separator rule or the *"Quality tiers apply to PDF imports; images are recognized at
  their native resolution."* caption — a single image now shows only File / Pages / Resolution
  above the buttons. The PDF state drops its redundant bottom *"Matched to your scan — this PDF is
  about N dpi."* "why" caption; the blue **Matched to your scan** badge beside the Standard tier
  and the header separator are kept.

### Removed
- The single-image quality-tier explanation caption and its separator rule, and the PDF
  matched-resolution "why" caption, from the Import Scan dialog.

## [0.9.7] — 2026-11-14

### Fixed
- **Import Scan images now show their true embedded DPI, or `~300 dpi, assumed`, never Qt's
  back-filled 96**: the Resolution line's DPI is now decided by parsing the scan file's own bytes
  for real resolution metadata (PNG **pHYs** chunk, JPEG **JFIF/EXIF** density, TIFF **IFD**
  resolution tags, BMP **biXPelsPerMeter**; GIF has none) instead of trusting
  `QImage::dotsPerMeterX()`, which silently reports 96 dpi for a PNG that carries no `pHYs` chunk.
  When real metadata is present the line shows the file's true value (**(~N dpi)**, not snapped to
  a tier); when it is truly absent the line now reads **(~300 dpi, assumed)** for every image type
  — so a no-`pHYs` PNG that previously read a bogus **(~96 dpi)** now correctly reads
  **(~300 dpi, assumed)**. The PDF rasterization-tier wording (**(…, default)**) is unchanged — it
  means a real applied setting, not an informational guess.

## [0.9.6] — 2026-11-13

### Fixed
- **TIFF scans now show a DPI on the Import Scan Resolution line**: a PNG/JPG showed its
  resolution (e.g. **(~300 dpi)**) but a TIFF showed only pixel dimensions, because this build's
  Qt ships no TIFF plugin and the in-house TIFF reader did not parse the resolution tags. The
  reader now reads the TIFF IFD resolution tags (XResolution/YResolution/ResolutionUnit, honoring
  the file's byte order and converting cm → inch) from the reported (largest) frame.

### Changed
- **The Resolution line always shows a DPI, for every image type**: when a scan carries no
  resolution metadata (no PNG/JPG density, or a TIFF with ResolutionUnit = none / absent tags) the
  line now shows the default, clearly labelled — **(~300 dpi, default)** — instead of omitting it,
  so PNG / JPG / TIFF / BMP / GIF all read consistently (DPI is informational for images, which
  Audiveris recognizes at their native pixel resolution).
- **Escape now cancels the Import Scan dialog**: pressing Escape does exactly what clicking Cancel
  does (dismiss with no import), including when focus is in the Pages field (where the text input
  previously swallowed the key).

## [0.9.5] — 2026-11-13

### Fixed
- **Import Scan dialog "why" caption is now legible**: the PDF matched-resolution caption
  (and its "No scan resolution detected" sibling) was the last text in the dialog still drawn
  in a secondary font color that rendered nearly invisible in this theme. It now uses the
  primary font color, so every line in the Import Scan dialog reads clearly in both light and
  dark themes.

## [0.9.4] — 2026-11-13

### Fixed
- **Import Scan dialog header is now legible**: the read-only header (file name, page count,
  and — for images — native resolution) and the single-image note were drawn in a secondary
  font color that rendered nearly invisible in this theme. They now use the primary font color,
  so they read clearly in both light and dark themes; the read-only signal still comes from the
  layout (no input control + the separator).

### Added
- **Dev capture of the import dialog**: a new `reprise.capture-import-dialog` MCP/API tool opens
  the Import-Scan intake dialog for a given scan (PDF or image) and grabs it to a PNG, so the
  modal intake dialog — otherwise unreachable headlessly — can be verified without a live picker.

## [0.9.3] — 2026-11-13

### Changed
- **Import Scan dialog redesigned with a read-only header**: every import now shows a muted
  header with the file name, the page count, and — for images — the native resolution
  (e.g. **2581 x 3495 px (native)**, with a **(~300 dpi)** suffix only when the image file
  actually carries resolution metadata). The settable controls sit below it: a PDF keeps the
  recognition-quality tier (with a caption naming the detected dpi that drove the match) and
  the page range; a single-page image shows no settable control, just a one-line note; a
  multi-page TIFF keeps the page range.

### Fixed
- **Resolution line restored on multi-page TIFF**: the native resolution now appears for all
  images in the header, including multi-frame TIFFs (previously only single images showed it).

## [0.9.2] — 2026-11-13

### Fixed
- **Oversized-image pre-flight now covers TIFF files**: a too-large TIFF was silently
  bypassing the 20-megapixel guard because this build's Qt ships no TIFF image plugin, so
  `QImageReader` reported it as 0×0 and the check passed. The pre-flight now reads TIFF
  dimensions with the in-house TIFF reader (the largest frame, since Audiveris caps
  resolution per sheet) and blocks an oversized TIFF up front, matching the other images.

## [0.9.1] — 2026-11-13

### Fixed
- **Multi-page TIFF page selection**: the intake dialog now shows the page range for a
  multi-page (multi-frame) TIFF. The page count is read by an in-house walk of the TIFF
  frame directories, because this build's Qt ships no TIFF image plugin — so `QImageReader`
  could not read a TIFF at all and the field was wrongly hidden.

### Added
- **Single-image intake shows the scan's native resolution**: for a single image, the
  quality tier (which does not apply to an image) is replaced by a read-only line reading
  e.g. **Scan: 2581 x 3495 px (native resolution)**.

### Changed
- **Page range hidden for single-page PDFs too** (consistent with single images), with a
  safe-fallback to **shown** whenever the page count is uncertain (a compressed
  object-stream PDF, or any ambiguity) so pages are never silently dropped.

## [0.9.0] — 2026-11-13

### Added
- **Import image files (PNG / JPG / JPEG / TIFF / BMP / GIF) alongside PDF** via Open, New,
  and the MCP `reprise.import-pdf` tool — the same Audiveris recognition path now accepts a
  plain scan image, not just a PDF.
- **Multi-page TIFF page selection**: a multi-frame TIFF is treated as multiple sheets, and the
  page-range field appears for it just as it does for a PDF (single-page images skip it).
- **Oversized-image pre-flight**: an image whose pixel count exceeds the recognizer's limit
  (20 megapixels) is now blocked up front with a clear message, in both the dialog and the MCP
  tool, instead of failing mid-recognition with a raw Audiveris exit code.

### Changed
- **"Import PDF" renamed to "Import Scan"** throughout the intake flow.
- **The recognition-quality tier and the page-range field are hidden for single-image inputs**
  (an image has no PDF resolution to pick and is a single sheet).

## [0.8.0] — 2026-11-13

### Added
- Dev MCP tool `reprise.capture-screenshot` (target=window | score) that captures the GUI/rendered score to a PNG and returns its path.

### Changed
- **Recognition-quality tier labels now show the dpi** — **Faster (200 dpi)** / **Standard (300 dpi)** / **Best (400 dpi)**; the descriptions after each label and all behavior are unchanged.
- **Online/cloud module compiled out — Reprise is now an offline-only binary**: the umbrella
  `MUSE_MODULE_CLOUD` is OFF (the muse framework's cloud module is replaced by a stub), Qt
  NetworkAuth is no longer linked, and the account / cloud-scores / save-to-cloud surfaces are
  gone or inert.
- **Synced with upstream MuseScore `main`** (2026-11-13 merge).

### Fixed
- **Agent/headless-launched instances now self-clean their session** on exit, so the user no
  longer gets a spurious "restore previous session?" prompt on the next normal launch.

## [0.7.0] — 2026-11-12

### Added
- **PDF import "Recognition quality" selector** (**Faster** / **Standard** / **Best**)
  that auto-detects the PDF's native resolution and pre-selects the matching tier, showing
  a **"Matched to your PDF"** badge when a real embedded-image resolution is detected (and
  falling back to **Standard** otherwise). The MCP `reprise.import-pdf` shares the same
  auto-detect when no dpi is given.

### Changed
- **Import-PDF intake dialog recognition control reworked**: the free-form DPI input box
  (and its 200–400 range validation) is replaced by the Recognition-quality selector above,
  and all DPI jargon is removed from that UI.

## [0.6.0] — 2026-11-12

### Changed
- **Top menu bar stripped down for Reprise**, continuing the 0.4.0 GUI-strip theme:
  the composition/engraving entries irrelevant to the scan-and-correct workflow are
  gone. **File** loses **Save selection** and **Open parts**, and the **"Save other"**
  submenu is flattened to a direct **Save a copy**. **Add ▸ Text** drops the
  **chord symbol**, **Roman numeral**, **Nashville number**, **figured bass**, and
  **instrument change** items. The **Help** web and update items are kept visible but
  grayed out (disabled).
- **Scans page default view is now List instead of Grid.**

### Removed
- **View menu**: removed the **Instruments** / **Braille** / **Percussion** panel
  toggles and the **Workspaces** entry.
- **Add menu**: removed the **Chords & fretboard diagrams** submenu.
- **Tools menu**: removed **Explode**, **Implode**, **Realize chord symbols**,
  **Fill with slashes**, and **Toggle rhythmic slash notation**.

### Added
- **Build-type chooser** (Release default / Debug / RelWithDebInfo) in the helper
  build scripts.

### Fixed
- **Notation MCP query structs decoupled from upstream's renamed field-declaration
  macro**, fixing a build break after an upstream sync.
- **+Update now builds before pushing** `reprise-main` (+Build propagates the failure
  exit code), so a broken tree is no longer pushed.

## [0.5.0] — 2026-11-12

### Added
- **Agent-testable MCP control surface**: Reprise's built-in MCP server now exposes a
  focused, agent-facing toolset so the Import-PDF pipeline can be driven and verified
  headlessly (no GUI clicks).
  - **Six read-only state queries**: `project.get-state` (whether a scan is open, its
    name/path, unsaved state), `score.get-counts` (measure / part / instrument / staff /
    page counts), `score.get-health` (corrupt and irregular measures), `notation.get-editstate`
    (whether editing is available), and `reprise.get-import-progress` / `reprise.get-import-errors`
    (live Import-PDF / OMR progress and errors).
  - **Headlessly-drivable Import PDF**: `reprise.import-pdf` accepts optional `path` / `pages`
    / `dpi` arguments, so an import can be started directly, skipping the file picker and
    options dialog.
- **Separate Release PDB** carried forward from 0.4.0 lets these be developed and crash-debugged
  with full symbols.

### Changed
- **Curated MCP toolset**: the MCP tool list is trimmed to the agent-facing set (the six
  queries above + `reprise.import-pdf` + the core `project.open` / `close` / `save` /
  `save-as` / `export`). Every other command has only its **MCP** availability bit cleared —
  the plugin API, menus, keyboard shortcuts, and all in-app behaviour are untouched.

## [0.4.0] — 2026-11-11

### Changed
- **Home/shell stripped down for Reprise**: the sidebar is trimmed (removed
  **MuseSounds** and **My accounts**), **"Scores"** is renamed to **"Scans"**, and
  **"New"** / **"New Scan"** are rewired to the **Import PDF** flow. Removed the
  welcome promos, and applied a targeted user-facing **"Score" → "Scan"** rename
  across the shell. The **Learn** page is now a **"Coming soon"** stub.
- **Top ribbon "Score" tab renamed to "Edit"**, and disabled/grayed until a scan is
  open — Reprise is edit-only.
- **Separate PDB for Release builds** (`/Z7`): Release crashes can now be symbolized
  without bloating the shipped binary.

### Removed
- **Publish tab and all cloud/online UI**: the Publish tab and the remaining
  cloud/online surfaces (and their promos) are gone — Reprise is fully offline.

## [0.3.0] — 2026-11-11

### Added
- **Auto-detect OMR paths on first Preferences open**: if the Audiveris or Tesseract path has
  never been set, the Reprise page detects it on open and saves it so it stays; if the program
  is not installed the field reads "Not detected" instead of being blank.
- **Reprise Preferences page**: a new **Reprise** section in Edit > Preferences (placed
  after Import) collecting the recognition settings in one place — the **Audiveris** and
  **Tesseract** program paths (each with a **Detect** button that finds the installed
  program and fills the field), the **scan resolution** (200–400 dpi), and the **"close
  the progress window after a successful import"** toggle.
- **Audiveris/Tesseract auto-detection** matching the original Reprise search order: the
  PATH first, then the standard install folders under Program Files / Program Files (x86) /
  ProgramW6432 / LocalAppData for Audiveris, and `…\Tesseract-OCR\tesseract.exe` for
  Tesseract. A path you set by hand always overrides detection.
- **Tesseract path drives OCR**: when a Tesseract program path is set, `TESSDATA_PREFIX`
  for Audiveris' OCR is derived from it (its sibling `tessdata` folder); otherwise the
  previous automatic detection next to Audiveris is used.

### Changed
- **Detect status is now transient**: the green **"Found: &lt;path&gt;"** confirmation fades
  out after 2 seconds and its status row then auto-collapses, so no empty gap is left behind.
  The detected path itself stays in the field — only the dynamic status line fades.
- **"Not detected" status stays persistent**: when a program is not found the "Not detected"
  status remains visible and does not fade, so the row is never ambiguously blank.

## [0.2.0] — 2026-11-11

### Added
- **Recognition progress popup**: Import PDF now runs Audiveris asynchronously and
  shows a branded progress window — a navy header (Reprise mark + wordmark + title,
  with a gold check badge once finished) over a cream card. It shows the file, page
  range and dpi; a live current-stage line ("Analyzing page X of N — detecting
  staves…"); a gold progress bar on a tan track with a "Page X of N" / percent
  caption; a **Details** expander that reveals the live Audiveris recognition log;
  and a **Cancel** button (gold) that stops recognition and aborts the import. On
  success the step line becomes "Done — recognized M measures across N pages.", the
  score opens, and a navy **Close** button appears; on failure the window stays up
  with the Audiveris error and a tail of its output instead of vanishing.
- **"Close this window after importing"** option in the popup (remembered
  between runs, **off by default**): when checked, the window closes itself
  automatically once the score has opened.
- **Audiveris output in the log file** (internal diagnostics): the recognition
  command line, every stdout/stderr line and the exit code are now also written to
  the Reprise log file, tagged `[audiveris]`, so failed imports can be diagnosed later.

### Fixed
- **Progress popup started at "page 2 of 2" with a full bar on a multi-page PDF with a
  page range**: Audiveris prints `Book reaching PAGE on sheets:[#1#2]` before any sheet
  starts, and the sheet parser read its trailing `#2]` as the current sheet. The current
  sheet is now read only from the leading `[<book>#N]` log tag. The popup also resets all
  per-import state when a run begins.
- **Recognition popup header mark**: the header now shows the full cream-R +
  gold-blade + two-notes mark (the transparent `titlebar-mark` glyph) at the 52px
  size of the approved mockup, instead of the small app badge (a navy rounded square
  whose inner glyph read tiny against the navy header).
- **Progress total / backwards bar on some PDFs**: the sheet total is now fixed up
  front from a reliable source — the requested page count when a range was given,
  otherwise the book's one-time "N sheets" line, locked so a later stray "N sheet(s)"
  line can no longer clobber it down to 1. The current sheet is clamped to the total
  (no more "page 3 of 1") and both the bar and the "page X" caption are monotonic, so
  progress never regresses.
- **Import PDF crash on launch**: the recognition popup's view-model
  (`ImportProgressModel`) resolved its IoC context inside its constructor, but a
  QML-instantiated object has no `QQmlContext` yet during construction — the
  injected `IProjectSession` came back null and the app crashed (SIGSEGV) the moment
  an import began. The context-dependent setup now runs from `load()` (driven by the
  popup's `Component.onCompleted`), matching the other MuseScore QML dialog models.

## [0.1.0] — 2026-11-10

Initial pre-release. Reprise is established as a fork of
[MuseScore Studio](https://github.com/musescore/MuseScore) — rebranded and slimmed —
with the first slice of the PDF scan-and-correct workflow.

### Added
- **Import PDF** (*File ▸ Import PDF*): runs [Audiveris](https://github.com/Audiveris/audiveris)
  optical music recognition on a PDF and opens the recognized score via MuseScore's
  native MusicXML import.
- **Intake dialog**: choose a page range (`all`, `1-5`, `1,3,8`) and a scan
  resolution (200–400 dpi, default 300) before recognition.
- **Last-folder memory**: the Import-PDF picker reopens at the folder you last
  imported from, independent of MuseScore's Open dialog.
- Reprise branding throughout (name, app icon, splash, About) and version `0.1.0`.

### Changed
- Forked from MuseScore Studio; **disabled the auto-update check and all telemetry /
  phone-home endpoints**.
- Replaced the cloud "Convert file…" menu item with the local Audiveris Import-PDF
  flow (Reprise has a single, offline OMR path).
- Slimmed the build: excluded debug DLLs and non-English locales and disabled
  unused modules (import/export formats, cloud/learn/tours/etc.) while keeping the
  editor, playback, and MusicXML core.

### Temporary
- Every imported part currently defaults to **Grand Piano**, overriding the
  instruments OMR guesses — a deliberate stopgap until instrument selection is
  added to the import flow.

[Unreleased]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.12]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.9]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.8]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.6]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.5]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.4]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.3]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.2]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.1]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.12.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.11.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.10.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.9]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.8]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.7]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.6]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.5]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.4]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.3]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.2]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.1]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.9.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.8.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.7.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.6.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.5.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.4.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.3.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.2.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
[0.1.0]: https://github.com/Amadeus-/Reprise/tree/reprise-main
