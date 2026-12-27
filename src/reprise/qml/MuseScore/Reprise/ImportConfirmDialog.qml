/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import Muse.Ui
import Muse.UiComponents

import MuseScore.Reprise

//! NOTE: Reprise's 0.19.0 "Confirm the basics" post-import dialog. Opened by ImportPdfController::showImportConfirm AFTER
//! EVERY successful import (clean or not) -- it REPLACES the clean-import auto-close and the old "Import finished" notice.
//! Branded chrome (navy header with the Reprise mark + REPRISE wordmark + a GOLD accent band + gold success badge, over a
//! cream card). Editable COMMON/UNCOMMON/RARE tabs of the detected basics (Title/Composer/Subtitle/credits + time/key/tempo/
//! pickup), filled by ImportConfirmModel from the just-opened score; Save and Continue applies them + persists the record.
StyledDialogView {
    id: root

    objectName: "ImportConfirmDialog"

    //! Brand palette. Fixed LIGHT card independent of the app theme; the accent is GOLD.
    readonly property color brandNavy: "#23264A"
    readonly property color brandNavyDeep: "#191C38"
    readonly property color brandGold: "#C9A24B"
    readonly property color brandGoldLight: "#DCB95F"
    readonly property color brandCream: "#EFE7D6"
    readonly property color cardBody: "#FBF9F3"
    readonly property color cardFooter: "#F3EFE2"
    readonly property color cardStroke: "#E4DCC8"
    readonly property color inkStep: "#2A2E3F"
    readonly property color inkMuted: "#8A8370"
    //! Conditional skipped-pages banner tint + an inactive-tab pill fill.
    readonly property color bannerBg: "#FBF1DA"
    readonly property color bannerStroke: "#E4CE93"
    readonly property color tabInactive: "#E9E2D0"

    //! Set from the opening UriQuery param by the dev capture-confirm-dialog tool so a capture can render any tab click-free.
    //! The normal import flow opens with no param -> 0 (Basic Settings).
    property int initialTab: 0

    //! The active tab: 0 = Basic Settings, 1 = Uncommon Settings, 2 = Instrument Names. Seeded from initialTab; a pill click
    //! reassigns it (breaks the bind). Mirrored two-way with confirmModel.currentTab so the dev reprise.confirm-set-field tool
    //! can switch tabs on a LIVE dialog (model -> display via the Connections below) and confirm-get-state can read it
    //! (display -> model via onCurrentTabChanged).
    property int currentTab: root.initialTab

    onCurrentTabChanged: {
        if (confirmModel.currentTab !== root.currentTab) {
            confirmModel.currentTab = root.currentTab
        }

        //! 0.21.13: the active tab's content height changes (Instrument Names is tallest) -> recompute the position-aware clamp
        //! AFTER the layout settles (callLater) so switching to a taller tab re-clamps + scrolls (and nudges up when low) rather
        //! than overflowing the footer off-screen.
        Qt.callLater(root.reclampToScreen)
    }

    contentWidth: 520

    //! 0.21.10/0.21.13/0.21.14/0.21.16 FLOATING-SURFACE CHROME: a transparent gutter for the shared RepriseDialogSurface's drop
    //! shadow (the window grows by 2*margins each dimension); the base background is neutralized below so the gutter is see-through.
    //! 0.21.17 #2 TIGHTENED the gutter 6 -> 4 to match the now-lightened directional shadow (blur 1.3 / offset.y 2 reaches ~3px
    //! below, ~1.3px to the sides, ~0 above) so the window no longer carries the empty border the old heavier shadow needed.
    margins: 4

    //! Neutralize the muse base dialog background so ONLY the RepriseDialogSurface card paints (transparent fill + no border),
    //! leaving the margins gutter see-through for the shadow. (StyledDialogView exposes `background` as contentBackground.)
    Binding { target: root.background; property: "color"; value: "transparent" }
    Binding { target: root.background; property: "border.width"; value: 0 }

    //! 0.21.10/0.21.13 HEIGHT CLAMP + INTERNAL SCROLL (now POSITION-AWARE). A long instrument list (or many skipped-page
    //! notices) could overflow, and the 0.21.10 clamp fit the DISPLAY height but ignored WHERE the window sits -- switching to
    //! the taller Instrument Names tab while the window sat low pushed the Save/Cancel footer off the bottom (user-reported).
    //! 0.21.13 makes the cap POSITION-AWARE: the effective max = (work-area bottom - window top - a gap), recomputed on open and
    //! on every tab switch (reclampToScreen); the StyledFlickable scrolls any overflow with the header + footer pinned. If the
    //! window sits so low that even a minimum height won't fit, the window is NUDGED UP so the whole dialog (footer included)
    //! lands in the work area. REAL-GUI behaviour: in --test the window is force-parked offscreen (reprisetestmode), so
    //! reclampToScreen BAILS in test mode -- it falls back to the display-height-only cap and NEVER repositions (the offscreen
    //! y pin below owns the position), and the tall-tab capture still renders + scrolls. REPRISE DIVERGENCE (src\reprise).
    readonly property real kHeaderHeight: 60
    readonly property real kFooterHeight: footerRow.implicitHeight + 28
    readonly property real kBodyPadding: 30   // 16 top + 14 bottom (matches the former body column margins)
    readonly property real bodyContentHeight: bodyColumn.implicitHeight + root.kBodyPadding
    readonly property real naturalContentHeight: root.kHeaderHeight + root.bodyContentHeight + root.kFooterHeight

    //! The minimum the dialog may shrink to before it must scroll, and the gap kept clear of the work-area edges.
    readonly property real kMinContentHeight: 360
    readonly property real kScreenGap: 24

    //! Imperative clamp result (NOT a live binding on window.y, to avoid a resize<->reposition loop): reclampToScreen() writes
    //! it on open + tab switch. Initial value = the display-height-only cap so the first (short) tab centres normally pre-open.
    property real effectiveMaxContent: Math.max(root.kMinContentHeight, Screen.desktopAvailableHeight - 2 * root.margins - 40)
    contentHeight: Math.min(root.naturalContentHeight, root.effectiveMaxContent)

    //! Re-entrancy guard: the nudge writes window.y, which emits yChanged -- this keeps a stray re-entry from recomputing mid-flight.
    property bool _reclamping: false

    //! Position-aware height clamp + low-window nudge. Gated to the real (shown) window: in --test the window is pinned offscreen,
    //! so keep the display-height-only cap and NEVER move it (the x/y pin below owns the position); the tall-tab capture then still
    //! clamps + scrolls. Called from onOpened (after WindowView::showView has centred the window, so window.y is real) and from
    //! onCurrentTabChanged (the content height changes between tabs -- Instrument Names is the tallest).
    function reclampToScreen() {
        if (root._reclamping) {
            return
        }

        if (repriseTest.active || !root.window) {
            root.effectiveMaxContent = Math.max(root.kMinContentHeight, Screen.desktopAvailableHeight - 2 * root.margins - 40)
            return
        }

        root._reclamping = true

        var gutter = 2 * root.margins
        var workTop = Screen.virtualY
        var workBottom = Screen.virtualY + Screen.desktopAvailableHeight

        //! Tallest a window may be on this screen's work area, and the content that fits inside it.
        var maxWindowH = (workBottom - workTop) - 2 * root.kScreenGap
        var maxContentByScreen = Math.max(root.kMinContentHeight, maxWindowH - gutter)

        //! What the content wants (capped to the screen's absolute max), and the window height that implies.
        var wantContent = Math.min(root.naturalContentHeight, maxContentByScreen)
        var wantWindowH = wantContent + gutter

        //! If the window sits too low for that to fit below its current top, nudge it up so the footer lands on-screen.
        var top = root.window.y
        if (top + wantWindowH > workBottom - root.kScreenGap) {
            var newTop = workBottom - root.kScreenGap - wantWindowH
            if (newTop < workTop + root.kScreenGap) {
                newTop = workTop + root.kScreenGap
            }
            root.window.y = newTop
            top = newTop
        }

        //! Position-aware cap from the (possibly nudged) top -> the StyledFlickable scrolls anything beyond it.
        var availBelow = (workBottom - root.kScreenGap) - top - gutter
        root.effectiveMaxContent = Math.max(root.kMinContentHeight, availBelow)

        root._reclamping = false
    }

    //! 0.22.6 POSITION MEMORY (RESTORE). Reopen the window where the user last dragged it. Called from onOpened AFTER
    //! WindowView::showView has centred the window (so window.x/y are real) and BEFORE reclampToScreen, so the position-aware
    //! height clamp then recomputes from the RESTORED top. No-ops when: in --test (the window is pinned offscreen and that pin
    //! owns the position), the window is not yet up, or nothing has been stored yet (first-ever run -> stay centred). A stale
    //! value (e.g. from a now-disconnected monitor) is CLAMPED to the current screen's available work area so the whole window
    //! always lands on-screen. REAL-GUI note: the final on-screen placement is window-manager behaviour, unfaithful headless.
    //! REPRISE DIVERGENCE (src\reprise).
    function restoreSavedPosition() {
        if (repriseTest.active || !root.window) {
            return
        }

        if (!confirmModel.hasSavedConfirmPosition()) {
            return
        }

        var winW = root.window.width
        var winH = root.window.height

        var availLeft = Screen.virtualX
        var availTop = Screen.virtualY
        var availRight = Screen.virtualX + Screen.desktopAvailableWidth
        var availBottom = Screen.virtualY + Screen.desktopAvailableHeight

        var x = confirmModel.savedConfirmX()
        var y = confirmModel.savedConfirmY()

        //! Keep the whole window inside the work area: never past the right/bottom edge, never above/left of its origin.
        x = Math.max(availLeft, Math.min(x, availRight - winW))
        y = Math.max(availTop, Math.min(y, availBottom - winH))

        root.window.x = x
        root.window.y = y

        confirmModel.logConfirmRestored(x, y)
    }

    //! 0.22.6 POSITION MEMORY (SAVE). Remember where the window sits now. Called ONLY on drag-RELEASE (the user's deliberate
    //! move) -- never on the reclamp nudge, so repeated opens of a low-dragged window never creep the remembered spot upward.
    //! Never persists the --test offscreen pin (-32000) or a null window.
    function saveCurrentPosition() {
        if (repriseTest.active || !root.window) {
            return
        }

        confirmModel.saveConfirmPosition(Math.round(root.window.x), Math.round(root.window.y))
    }

    //! 0.21.7 NON-BLOCKING CONFIRM (user-blocking fix #2): MODELESS now -- the user asked to look over the score behind the
    //! dialog (scroll/zoom/pan the proofing band/magnifier/score view) WHILE assigning instruments, so the dialog must NOT block
    //! the main window. modal:false -> DialogView sets Qt::NonModal (dialogview.cpp beforeOpen), leaving the main window live.
    //! Three safeties keep this safe: (a) APP-SCOPED KEEP-ABOVE (0.21.8) -- the window takes the Reprise MAIN window as its transient
    //! parent (WindowView::showView -> setTransientParent), so it rides ABOVE its owner yet recedes BEHIND other apps when Reprise is
    //! not active; a re-raise handler (the Connections on root.window.transientParent below) lifts it back above the main window the
    //! instant Reprise regains activation, so the modeless frameless dialog never sinks on a background click -- WITHOUT the 0.21.7
    //! global Qt.WindowStaysOnTopHint, which over-shot to system-topmost above EVERY app (the user-found 0.21.7 bug). (b) READ-ONLY --
    //! ImportConfirmModel locks the notation undo stack while open (setScoreEditLocked), so navigation works but no edit lands
    //! before Save. (c) The import-busy guard (confirmActive) still blocks a second import until this dialog is resolved. A plain
    //! root.hide() close is safe here. The only exits are still Save and Continue / Cancel / the header X / Escape.
    modal: false
    frameless: true
    closeOnEscape: true

    //! REPRISE_TEST_MODE: open with NO focus activation -- WindowView::showView() (windowview.cpp) then sets
    //! Qt::WindowDoesNotAcceptFocus BEFORE the first show and skips its post-show forceActiveFocus(), so a headless --test
    //! instance never raises this dialog or steals the user's foreground. Default (activate as normal) outside test mode.
    //! REPRISE DIVERGENCE (src\reprise).
    openPolicies: repriseTest.active ? WindowView.NoActivateFocus : WindowView.Default

    //! The view-model: reads the detected basics off the now-current, just-opened score on load(), and holds the user's EDITED
    //! values via two-way-bound properties. applyAndContinue()/cancel() release the modal guard + close (score-apply = inc 4).
    ImportConfirmModel {
        id: confirmModel
    }

    //! Drive the display tab from the model when a C++ caller (reprise.confirm-set-field) sets confirmModel.currentTab, so a
    //! tab switch on a LIVE dialog needs no synthetic pill click. The onCurrentTabChanged handler above pushes the reverse
    //! (pill clicks -> model), so the two stay in sync without a binding loop (each guards on inequality before assigning).
    Connections {
        target: confirmModel
        function onCurrentTabChanged() {
            if (root.currentTab !== confirmModel.currentTab) {
                root.currentTab = confirmModel.currentTab
            }
        }
    }

    Component.onCompleted: {
        //! REPRISE_TEST_MODE (headless MCP capture): render this top-level fork window FULLY TRANSPARENT (window opacity 0) so
        //! it NEVER appears on screen or flashes during a capture session, yet stays logically shown + exposed so the software-
        //! backend QQuickWindow grab (capture-confirm-dialog) still renders it. Opacity is set BEFORE the first show
        //! (WindowView::showView never touches it) -> zero visible frame; an offscreen move would be overwritten by showView's
        //! setGeometry, and setVisible(false) would fail the capture path's isVisible() && isExposed() wait. Mirrors the hidden
        //! main window (startupwindowmodel.cpp) for the window class that hook does not cover. REPRISE DIVERGENCE (src\reprise).
        if (repriseTest.active && root.window) {
            root.window.opacity = 0
            root.window.x = -32000
            root.window.y = -32000

            //! Frameless/per-pixel-alpha: window opacity is a no-op, so hide the content item outright (never paints a frame).
            //! The capture-confirm-dialog grab re-enables it for the grab only (importpdfcontroller.cpp).
            if (root.contentItem) {
                root.contentItem.visible = false
            }
        }

        confirmModel.load()
        //! REPRISE 0.19.10: pick the pickup dropdown entry that matches the just-seeded pickupBeats (an exotic value -> "Other..."
        //! with the free-text pre-filled). Runs once per dialog open, after load() -> never stomps a live user selection.
        root.pickupNoteIndex = root.pickupIndexFor(confirmModel.pickupBeats)
        //! Seed the model's mirror from the (possibly initialTab-driven) display tab, so confirm-get-state reads the right
        //! tab even before any switch.
        confirmModel.currentTab = root.currentTab

        //! 0.22.23: wire the Subtitle FORWARD-TAB nudge onto the inner TextArea's OWN shortcutOverride (see _nudgeSubtitleForwardTab
        //! above for why). Connected here (root onCompleted runs after subtitleField has completed, so its textField exists) and
        //! LAST in the signal's connection order, so it can set accepted after muse's declared handler. Forward Tab only; Subtitle's
        //! Shift+Tab and every other control stay on muse nav.
        subtitleField.textField.Keys.shortcutOverride.connect(root._nudgeSubtitleForwardTab)
    }

    //! 0.21.13: run the position-aware clamp the moment the dialog finishes opening -- WindowView::showView centres the window
    //! on the same synchronous call stack and emits opened() only AFTER that, so window.y holds the REAL on-screen top here (it
    //! is not yet set in Component.onCompleted). A Connections (not an instance onOpened:) stays additive to the base
    //! StyledDialogView onOpened. Bails in --test (the window is parked offscreen). REPRISE DIVERGENCE (src\reprise).
    Connections {
        target: root
        function onOpened() {
            //! 0.22.6: restore the remembered position FIRST (sets window.x/y), then run the position-aware height clamp from
            //! that restored top. On the first-ever run (nothing stored) restore is a no-op and the window stays centred.
            root.restoreSavedPosition()
            root.reclampToScreen()
        }
    }

    //! Reused only for its Copy-to-clipboard helper on the skipped-pages banner (QtQuick has no clipboard binding).
    ImportErrorModel {
        id: copyModel
    }

    //! Headless-capture window-suppression flag (see reprisetestmode.h + the Component.onCompleted above).
    RepriseTestMode {
        id: repriseTest
    }

    //! 0.21.8 APP-SCOPED KEEP-ABOVE (replaces the 0.21.7 global Qt.WindowStaysOnTopHint, which over-shot to system-topmost -- the
    //! dialog floated above EVERY app, even after the user alt-tabbed away from Reprise). This dialog's window is already an OWNED
    //! (transient-parent) window of the Reprise MAIN window (WindowView::showView -> setTransientParent(m_parentWindow)); on Windows
    //! an owned window stays above its owner AND recedes behind OTHER apps with the app -- exactly the app-scoped layering we want,
    //! so NO global topmost hint is needed. The only gap the 0.21.7 hint was papering over: a modeless frameless dialog can SINK
    //! behind the main window on a background click. We close that WITHOUT going system-topmost by re-raising the dialog whenever the
    //! Reprise main window (our transient parent) regains activation -- QWindow.raise() on Windows uses SWP_NOACTIVATE (z-order only,
    //! no focus steal), so the user keeps interacting with the score beneath while the dialog floats back on top of the MAIN window
    //! alone. The target binding re-evaluates when transientParent is set in showView (transientParentChanged NOTIFY), so it latches
    //! on once the owner exists. Disabled in --test (the window is parked offscreen + transparent; the capture tool raises it itself).
    //! REAL-GUI-VERIFIED ONLY: cross-app window layering is unfaithful headless. REPRISE DIVERGENCE (src\reprise).
    Connections {
        target: (root.window && root.window.transientParent) ? root.window.transientParent : null
        enabled: !repriseTest.active
        function onActiveChanged() {
            if (root.window && root.window.transientParent && root.window.transientParent.active) {
                root.window.raise()
            }
        }
    }

    //! REPRISE_TEST_MODE: pin this dialog's window off any physical screen for its whole life. WindowView::showView()
    //! (windowview.cpp doOpen) sets the centred geometry and shows the window on the SAME synchronous call stack, emitting
    //! opened() only AFTER the show -- so moving it offscreen in onOpened alone lands too late (a one-frame centre flash).
    //! Clamping on the window's OWN x/y change instead fires the instant showView's setGeometry moves it on-screen and yanks
    //! it straight back to -32000, so it is never left centred. The CONTENT stays visible (unlike the progress popup): this
    //! dialog MUST render for the software-backend grab (capture-confirm-dialog) and stay drivable (confirm-set-field /
    //! get-state / dismiss). Pinned for the process lifetime (test mode is constant). REPRISE DIVERGENCE (src\reprise).
    Connections {
        target: root.window
        enabled: repriseTest.active
        function onXChanged() {
            if (root.window.x !== -32000) {
                root.window.x = -32000
            }
        }
        function onYChanged() {
            if (root.window.y !== -32000) {
                root.window.y = -32000
            }
        }
    }

    //! A4 (R2 real fix): the muse nav framework binds Tab to "next PANEL" (arrow keys move between controls WITHIN one panel),
    //! so putting every field in a SINGLE panel made Tab a no-op (it only re-highlighted the current field) and the global Tab
    //! shortcut consumed it before Qt KeyNavigation could fire. The muse-native fix is ONE panel PER field in the dialog's
    //! section, so Tab = next-panel advances field -> field (and Shift+Tab = prev-panel reverses). Hidden-tab fields' panels are
    //! disabled with their fields, so Tab cycles only the VISIBLE tab's fields. (Still needs a live Tab check -- not drivable
    //! headlessly.) Orders: Basic Settings 1-10 (reading order: Title, Composer, time-sig, key-sig, tempo-word, metronome
    //! note-value, BPM, pickup check, then the pickup note-value + "Other..." stops that appear only when pickup is checked),
    //! Uncommon Settings 11-15 (Instrument Names has no text fields). 0.22.23: the Basic tab gained its 6 non-text controls
    //! (dropdowns/slider/checkbox) as Tab stops; the two pickup sub-controls' panels are enabled-gated to the pickup state (the
    //! muse framework skips a disabled/invisible panel) so Tab skips them live when pickup is unchecked, mirroring the feedback
    //! dialog's bug-only Severity/Steps panels. REPRISE DIVERGENCE (src\reprise).
    NavigationPanel { id: navTitle;       name: "ConfirmTitle";       section: root.navigationSection; order: 1;  direction: NavigationPanel.Both }
    NavigationPanel { id: navComposer;    name: "ConfirmComposer";    section: root.navigationSection; order: 2;  direction: NavigationPanel.Both }
    NavigationPanel { id: navTimeSig;     name: "ConfirmTimeSig";     section: root.navigationSection; order: 3;  direction: NavigationPanel.Both }
    NavigationPanel { id: navKeySig;      name: "ConfirmKeySig";      section: root.navigationSection; order: 4;  direction: NavigationPanel.Both }
    NavigationPanel { id: navTempoWord;   name: "ConfirmTempoWord";   section: root.navigationSection; order: 5;  direction: NavigationPanel.Both }
    NavigationPanel { id: navNoteValue;   name: "ConfirmNoteValue";   section: root.navigationSection; order: 6;  direction: NavigationPanel.Both }
    NavigationPanel { id: navBpm;         name: "ConfirmBpm";         section: root.navigationSection; order: 7;  direction: NavigationPanel.Both }
    NavigationPanel { id: navPickup;      name: "ConfirmPickup";      section: root.navigationSection; order: 8;  direction: NavigationPanel.Both }
    NavigationPanel { id: navPickupNote;  name: "ConfirmPickupNote";  section: root.navigationSection; order: 9;  direction: NavigationPanel.Both; enabled: confirmModel.pickup }
    NavigationPanel { id: navPickupOther; name: "ConfirmPickupOther"; section: root.navigationSection; order: 10; direction: NavigationPanel.Both; enabled: confirmModel.pickup && root.pickupNoteIndex === root.noteOptions.length }
    NavigationPanel { id: navSubtitle;   name: "ConfirmSubtitle";   section: root.navigationSection; order: 11; direction: NavigationPanel.Both }
    NavigationPanel { id: navArranger;   name: "ConfirmArranger";   section: root.navigationSection; order: 12; direction: NavigationPanel.Both }
    NavigationPanel { id: navLyricist;   name: "ConfirmLyricist";   section: root.navigationSection; order: 13; direction: NavigationPanel.Both }
    NavigationPanel { id: navTranslator; name: "ConfirmTranslator"; section: root.navigationSection; order: 14; direction: NavigationPanel.Both }
    NavigationPanel { id: navCopyright;  name: "ConfirmCopyright";  section: root.navigationSection; order: 15; direction: NavigationPanel.Both }

    //! 0.21.9/0.21.10 INSTRUMENT-TAB Tab navigation: muse maps Tab to NEXT-PANEL (arrows move WITHIN a panel), so every control
    //! that must be a Tab stop needs its OWN NavigationPanel. 0.21.10: each Instrument Names row now has THREE Tab stops -- its
    //! "Choose…" button, then its "Name in score" field, then its "Short name" field -- declared PER delegate (see the Repeater
    //! below), interleaved by row: choose order = 100 + 3*index, name = +1, short = +2, giving the Tab sequence Choose_0, Name_0,
    //! Short_0, Choose_1, ... top-to-bottom across every section, THEN Cancel, THEN Save. This REPLACES the dead
    //! 0.21.7 single-panel + moveInstrTab/Keys driver: a muse FlatButton never takes real Qt keyboard focus from nav activation
    //! (NavigationControl::setActive only toggles the a11y Focused state -- no forceActiveFocus in muse\framework\ui), so the
    //! per-button QML Keys.* handlers never fired and Tab fell through to the global shortcut. With one panel per control muse's
    //! own nav-next/prev-panel walks the whole chain (Shift+Tab reverses for free), and the text field holds Qt focus + lets Tab
    //! move out exactly as the Basic-tab fields do. NOTE (0.21.3 Tab lesson): focus ROUTING is UNFAITHFUL headless (the --test
    //! harness checks the nav highlight, not the real focusObject), so this is wired here but VERIFIED only in the real GUI (the
    //! user's feel-test), never claimed from a headless run. REPRISE DIVERGENCE (src\reprise).

    //! 0.21.10 Tab order: Cancel then Save get their OWN panels so Tab can land a visible focus highlight on them (and Enter
    //! activates), ordered strictly AFTER the last row's THREE panels (100 + 3*count, +1). Cancel precedes Save so Tab ends on
    //! Save (so Tab-to-Save + Enter submits, matching the feedback dialog). 0.22.23: reachable on ALL three tabs (their order is
    //! 100+, above every Basic 1-10 / Uncommon 11-15 / Instrument-row 100+3*index stop) so each tab's Tab chain ends Cancel->Save;
    //! still mouse-clickable everywhere. The Instrument-row panels stay gated to tab 2, so they drop out of the Basic/Uncommon chains.
    NavigationPanel { id: navCancel; name: "ConfirmCancel"; section: root.navigationSection; order: 100 + 3 * instrRepeater.count;     direction: NavigationPanel.Both }
    NavigationPanel { id: navSave;   name: "ConfirmSave";   section: root.navigationSection; order: 100 + 3 * instrRepeater.count + 1; direction: NavigationPanel.Both }

    //! Common time-signature choices for the picker, pre-set to the detected meter. If the detected value is not one of these,
    //! it is prepended so the picker always shows (and preserves) what Audiveris read.
    readonly property var timeSigModel: {
        var base = ["2/4", "3/4", "4/4", "2/2", "3/8", "6/8", "9/8", "12/8", "3/2", "5/4", "6/4", "7/8"]
        var det = confirmModel.timeSignature
        var out = []
        if (det && det.length > 0 && base.indexOf(det) === -1) {
            out.push({ "text": det, "value": det })
        }
        for (var i = 0; i < base.length; ++i) {
            out.push({ "text": base[i], "value": base[i] })
        }
        return out
    }

    //! Human key-signature label from the signed accidental count (the slider value): "None (C major)", "3 flats (E-flat major)",
    //! "2 sharps (D major)". The major tonic walks the circle of fifths; minor/relative is intentionally not asserted (the key
    //! alone does not determine mode), so only the major name is shown as a familiar anchor.
    function keyLabel(n) {
        var sharpMajors = ["C", "G", "D", "A", "E", "B", "F-sharp", "C-sharp"]
        var flatMajors = ["C", "F", "B-flat", "E-flat", "A-flat", "D-flat", "G-flat", "C-flat"]
        if (n === 0) {
            return qsTrc("reprise", "None (C major)")
        }
        if (n > 0) {
            var sName = sharpMajors[n]
            return (n === 1 ? qsTrc("reprise", "1 sharp") : qsTrc("reprise", "%1 sharps").arg(n)) + " (" + sName + " " + qsTrc("reprise", "major") + ")"
        }
        var f = -n
        var fName = flatMajors[f]
        return (f === 1 ? qsTrc("reprise", "1 flat") : qsTrc("reprise", "%1 flats").arg(f)) + " (" + fName + " " + qsTrc("reprise", "major") + ")"
    }

    //! Metronome note-value options (index MUST stay in sync with the model's tempoNoteIndex doc + the C++ metNoteSymForIndex /
    //! noteIndexIsDotted maps): name for the dropdown, the real IconCode note glyph for the live preview, and dotted flag.
    readonly property var noteOptions: [
        { name: qsTrc("reprise", "Quarter"),        icon: IconCode.NOTE_QUARTER, dotted: false },
        { name: qsTrc("reprise", "Dotted quarter"), icon: IconCode.NOTE_QUARTER, dotted: true },
        { name: qsTrc("reprise", "Eighth"),         icon: IconCode.NOTE_8TH,     dotted: false },
        { name: qsTrc("reprise", "Dotted eighth"),  icon: IconCode.NOTE_8TH,     dotted: true },
        { name: qsTrc("reprise", "Half"),           icon: IconCode.NOTE_HALF,    dotted: false },
        { name: qsTrc("reprise", "Dotted half"),    icon: IconCode.NOTE_HALF,    dotted: true }
    ]
    readonly property var noteModel: {
        var out = []
        for (var i = 0; i < noteOptions.length; ++i) {
            out.push({ "text": noteOptions[i].name, "value": i })
        }
        return out
    }
    //! The currently-selected note option (guarded against an out-of-range index).
    readonly property var curNote: noteOptions[Math.max(0, Math.min(confirmModel.tempoNoteIndex, noteOptions.length - 1))]

    //! REPRISE 0.19.10 pickup picker. Index-aligned with noteOptions (0..5): each note value maps to its duration as an N/D
    //! fraction written straight to confirmModel.pickupBeats (fed unchanged to parseTimeSigStr -> adjustToLen). A 7th dropdown
    //! entry "Other..." (index 6 = noteOptions.length) reveals the kept free-text field for exotic/compound pickups (e.g. 5/8).
    readonly property var pickupFractionTable: ["1/4", "3/8", "1/8", "3/16", "1/2", "3/4"]

    //! Pickup dropdown model: the 6 note values (same names as noteOptions) + a trailing "Other..." escape hatch.
    readonly property var pickupNoteModel: {
        var out = []
        for (var i = 0; i < noteOptions.length; ++i) {
            out.push({ "text": noteOptions[i].name, "value": i })
        }
        out.push({ "text": qsTrc("reprise", "Other…"), "value": noteOptions.length })
        return out
    }

    //! QML-ONLY selection state (NOT a model property): which pickup entry is shown. 0..5 drive pickupBeats + show the glyph;
    //! noteOptions.length (6, "Other...") reveals the free-text field and leaves pickupBeats for the user to edit.
    property int pickupNoteIndex: 0

    //! Parse an "N/D" (or plain) fraction string to a decimal; NaN if unparseable.
    function pickupParseFrac(s) {
        if (!s) {
            return NaN
        }
        var parts = String(s).split("/")
        if (parts.length === 2) {
            var n = parseFloat(parts[0])
            var d = parseFloat(parts[1])
            if (d !== 0 && !isNaN(n) && !isNaN(d)) {
                return n / d
            }
        }
        var v = parseFloat(s)
        return isNaN(v) ? NaN : v
    }

    //! Map a pickupBeats string to a dropdown index: the matching note value (0..5) by numeric equality (so "2/8" matches
    //! "1/4"), else noteOptions.length ("Other..."). Called at load from pickupBeats; never re-run over a live user choice.
    function pickupIndexFor(beats) {
        var target = root.pickupParseFrac(beats)
        if (!isNaN(target)) {
            for (var i = 0; i < pickupFractionTable.length; ++i) {
                if (Math.abs(root.pickupParseFrac(pickupFractionTable[i]) - target) < 1e-6) {
                    return i
                }
            }
        }
        return noteOptions.length
    }

    //! The skipped-pages banner lines, derived from the newline-joined report. Empty on a clean import (banner hidden).
    readonly property var skippedLines: confirmModel.skippedReport.length > 0 ? confirmModel.skippedReport.split("\n") : []

    //>>> 0.22.23 SUBTITLE FORWARD-TAB nudge. The WHOLE dialog -- Basic, Uncommon AND Instrument tabs -- runs on muse's native
    //! per-panel nav (Tab = nav-next-panel, Shift+Tab = nav-prev-panel), which walks every field AND the Cancel/Save footer
    //! correctly in BOTH directions (muse activates each panel via navigation.requestActive(), the one focus method muse FlatButtons
    //! honour). The ONLY gap is the Uncommon tab's Subtitle: it is the lone MULTI-LINE field (muse TextInputArea whose TextArea nests
    //! in a ScrollView/Flickable), and that Flickable layer eats the FORWARD nav-next-panel, so forward Tab was stuck on Subtitle
    //! (every other control, and Subtitle's own Shift+Tab, navigate fine on muse nav). So we nudge ONLY Subtitle's FORWARD Tab:
    //! connect an extra slot to the inner TextArea's OWN Keys.shortcutOverride (the item that sees the Tab first; the .connect form
    //! runs AFTER muse's declared handler so it can set accepted) that, for forward Tab alone, activates the next field's muse
    //! NavigationControl via requestActive() -- NOT forceActiveFocus (which muse FlatButtons ignore) -- and consumes the key so it
    //! does not also type a tab. Everything downstream (Arranger -> ... -> Copyright -> Cancel -> Save, and ALL reverse) stays on
    //! muse nav, so the footer is reachable from both ends. Shift+Tab is left entirely to muse nav (untouched). Subtitle keeps
    //! tabNavigates:false so the component's own both-direction Tab driver stays OFF. REPRISE DIVERGENCE (src\reprise).
    function _nudgeSubtitleForwardTab(event) {
        if (event.key === Qt.Key_Tab && !(event.modifiers & Qt.ShiftModifier)) {
            //! 0.22.23: DEFER the focus move so it lands AFTER this key event fully resolves. Without the defer, the consumed Tab
            //! still reached the just-activated Arranger and muse's nav-next-panel advanced AGAIN (Arranger->Lyricist), skipping
            //! Arranger. Via Qt.callLater the key resolves on the still-focused (about-to-defocus) Subtitle, so there is exactly
            //! one move Subtitle->Arranger. REPRISE DIVERGENCE (src\reprise).
            Qt.callLater(function() { arrangerField.navigation.requestActive() })
            event.accepted = true
        }
    }
    //<<< 0.22.23 SUBTITLE FORWARD-TAB nudge

    RepriseDialogSurface {
        id: container

        anchors.fill: parent

        cardColor: root.cardBody
        strokeColor: root.cardStroke

        ColumnLayout {
            id: mainColumn

            //! 0.21.10: fill the card so the header + footer pin and the scrollable middle (fillHeight) absorbs the clamp.
            anchors.fill: parent
            spacing: 0

            // ===== Branded navy header =====
            Rectangle {
                id: header

                Layout.fillWidth: true
                Layout.preferredHeight: 60

                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#2A2E54" }
                    GradientStop { position: 1.0; color: root.brandNavyDeep }
                }

                //! Title-bar drag handle (frameless window): declared first so it sits below the X in z-order.
                MouseArea {
                    id: headerDrag

                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton

                    property int pressX: 0
                    property int pressY: 0

                    onPressed: function(mouse) {
                        headerDrag.pressX = mouse.x
                        headerDrag.pressY = mouse.y
                    }

                    onPositionChanged: function(mouse) {
                        if (!root.window) {
                            return
                        }

                        root.window.x += mouse.x - headerDrag.pressX
                        root.window.y += mouse.y - headerDrag.pressY
                    }

                    //! 0.22.6 POSITION MEMORY: persist the window's new top-left the instant the user finishes dragging it, so
                    //! the next import reopens it here. Saved on release (one settings write per drag, not per pixel); guarded
                    //! against --test (offscreen pin) inside saveCurrentPosition.
                    onReleased: {
                        root.saveCurrentPosition()
                    }
                }

                //! Gold accent band at the very bottom of the header.
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 2
                    color: root.brandGold
                    opacity: 0.9
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 8
                    spacing: 12

                    Image {
                        Layout.preferredWidth: 52
                        Layout.preferredHeight: 52
                        Layout.alignment: Qt.AlignVCenter

                        source: "resources/titlebar-mark.svg"
                        sourceSize.width: 104
                        sourceSize.height: 104
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }

                    ColumnLayout {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 1

                        StyledTextLabel {
                            text: "REPRISE"
                            color: root.brandGold
                            font.family: "Georgia"
                            font.pixelSize: 13
                            font.bold: true
                            font.letterSpacing: 2.5
                            horizontalAlignment: Text.AlignLeft
                        }

                        StyledTextLabel {
                            text: qsTrc("reprise", "Confirm import details")
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                            horizontalAlignment: Text.AlignLeft
                        }
                    }

                    //! 0.22.3 slack-eating spacer: pushes the check badge + close-X group to the header's right edge. A plain
                    //! Item honors Layout.fillWidth reliably where the nested title ColumnLayout (with Layout.alignment) did
                    //! NOT -- the same fix already proven in FeedbackDialog's header and in the footer rows. (Removed the title
                    //! ColumnLayout's own Layout.fillWidth above, which was silently ignored, in favour of this explicit spacer.)
                    Item { Layout.fillWidth: true }

                    //! Gold circular success badge (a check), left of the X.
                    Rectangle {
                        Layout.preferredWidth: 26
                        Layout.preferredHeight: 26
                        Layout.alignment: Qt.AlignVCenter

                        radius: width / 2
                        color: root.brandGold

                        StyledIconLabel {
                            anchors.centerIn: parent
                            iconCode: IconCode.TICK_RIGHT_ANGLE
                            color: root.brandNavyDeep
                            font.pixelSize: 14
                        }
                    }

                    // Header close X
                    Rectangle {
                        id: closeButton

                        Layout.preferredWidth: 32
                        Layout.preferredHeight: 32
                        Layout.alignment: Qt.AlignVCenter

                        radius: 4
                        color: closeMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.14) : "transparent"

                        StyledIconLabel {
                            anchors.centerIn: parent
                            iconCode: IconCode.CLOSE_X_ROUNDED
                            color: root.brandCream
                            font.pixelSize: 16
                        }

                        MouseArea {
                            id: closeMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.hide()
                        }
                    }
                }
            }

            // ===== Body (cream) -- 0.21.10: scrollable middle; header + footer stay fixed =====
            StyledFlickable {
                id: bodyFlick

                Layout.fillWidth: true
                Layout.fillHeight: true

                contentWidth: width
                contentHeight: bodyColumn.implicitHeight + root.kBodyPadding

                //! 0.21.14 #4a SCROLLBAR DISCOVERABILITY: show the vertical scrollbar WHENEVER the body overflows the viewport
                //! (not only once the user mouse-wheels), so the scroll affordance is visible the moment a tall list opens;
                //! AsNeeded (fades when idle) when everything fits. StyledFlickable's default scrollbar is idle-hidden, so this
                //! overrides its attached ScrollBar.vertical on THIS instance (the same idiom as PartsView / MixerPanel). The
                //! slim/muted StyledScrollBar (thickness 8, 0.3 opacity) stays consistent with the dialog. REPRISE DIVERGENCE.
                ScrollBar.vertical: StyledScrollBar {
                    policy: bodyFlick.contentHeight > bodyFlick.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                }

                ColumnLayout {
                id: bodyColumn

                x: 20
                y: 16
                width: bodyFlick.width - 40
                spacing: 12

                //! LEAD: a calm prompt to glance over what was recognised.
                StyledTextLabel {
                    Layout.fillWidth: true
                    text: qsTrc("reprise", "Here's what Reprise read from your scan. Check these before you continue.")
                    color: root.inkStep
                    font: ui.theme.largeBodyFont
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }

                //! CONDITIONAL TOP BANNER: shown ONLY when pages were skipped (absorbs the old import-notice skipped-page report).
                //! Lists each "Page N: <reason>" line + a Copy button; hidden on a clean import.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: bannerColumn.implicitHeight + 20

                    visible: root.skippedLines.length > 0

                    radius: 4
                    color: root.bannerBg
                    border.width: 1
                    border.color: root.bannerStroke

                    Column {
                        id: bannerColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 10
                        spacing: 6

                        RowLayout {
                            width: bannerColumn.width
                            spacing: 8

                            StyledTextLabel {
                                Layout.fillWidth: true
                                text: qsTrc("reprise", "Some pages were skipped, but the rest of your music was imported.")
                                color: root.inkStep
                                font.bold: true
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.Wrap
                            }

                            FlatButton {
                                text: qsTrc("global", "Copy")

                                normalColor: root.brandGold
                                hoverHitColor: root.brandGoldLight

                                contentItem: Component {
                                    StyledTextLabel {
                                        text: qsTrc("global", "Copy")
                                        color: root.brandNavyDeep
                                        font: ui.theme.bodyFont
                                    }
                                }

                                onClicked: copyModel.copyToClipboard(confirmModel.skippedReport)
                            }
                        }

                        Repeater {
                            model: root.skippedLines

                            StyledTextLabel {
                                width: bannerColumn.width
                                text: modelData
                                color: root.inkStep
                                font: ui.theme.bodyFont
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }

                //! 0.19.4 import edge-case notices: the notices the old "Import finished" window used to show, re-surfaced here so
                //! they are not lost now the Confirm dialog replaces it. Each appears ONLY when its snapshot flag is set and reuses
                //! the skipped-pages banner's tint/stroke, stacking directly under it. A small model keeps their order:
                //! (1) multi-movement split warning, (2) notes-only "couldn't read the text".
                //! 0.21.17: the (3) generic-instrument "best guess" amber banner was REMOVED -- the Instrument Names tab already
                //! marks each row guessed / please assign / you picked, so a standing top banner on every tab was redundant noise
                //! (the in-tab best-guess sub-line was dropped in 0.21.16; this removes the last best-guess helper text anywhere).
                //! Driven by the read-only multiMovement / textDropped model flags (read from the import snapshot).
                Repeater {
                    model: [
                        { show: confirmModel.multiMovement, text: qsTrc("reprise", "Some pages in the middle could not be combined into one score yet, so only part of the music was imported. Importing each section separately is coming in a later version.") },
                        { show: confirmModel.textDropped, text: qsTrc("reprise", "The text and lyrics couldn't be read on this scan, so only the notes were imported.") }
                    ]

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: noticeLabel.implicitHeight + 20

                        visible: modelData.show

                        radius: 4
                        color: root.bannerBg
                        border.width: 1
                        border.color: root.bannerStroke

                        StyledTextLabel {
                            id: noticeLabel

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12

                            text: modelData.text
                            color: root.inkStep
                            font: ui.theme.bodyFont
                            horizontalAlignment: Text.AlignLeft
                            wrapMode: Text.Wrap
                        }
                    }
                }

                //! Tab strip: BASIC SETTINGS / UNCOMMON SETTINGS / INSTRUMENT NAMES pills. The active pill is navy-filled; the others are a muted cream chip.
                Row {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { label: qsTrc("reprise", "Basic Settings"), idx: 0 },
                            { label: qsTrc("reprise", "Uncommon Settings"), idx: 1 },
                            { label: qsTrc("reprise", "Instrument Names"), idx: 2 }
                        ]

                        Rectangle {
                            width: pillLabel.implicitWidth + 24
                            height: 28
                            radius: 4
                            color: root.currentTab === modelData.idx ? root.brandNavy : root.tabInactive

                            StyledTextLabel {
                                id: pillLabel
                                anchors.centerIn: parent
                                text: modelData.label
                                color: root.currentTab === modelData.idx ? "#FFFFFF" : root.inkStep
                                font: ui.theme.bodyFont
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.currentTab = modelData.idx
                            }
                        }
                    }
                }

                //! The active tab's fields, grouped in a subtle card. Only the current tab's sub-column is visible; a Column
                //! positioner skips invisible children, so the card sizes to just the active tab.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: tabCardColumn.implicitHeight + 20

                    radius: 4
                    color: "#FFFFFF"
                    border.width: 1
                    border.color: root.cardStroke

                    Column {
                        id: tabCardColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 10

                        //! BASIC SETTINGS: Title / Composer / time-sig picker / key slider / tempo / pickup (+ revealed beats).
                        //! All two-way bound to the model (edits write straight back; applied on Save and Continue).
                        Column {
                            width: tabCardColumn.width
                            spacing: 10
                            visible: root.currentTab === 0

                            ConfirmField {
                                id: titleField
                                width: parent.width
                                label: qsTrc("reprise", "Title")
                                value: confirmModel.title
                                onEdited: confirmModel.title = text
                                navigation.panel: navTitle
                                navigation.order: 0
                            }

                            ConfirmField {
                                id: composerField
                                width: parent.width
                                label: qsTrc("reprise", "Composer")
                                value: confirmModel.composer
                                onEdited: confirmModel.composer = text
                                navigation.panel: navComposer
                                navigation.order: 0
                            }

                            //! Initial time signature: a picker pre-set to the detected meter (a no-op unless the user picks a
                            //! different value; the real re-bar is inc 4).
                            RowLayout {
                                width: parent.width
                                spacing: 12

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "Initial time signature")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                StyledDropdown {
                                    id: timeSigDropdown
                                    Layout.preferredWidth: 110
                                    Layout.alignment: Qt.AlignVCenter

                                    navigation.panel: navTimeSig
                                    navigation.order: 0

                                    model: root.timeSigModel
                                    currentIndex: {
                                        var idx = indexOfValue(confirmModel.timeSignature)
                                        return idx >= 0 ? idx : 0
                                    }

                                    onActivated: function(index, value) {
                                        confirmModel.timeSignature = value
                                    }
                                }

                                Item { Layout.fillWidth: true }
                            }

                            //! Initial key signature: a C-centred -7..+7 slider with a live human label.
                            RowLayout {
                                width: parent.width
                                spacing: 12

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "Initial key signature")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                StyledSlider {
                                    id: keySlider
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter

                                    navigation.panel: navKeySig
                                    navigation.order: 0

                                    from: -7
                                    to: 7
                                    stepSize: 1
                                    snapMode: Slider.SnapAlways
                                    value: confirmModel.keyAccidentals

                                    onMoved: confirmModel.keyAccidentals = Math.round(value)
                                }

                                StyledTextLabel {
                                    Layout.fillWidth: true
                                    Layout.alignment: Qt.AlignVCenter
                                    text: root.keyLabel(Math.round(keySlider.value))
                                    color: root.inkStep
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                    elide: Text.ElideRight
                                }
                            }

                            //! Initial tempo WORD (free text; e.g. "Moderato").
                            ConfirmField {
                                id: tempoWordField
                                width: parent.width
                                label: qsTrc("reprise", "Initial tempo")
                                value: confirmModel.tempo
                                onEdited: confirmModel.tempo = text
                                navigation.panel: navTempoWord
                                navigation.order: 0
                            }

                            //! Metronome: the selected note's REAL glyph + a note-value dropdown + a BPM field. BPM blank/0 = no
                            //! metronome applied (word-only is fine; metronome-only is fine).
                            RowLayout {
                                width: parent.width
                                spacing: 10

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "Metronome")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                //! Live glyph of the selected note value (real music-icon-font glyph), with a dot for dotted values.
                                Row {
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 1

                                    StyledIconLabel {
                                        anchors.verticalCenter: parent.verticalCenter
                                        iconCode: root.curNote.icon
                                        color: root.inkStep
                                        font.pixelSize: 22
                                    }

                                    StyledTextLabel {
                                        anchors.verticalCenter: parent.verticalCenter
                                        visible: root.curNote.dotted
                                        text: "."
                                        color: root.inkStep
                                        font.pixelSize: 22
                                        font.bold: true
                                    }
                                }

                                StyledDropdown {
                                    id: noteDropdown
                                    Layout.preferredWidth: 140
                                    Layout.alignment: Qt.AlignVCenter

                                    navigation.panel: navNoteValue
                                    navigation.order: 0

                                    model: root.noteModel
                                    currentIndex: confirmModel.tempoNoteIndex

                                    onActivated: function(index, value) {
                                        confirmModel.tempoNoteIndex = value
                                    }
                                }

                                StyledTextLabel {
                                    Layout.alignment: Qt.AlignVCenter
                                    text: "="
                                    color: root.inkStep
                                    font: ui.theme.bodyFont
                                }

                                TextInputField {
                                    id: bpmField
                                    Layout.preferredWidth: 64
                                    Layout.alignment: Qt.AlignVCenter

                                    currentText: confirmModel.tempoBpm > 0 ? String(confirmModel.tempoBpm) : ""
                                    hint: qsTrc("reprise", "bpm")
                                    validator: IntInputValidator { top: 999; bottom: 0 }

                                    navigation.panel: navBpm
                                    navigation.order: 0

                                    onTextEdited: function(newTextValue) {
                                        confirmModel.tempoBpm = parseInt(newTextValue, 10) || 0
                                    }

                                    //! Fixed-light styling to match the cream card (same as ConfirmField).
                                    Binding { target: bpmField.background; property: "color"; value: "#FFFFFF" }
                                    Binding { target: bpmField.inputField; property: "color"; value: "#2A2E3F" }
                                    Binding { target: bpmField.inputField; property: "placeholderTextColor"; value: "#B9B2A0" }
                                }

                                Item { Layout.fillWidth: true }
                            }

                            //! Pickup toggle; reveals the beats field below when checked.
                            RowLayout {
                                width: parent.width
                                spacing: 12

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "First measure is a pickup")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                CheckBox {
                                    id: pickupCheckBox
                                    Layout.alignment: Qt.AlignVCenter
                                    checked: confirmModel.pickup
                                    onClicked: confirmModel.pickup = !confirmModel.pickup

                                    navigation.panel: navPickup
                                    navigation.order: 0
                                }

                                Item { Layout.fillWidth: true }
                            }

                            //! REPRISE 0.19.10: pickup length as a note-GLYPH + note-value dropdown (the Metronome control's look,
                            //! WITHOUT a BPM box), plus an "Other..." entry that reveals the kept free-text field for exotic pickups.
                            RowLayout {
                                width: parent.width
                                spacing: 10
                                visible: confirmModel.pickup

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "Pickup length")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                //! Live glyph of the selected note value; hidden for "Other..." (a custom fraction has no single glyph).
                                Row {
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 1
                                    visible: root.pickupNoteIndex < root.noteOptions.length

                                    StyledIconLabel {
                                        anchors.verticalCenter: parent.verticalCenter
                                        iconCode: root.noteOptions[Math.max(0, Math.min(root.pickupNoteIndex, root.noteOptions.length - 1))].icon
                                        color: root.inkStep
                                        font.pixelSize: 22
                                    }

                                    StyledTextLabel {
                                        anchors.verticalCenter: parent.verticalCenter
                                        visible: root.noteOptions[Math.max(0, Math.min(root.pickupNoteIndex, root.noteOptions.length - 1))].dotted
                                        text: "."
                                        color: root.inkStep
                                        font.pixelSize: 22
                                        font.bold: true
                                    }
                                }

                                StyledDropdown {
                                    id: pickupNoteDropdown
                                    Layout.preferredWidth: 140
                                    Layout.alignment: Qt.AlignVCenter

                                    navigation.panel: navPickupNote
                                    navigation.order: 0

                                    model: root.pickupNoteModel
                                    currentIndex: root.pickupNoteIndex

                                    onActivated: function(index, value) {
                                        root.pickupNoteIndex = value
                                        //! A real note value -> write its fraction to the model (feeds adjustToLen). "Other..." leaves
                                        //! pickupBeats untouched so the revealed free-text field keeps the current value to edit.
                                        if (value < root.pickupFractionTable.length) {
                                            confirmModel.pickupBeats = root.pickupFractionTable[value]
                                        }
                                    }
                                }

                                Item { Layout.fillWidth: true }
                            }

                            //! The kept free-text escape hatch, shown ONLY for the "Other..." entry; still two-way bound to
                            //! pickupBeats so an exotic/compound fraction (e.g. "5/8") round-trips to adjustToLen unchanged.
                            ConfirmField {
                                width: parent.width
                                visible: confirmModel.pickup && root.pickupNoteIndex === root.noteOptions.length
                                label: qsTrc("reprise", "Pickup length (N / D)")
                                value: confirmModel.pickupBeats
                                placeholder: "1/4"
                                onEdited: confirmModel.pickupBeats = text
                                navigation.panel: navPickupOther
                                navigation.order: 0
                            }
                        }

                        //! UNCOMMON: Subtitle / Arranger / Lyricist (all editable, two-way).
                        Column {
                            width: tabCardColumn.width
                            spacing: 10
                            visible: root.currentTab === 1

                            //! B1: multi-line so a 2-line scanned subtitle shows + edits without flattening/dropping line 2.
                            MultiLineConfirmField {
                                id: subtitleField
                                width: parent.width
                                label: qsTrc("reprise", "Subtitle")
                                value: confirmModel.subtitle
                                onEdited: confirmModel.subtitle = text
                                navigation.panel: navSubtitle
                                navigation.order: 0

                                //! 0.22.23: pure muse nav like every other field. Its one quirk -- forward Tab stuck because the multi-line
                                //! TextArea/Flickable eats the forward nav-next-panel -- is handled by the _nudgeSubtitleForwardTab hook wired
                                //! in Component.onCompleted (forward Tab only; Shift+Tab stays on muse nav). tabNavigates stays OFF here.
                            }

                            ConfirmField {
                                id: arrangerField
                                width: parent.width
                                label: qsTrc("reprise", "Arranger")
                                value: confirmModel.arranger
                                onEdited: confirmModel.arranger = text
                                navigation.panel: navArranger
                                navigation.order: 0
                            }

                            ConfirmField {
                                id: lyricistField
                                width: parent.width
                                label: qsTrc("reprise", "Lyricist")
                                value: confirmModel.lyricist
                                onEdited: confirmModel.lyricist = text
                                navigation.panel: navLyricist
                                navigation.order: 0
                            }

                            //! 0.19.3: Translator + Copyright moved here (directly under Lyricist) from the removed Rare tab, so
                            //! the Uncommon Settings tab now holds all five text credits. The Tab chain continues across them via
                            //! the per-field NavigationPanels (navTranslator/navCopyright orders 13/14, after Lyricist's 12).
                            ConfirmField {
                                id: translatorField
                                width: parent.width
                                label: qsTrc("reprise", "Translator")
                                value: confirmModel.translator
                                onEdited: confirmModel.translator = text
                                navigation.panel: navTranslator
                                navigation.order: 0
                            }

                            ConfirmField {
                                id: copyrightField
                                width: parent.width
                                label: qsTrc("reprise", "Copyright")
                                value: confirmModel.copyright
                                onEdited: confirmModel.copyright = text
                                navigation.panel: navCopyright
                                navigation.order: 0
                            }
                        }

                        //! INSTRUMENT NAMES (S1, 0.21.4): a per-part list. Each row shows the recognized part name, the current
                        //! instrument (auto-guessed / user-picked / importer-detected) with its transposition, a confidence
                        //! badge, and a "Choose…" button that opens muse's instrument picker. Audiveris emits no <transpose> and
                        //! only labels parts Voice/Piano, so picking the real instrument here is what gives a transposing part its
                        //! correct sounding pitch -- applied on Save and Continue via the compensation engine. Bound to
                        //! confirmModel.instrumentRows (a QAbstractListModel owned by the model).
                        Column {
                            width: tabCardColumn.width
                            spacing: 8
                            topPadding: 2
                            bottomPadding: 2
                            visible: root.currentTab === 2

                            //! 0.21.16/0.21.17: the best-guess helper text is gone entirely -- the in-tab sub-line was removed in
                            //! 0.21.16 and the amber top banner that carried the same message was removed in 0.21.17. Each row's
                            //! guessed / please assign / you picked badge already conveys per-part confidence, so no standing
                            //! "best guess" note is needed anywhere in the dialog.

                            //! 0.27.0 OVER-SPLIT BANNER: shown ONLY on this tab (this Column's own visibility ensures that) and
                            //! ONLY when Reprise suspects it read more parts than the original score has (>=1 empty part AND >=2
                            //! parts). Points the user at the per-row Remove controls below. Mirrors the skipped-pages banner's
                            //! amber tint/stroke. Scoped here (not the all-tabs top stack) because the 0.21.17 all-tabs banner
                            //! was removed as redundant noise -- this guidance belongs with the controls it refers to.
                            Rectangle {
                                width: parent.width
                                visible: confirmModel.overSplitSuspected
                                implicitHeight: overSplitLabel.implicitHeight + 20

                                radius: 4
                                color: root.bannerBg
                                border.width: 1
                                border.color: root.bannerStroke

                                StyledTextLabel {
                                    id: overSplitLabel
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    text: qsTrc("reprise", "Reprise may have read more parts than the original score has. Some music can be split across parts in a way that can't be fully repaired here — remove any empty parts below, then review the score after import.")
                                    color: root.inkStep
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                    wrapMode: Text.Wrap
                                }
                            }

                            //! 0.29.0 BRACKET GROUP toolbar: tick the checkbox on two or more single-staff parts, then this
                            //! fuses them into one braced grand-staff part on Save (the notes stay on their own staves -- a
                            //! pure re-parent, never a note merge). The parts need NOT be adjacent in the list. Enabled only
                            //! for a valid multi-selection (canGroupSelection: >=2 single-staff, un-grouped, surviving parts);
                            //! the C++ model backstops the same guard.
                            //! 0.30.2 GROUP-AFFORDANCE GATE: the whole toolbar (hint + button) shows ONLY when at least two
                            //! single-staff grouping CANDIDATES exist (groupableSingleStaffCount >= 2) -- with 0 or 1 grouping
                            //! is impossible (e.g. one single-staff part beside a grand staff), so the hint would mislead. The
                            //! button already self-hides until >=2 are ticked (0.29.0); this collapses the row entirely so no
                            //! empty gap is left. The hint below carries the same gate explicitly for clarity.
                            RowLayout {
                                width: parent.width
                                visible: instrRepeater.count > 1 && confirmModel.instrumentRows.groupableSingleStaffCount >= 2
                                spacing: 10

                                FlatButton {
                                    id: groupButton
                                    text: qsTrc("reprise", "Group into grand staff")

                                    //! 0.29.0 FIX: the button is PRESENT only when the selection is actionable (>=2 single-staff,
                                    //! un-grouped, surviving parts ticked) -- never a disabled gray placeholder. visible:false on a
                                    //! RowLayout child collapses it (QtQuick.Layouts ignores invisible items -> zero reserved
                                    //! width), so in every other state the hint StyledTextLabel beside it simply fills the row.
                                    //! Read selectedForGroupCount FIRST so this binding re-evaluates on every selection toggle
                                    //! (its NOTIFY is selectionChanged); canGroupSelection() then does the full single-staff guard.
                                    visible: confirmModel.instrumentRows.selectedForGroupCount >= 2 && confirmModel.instrumentRows.canGroupSelection()

                                    normalColor: root.brandNavy
                                    hoverHitColor: root.brandNavyDeep

                                    contentItem: Component {
                                        StyledTextLabel {
                                            text: qsTrc("reprise", "Group into grand staff")
                                            color: "#FFFFFF"
                                            font: ui.theme.bodyFont
                                        }
                                    }

                                    onClicked: confirmModel.instrumentRows.groupSelected()
                                }

                                StyledTextLabel {
                                    Layout.fillWidth: true
                                    //! 0.30.2: hidden when fewer than two single-staff parts can be grouped (the parent RowLayout
                                    //! already collapses in that case; this keeps the hint's own gate explicit per the fix spec).
                                    visible: confirmModel.instrumentRows.groupableSingleStaffCount >= 2
                                    text: confirmModel.instrumentRows.selectedForGroupCount > 0
                                          ? qsTrc("reprise", "%1 selected — tick two or more single-staff parts, then group them.")
                                            .arg(confirmModel.instrumentRows.selectedForGroupCount)
                                          : qsTrc("reprise", "Tick two or more single-staff parts to join them into one braced grand staff.")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                    wrapMode: Text.Wrap
                                }
                            }

                            //! Empty state (no parts resolved from the score).
                            StyledTextLabel {
                                width: parent.width
                                visible: instrRepeater.count === 0
                                text: qsTrc("reprise", "No instrument parts were found in this score.")
                                color: root.inkMuted
                                font: ui.theme.bodyFont
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.Wrap
                            }

                            Repeater {
                                id: instrRepeater
                                model: confirmModel.instrumentRows

                                //! 0.21.6 SECTION GROUPING: each delegate is a section-divider (shown ONLY above the first
                                //! row of a group) stacked above the part row. A single-section score leaves every
                                //! sectionHeader empty, so no divider ever shows -> a plain, undivided list.
                                Column {
                                    id: instrDelegate
                                    width: parent.width
                                    spacing: 6

                                    //! 0.27.0 REMOVE-PARTS: per-row two-step confirm state. For a part WITH notes, the first
                                    //! trash click sets this true (reveals the inline warning + Remove/Cancel bar); Remove or
                                    //! Cancel clears it. A pure-empty ghost skips this (one-click remove). QML-local, not a
                                    //! model field -- it is transient confirm UI, never persisted.
                                    property bool confirmingRemove: false

                                    //! 0.21.10 Tab navigation: this row's THREE Tab stops each get their OWN delegate-local
                                    //! NavigationPanel (muse Tab = next-panel), interleaved across the whole list by row index:
                                    //! Choose at order 100 + 3*index, "Name in score" at +1, "Short name" at +2. Enabled only on
                                    //! the Instrument Names tab. Cancel/Save follow at 100 + 3*count (see the top of the file).
                                    NavigationPanel {
                                        id: chooseNavPanel
                                        name: "ConfirmInstrChoose" + index
                                        section: root.navigationSection
                                        order: 100 + 3 * index
                                        direction: NavigationPanel.Both
                                        enabled: root.currentTab === 2
                                    }
                                    NavigationPanel {
                                        id: nameNavPanel
                                        name: "ConfirmInstrName" + index
                                        section: root.navigationSection
                                        order: 100 + 3 * index + 1
                                        direction: NavigationPanel.Both
                                        enabled: root.currentTab === 2
                                    }
                                    NavigationPanel {
                                        id: shortNavPanel
                                        name: "ConfirmInstrShort" + index
                                        section: root.navigationSection
                                        order: 100 + 3 * index + 2
                                        direction: NavigationPanel.Both
                                        enabled: root.currentTab === 2
                                    }

                                    //! Group divider: a bold page/measure-range label + a hairline rule. Carries an 8px top
                                    //! gap (anchored to the bottom) so each new section is visually set apart from the one above.
                                    Item {
                                        width: parent.width
                                        visible: model.sectionHeader && model.sectionHeader.length > 0
                                        implicitHeight: dividerRow.implicitHeight + 8

                                        RowLayout {
                                            id: dividerRow
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.bottom: parent.bottom
                                            spacing: 8

                                            StyledTextLabel {
                                                text: model.sectionHeader
                                                color: root.inkMuted
                                                font.bold: true
                                                horizontalAlignment: Text.AlignLeft
                                            }

                                            Rectangle {
                                                Layout.fillWidth: true
                                                Layout.alignment: Qt.AlignVCenter
                                                height: 1
                                                color: root.cardStroke
                                            }
                                        }
                                    }

                                //! One part row: recognized name + current instrument + badge + Choose on top, the editable
                                //! "Name in score" staff label below. The staff name is PRESERVED/overridden from this field on
                                //! Save (assigning the instrument no longer clobbers the scanned label).
                                Rectangle {
                                    width: parent.width
                                    implicitHeight: rowContent.implicitHeight + 16
                                    radius: 4
                                    color: "#FCFBF7"
                                    border.width: 1
                                    border.color: root.cardStroke

                                    //! 0.29.0 STAFF-IDENTIFYING INFO: a hover-only overlay (acceptedButtons NoButton, so every
                                    //! button/field inside the row still gets its clicks) that surfaces the rich tooltip. Sits
                                    //! below the ColumnLayout in paint order but tracks hover across the whole row.
                                    MouseArea {
                                        id: rowHover
                                        anchors.fill: parent
                                        acceptedButtons: Qt.NoButton
                                        hoverEnabled: true
                                    }

                                    //! Rich, legibly-stacked tooltip: the detected (Audiveris) name, clef(s), first note
                                    //! (measure # + pitch), pitch range, and measures-with-notes -- each on its own labeled line.
                                    //! Navy card with light text to match the dialog chrome. Shown after a short hover anywhere
                                    //! on the row; needs at least a clef or a first note to be worth showing.
                                    ToolTip {
                                        id: rowTip
                                        parent: rowHover
                                        visible: rowHover.containsMouse
                                                 && ((model.clefLabel && model.clefLabel.length > 0)
                                                     || (model.firstNoteLabel && model.firstNoteLabel.length > 0))
                                        delay: 400
                                        x: 12
                                        y: parent ? parent.height + 4 : 0

                                        contentItem: ColumnLayout {
                                            spacing: 3

                                            StyledTextLabel {
                                                Layout.fillWidth: true
                                                visible: model.recognizedName && model.recognizedName.length > 0
                                                text: qsTrc("reprise", "Detected: %1").arg(model.recognizedName)
                                                color: "#FFFFFF"
                                                font.bold: true
                                                horizontalAlignment: Text.AlignLeft
                                            }

                                            StyledTextLabel {
                                                Layout.fillWidth: true
                                                visible: model.clefLabel && model.clefLabel.length > 0
                                                text: qsTrc("reprise", "Clef: %1").arg(model.clefLabel)
                                                color: "#E8E6DF"
                                                font: ui.theme.bodyFont
                                                horizontalAlignment: Text.AlignLeft
                                            }

                                            StyledTextLabel {
                                                Layout.fillWidth: true
                                                visible: model.firstNoteLabel && model.firstNoteLabel.length > 0
                                                text: qsTrc("reprise", "First note: %1").arg(model.firstNoteLabel)
                                                color: "#E8E6DF"
                                                font: ui.theme.bodyFont
                                                horizontalAlignment: Text.AlignLeft
                                            }

                                            StyledTextLabel {
                                                Layout.fillWidth: true
                                                visible: model.pitchRangeLabel && model.pitchRangeLabel.length > 0
                                                text: qsTrc("reprise", "Range: %1").arg(model.pitchRangeLabel)
                                                color: "#E8E6DF"
                                                font: ui.theme.bodyFont
                                                horizontalAlignment: Text.AlignLeft
                                            }

                                            StyledTextLabel {
                                                Layout.fillWidth: true
                                                text: model.isEmpty
                                                      ? qsTrc("reprise", "Empty (no notes)")
                                                      : (model.measuresWithNotes === 1
                                                         ? qsTrc("reprise", "Notes in 1 measure")
                                                         : qsTrc("reprise", "Notes in %1 measures").arg(model.measuresWithNotes))
                                                color: "#E8E6DF"
                                                font: ui.theme.bodyFont
                                                horizontalAlignment: Text.AlignLeft
                                            }
                                        }

                                        background: Rectangle {
                                            color: root.brandNavyDeep
                                            radius: 4
                                            border.width: 1
                                            border.color: root.brandNavy
                                        }
                                    }

                                    ColumnLayout {
                                        id: rowContent
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 8

                                        RowLayout {
                                            id: instrRow
                                            Layout.fillWidth: true
                                            spacing: 10

                                            //! 0.29.0 BRACKET GROUP checkbox (MOUSE-ONLY -- deliberately NO NavigationPanel, so the
                                            //! per-row 100+3*index Choose/Name/Short Tab stride is untouched). Shown only on a clean
                                            //! grouping CANDIDATE: a single-staff part that is not already grouped, not split, and not
                                            //! marked for removal. Ticking it feeds canGroupSelection() + the toolbar's "Group into
                                            //! grand staff" action; the model clears it the moment the group is stamped.
                                            //! 0.30.2 GROUP-AFFORDANCE GATE: ALSO requires at least two such candidates to exist
                                            //! (groupableSingleStaffCount >= 2) -- with a lone candidate there is nothing to group it
                                            //! with, so the checkbox would mislead. The single-staff-candidate predicate here mirrors
                                            //! PartInstrumentListModel::isGroupCandidate, which the count tallies (keep them in step).
                                            CheckBox {
                                                Layout.alignment: Qt.AlignVCenter
                                                visible: model.nstaves === 1 && !model.markedForRemoval && model.groupKey === 0 && !model.splitRequested
                                                         && confirmModel.instrumentRows.groupableSingleStaffCount >= 2
                                                checked: model.selectedForGroup
                                                onClicked: confirmModel.instrumentRows.setSelectedForGroup(index, !model.selectedForGroup)
                                            }

                                            //! Recognized part name (top) + current instrument & transposition (sub-line) + the
                                            //! 0.27.0 content-flag sub-line. 0.27.0: dimmed + struck when the row is marked for
                                            //! removal, so a doomed part reads as crossed-out at a glance.
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 1
                                                opacity: model.markedForRemoval ? 0.5 : 1.0

                                                StyledTextLabel {
                                                    Layout.fillWidth: true
                                                    text: (model.recognizedName && model.recognizedName.length > 0)
                                                          ? model.recognizedName : qsTrc("reprise", "Unnamed part")
                                                    color: root.inkStep
                                                    font.bold: true
                                                    font.strikeout: model.markedForRemoval
                                                    horizontalAlignment: Text.AlignLeft
                                                    elide: Text.ElideRight
                                                }

                                                StyledTextLabel {
                                                    Layout.fillWidth: true
                                                    text: model.currentInstrumentName
                                                          + ((model.transposeLabel && model.transposeLabel.length > 0)
                                                             ? ("  ·  " + qsTrc("reprise", "in %1").arg(model.transposeLabel)) : "")
                                                    color: root.inkMuted
                                                    font: ui.theme.bodyFont
                                                    horizontalAlignment: Text.AlignLeft
                                                    elide: Text.ElideRight
                                                }

                                                //! 0.27.0 CONTENT FLAGS: what the part actually holds -- "empty" (a rest-only
                                                //! ghost, in amber to flag it) or "notes in N measures", plus a grand-staff /
                                                //! multi-staff note. Helps tell a real part from an over-split ghost before
                                                //! deciding to remove it. Static (read once at load); never edited here.
                                                //! 0.29.0 STAFF-IDENTIFYING INFO: the clef family (e.g. "Treble", or "Treble +
                                                //! Bass" for a grand staff) is PREFIXED inline so two otherwise-identical
                                                //! "Notes in N measures" rows are distinguishable at a glance. The fuller detail
                                                //! (first note, pitch range, detected name) lives in the row hover tooltip below.
                                                StyledTextLabel {
                                                    Layout.fillWidth: true
                                                    text: {
                                                        var base = model.isEmpty
                                                            ? qsTrc("reprise", "Empty")
                                                            : (model.measuresWithNotes === 1
                                                               ? qsTrc("reprise", "Notes in 1 measure")
                                                               : qsTrc("reprise", "Notes in %1 measures").arg(model.measuresWithNotes))
                                                        if (model.nstaves > 1) {
                                                            base += "  ·  " + (model.nstaves === 2
                                                                ? qsTrc("reprise", "Grand staff, 2 staves")
                                                                : qsTrc("reprise", "%1 staves").arg(model.nstaves))
                                                        }
                                                        if (model.clefLabel && model.clefLabel.length > 0) {
                                                            base = model.clefLabel + "  ·  " + base
                                                        }
                                                        return base
                                                    }
                                                    color: model.isEmpty ? "#9A6A1E" : root.inkMuted
                                                    font: ui.theme.bodyFont
                                                    horizontalAlignment: Text.AlignLeft
                                                    elide: Text.ElideRight
                                                }
                                            }

                                            //! F2 confidence badge: Confident=0 "guessed" (green), Unmatched=1 "please assign"
                                            //! (amber), UserPicked=2 "you picked" (navy).
                                            Rectangle {
                                                Layout.alignment: Qt.AlignVCenter
                                                implicitWidth: badgeLabel.implicitWidth + 16
                                                implicitHeight: 20
                                                radius: 10
                                                color: model.guessState === 2 ? root.brandNavy
                                                       : (model.guessState === 0 ? "#E7F1E8" : root.bannerBg)
                                                border.width: model.guessState === 1 ? 1 : 0
                                                border.color: root.bannerStroke

                                                StyledTextLabel {
                                                    id: badgeLabel
                                                    anchors.centerIn: parent
                                                    text: model.badgeText
                                                    color: model.guessState === 2 ? "#FFFFFF"
                                                           : (model.guessState === 0 ? "#2F7D4F" : "#9A6A1E")
                                                    font: ui.theme.bodyFont
                                                }
                                            }

                                            //! Choose… opens muse's instrument picker for this part (async; on pick the row
                                            //! updates to "you picked"). 0.21.9: its OWN delegate-local NavigationPanel
                                            //! (chooseNavPanel, order 100 + 2*index + 1) is the row's SECOND Tab stop, after its
                                            //! Name field; muse's own nav-next/prev-panel walks it (no per-button Keys driver).
                                            FlatButton {
                                                id: chooseBtn
                                                text: qsTrc("reprise", "Choose…")

                                                //! 0.27.0: hidden once the row is marked for removal (picking an instrument for
                                                //! a part about to be deleted is pointless) -- the marked bar's Undo takes over.
                                                visible: !model.markedForRemoval

                                                normalColor: root.brandGold
                                                hoverHitColor: root.brandGoldLight

                                                navigation.panel: chooseNavPanel
                                                navigation.order: 0

                                                contentItem: Component {
                                                    StyledTextLabel {
                                                        text: qsTrc("reprise", "Choose…")
                                                        color: root.brandNavyDeep
                                                        font: ui.theme.bodyFont
                                                    }
                                                }

                                                onClicked: confirmModel.chooseInstrument(index)
                                            }

                                            //! 0.29.0 SPLIT control (MOUSE-ONLY -- no NavigationPanel, like Remove, so the per-row
                                            //! Tab stride is untouched). Shown only on a grand-staff part (canSplit == nstaves > 1)
                                            //! that is not marked for removal and not already set to split. Breaks the grand staff
                                            //! back into single-staff parts on Save (notes stay on their staves; cross-staff display
                                            //! is dropped until re-grouped -- the warning below says so).
                                            FlatButton {
                                                id: splitBtn
                                                Layout.alignment: Qt.AlignVCenter
                                                text: qsTrc("reprise", "Split")

                                                visible: model.canSplit && !model.markedForRemoval && !model.splitRequested && model.groupKey === 0

                                                normalColor: root.tabInactive
                                                hoverHitColor: root.cardStroke

                                                contentItem: Component {
                                                    StyledTextLabel {
                                                        text: qsTrc("reprise", "Split")
                                                        color: root.inkStep
                                                        font: ui.theme.bodyFont
                                                    }
                                                }

                                                onClicked: confirmModel.instrumentRows.setSplitRequested(index, true)
                                            }

                                            //! 0.27.0 REMOVE control (MOUSE-ONLY -- deliberately NO NavigationPanel, so the per-row
                                            //! 100+3*index Choose/Name/Short Tab stride and the Cancel/Save base are untouched). A
                                            //! pure-empty ghost (isEmpty) drops on ONE click (no confirm); a part WITH notes enters
                                            //! the two-step confirm bar below instead. >=1-SURVIVOR GUARD: disabled when only one
                                            //! unmarked part remains, so the last survivor can never be marked. Hidden while this
                                            //! row is confirming or already marked (the inline confirm / marked bars take over).
                                            FlatButton {
                                                id: removeBtn
                                                Layout.alignment: Qt.AlignVCenter

                                                visible: !model.markedForRemoval && !instrDelegate.confirmingRemove
                                                enabled: confirmModel.instrumentRows.nonRemovedCount > 1

                                                icon: IconCode.DELETE_TANK
                                                transparent: true
                                                iconColor: root.inkMuted
                                                toolTipTitle: qsTrc("reprise", "Remove this part")

                                                onClicked: {
                                                    if (model.isEmpty) {
                                                        confirmModel.instrumentRows.setMarkedForRemoval(index, true)
                                                    } else {
                                                        instrDelegate.confirmingRemove = true
                                                    }
                                                }
                                            }
                                        }

                                        //! 0.27.0 REMOVE two-step CONFIRM bar (a part WITH notes only): a warning + a destructive
                                        //! Remove and a Cancel, inline/modeless (no popup). Remove marks the row (-> the marked bar
                                        //! below); Cancel returns the row to normal. Shown only while this row is confirming.
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            visible: instrDelegate.confirmingRemove && !model.markedForRemoval

                                            StyledTextLabel {
                                                Layout.fillWidth: true
                                                text: model.measuresWithNotes === 1
                                                      ? qsTrc("reprise", "Contains notes in 1 measure — removing deletes that music")
                                                      : qsTrc("reprise", "Contains notes in %1 measures — removing deletes that music").arg(model.measuresWithNotes)
                                                color: "#9A6A1E"
                                                font: ui.theme.bodyFont
                                                horizontalAlignment: Text.AlignLeft
                                                wrapMode: Text.Wrap
                                            }

                                            FlatButton {
                                                text: qsTrc("reprise", "Remove")

                                                normalColor: "#B5443B"
                                                hoverHitColor: "#9A392F"

                                                contentItem: Component {
                                                    StyledTextLabel {
                                                        text: qsTrc("reprise", "Remove")
                                                        color: "#FFFFFF"
                                                        font: ui.theme.bodyFont
                                                    }
                                                }

                                                onClicked: {
                                                    confirmModel.instrumentRows.setMarkedForRemoval(index, true)
                                                    instrDelegate.confirmingRemove = false
                                                }
                                            }

                                            FlatButton {
                                                text: qsTrc("global", "Cancel")

                                                normalColor: root.tabInactive
                                                hoverHitColor: root.cardStroke

                                                contentItem: Component {
                                                    StyledTextLabel {
                                                        text: qsTrc("global", "Cancel")
                                                        color: root.inkStep
                                                        font: ui.theme.bodyFont
                                                    }
                                                }

                                                onClicked: instrDelegate.confirmingRemove = false
                                            }
                                        }

                                        //! 0.27.0 MARKED bar: the row will be deleted on Save. A note + a REVERSIBLE Undo (available
                                        //! any time before Save -- setMarkedForRemoval(false) restores it). Shown only when marked.
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            visible: model.markedForRemoval

                                            StyledTextLabel {
                                                Layout.fillWidth: true
                                                text: qsTrc("reprise", "Will be removed on Save")
                                                color: "#B5443B"
                                                font.bold: true
                                                horizontalAlignment: Text.AlignLeft
                                            }

                                            FlatButton {
                                                text: qsTrc("reprise", "Undo remove")

                                                normalColor: root.brandNavy
                                                hoverHitColor: root.brandNavyDeep

                                                contentItem: Component {
                                                    StyledTextLabel {
                                                        text: qsTrc("reprise", "Undo remove")
                                                        color: "#FFFFFF"
                                                        font: ui.theme.bodyFont
                                                    }
                                                }

                                                onClicked: confirmModel.instrumentRows.setMarkedForRemoval(index, false)
                                            }
                                        }

                                        //! 0.29.0 GROUPED bar: this part will be fused into a braced grand staff on Save. A note +
                                        //! a reversible Ungroup (clears the whole group, any time before Save). Shown when grouped.
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            visible: model.grouped

                                            StyledTextLabel {
                                                Layout.fillWidth: true
                                                text: qsTrc("reprise", "Will be grouped into a grand staff on Save")
                                                color: root.brandNavyDeep
                                                font.bold: true
                                                horizontalAlignment: Text.AlignLeft
                                            }

                                            FlatButton {
                                                text: qsTrc("reprise", "Ungroup")

                                                normalColor: root.tabInactive
                                                hoverHitColor: root.cardStroke

                                                contentItem: Component {
                                                    StyledTextLabel {
                                                        text: qsTrc("reprise", "Ungroup")
                                                        color: root.inkStep
                                                        font: ui.theme.bodyFont
                                                    }
                                                }

                                                onClicked: confirmModel.instrumentRows.ungroup(index)
                                            }
                                        }

                                        //! 0.29.0 SPLIT bar: this grand staff will be split into single-staff parts on Save. Carries
                                        //! the cross-staff caveat + a reversible Cancel (clears the split, any time before Save).
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 4
                                            visible: model.splitRequested

                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 8

                                                StyledTextLabel {
                                                    Layout.fillWidth: true
                                                    text: qsTrc("reprise", "Will be split into single-staff parts on Save")
                                                    color: root.brandNavyDeep
                                                    font.bold: true
                                                    horizontalAlignment: Text.AlignLeft
                                                }

                                                FlatButton {
                                                    text: qsTrc("global", "Cancel")

                                                    normalColor: root.tabInactive
                                                    hoverHitColor: root.cardStroke

                                                    contentItem: Component {
                                                        StyledTextLabel {
                                                            text: qsTrc("global", "Cancel")
                                                            color: root.inkStep
                                                            font: ui.theme.bodyFont
                                                        }
                                                    }

                                                    onClicked: confirmModel.instrumentRows.setSplitRequested(index, false)
                                                }
                                            }

                                            StyledTextLabel {
                                                Layout.fillWidth: true
                                                text: qsTrc("reprise", "Splitting a grand staff drops any cross-staff note display until the staves are re-grouped.")
                                                color: root.inkMuted
                                                font: ui.theme.bodyFont
                                                horizontalAlignment: Text.AlignLeft
                                                wrapMode: Text.Wrap
                                            }
                                        }

                                        //! 0.21.10 BUG-4 TWO-FIELD STAFF NAMES: "Name in score" (long) + "Short name" on ONE line.
                                        //! The long flexes to fill; the short is narrow -- both scroll horizontally for an
                                        //! arbitrarily long value. Both are auto-filled from the scan + chosen instrument (model
                                        //! side) and REFRESHED on a Choose pick for a field the user hasn't edited; a BLANK short
                                        //! means "use the full name on every system" (part short = long on Save). These are raw
                                        //! TextInputFields (mirroring the Basic-tab bpm field + ConfirmField's white/dark/placeholder
                                        //! styling) so each carries its OWN nav panel (nameNavPanel / shortNavPanel) and holds real
                                        //! Qt focus for Tab. Writes back via setNameInScore / setShortNameInScore (which also latch
                                        //! the per-field dirty flag so an auto-refresh never clobbers a manual edit).
                                        //! 0.27.0: dimmed + disabled when the row is marked for removal (editing the names of a
                                        //! part about to be deleted is pointless; Undo remove re-enables it).
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            enabled: !model.markedForRemoval
                                            opacity: model.markedForRemoval ? 0.45 : 1.0

                                            StyledTextLabel {
                                                Layout.alignment: Qt.AlignVCenter
                                                text: qsTrc("reprise", "Staff name")
                                                color: root.inkMuted
                                                font: ui.theme.bodyFont
                                                horizontalAlignment: Text.AlignLeft
                                            }

                                            TextInputField {
                                                id: nameInScoreField
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 80

                                                currentText: model.nameInScore

                                                onTextEdited: function(newTextValue) {
                                                    confirmModel.instrumentRows.setNameInScore(index, newTextValue)
                                                }

                                                navigation.panel: nameNavPanel
                                                navigation.order: 0

                                                Binding { target: nameInScoreField.background; property: "color"; value: "#FFFFFF" }
                                                Binding { target: nameInScoreField.inputField; property: "color"; value: "#2A2E3F" }
                                                Binding { target: nameInScoreField.inputField; property: "placeholderTextColor"; value: "#B9B2A0" }
                                            }

                                            StyledTextLabel {
                                                Layout.alignment: Qt.AlignVCenter
                                                Layout.leftMargin: 4
                                                text: qsTrc("reprise", "Short name")
                                                color: root.inkMuted
                                                font: ui.theme.bodyFont
                                                horizontalAlignment: Text.AlignLeft
                                            }

                                            TextInputField {
                                                id: shortNameInScoreField
                                                Layout.preferredWidth: 96

                                                currentText: model.shortNameInScore

                                                onTextEdited: function(newTextValue) {
                                                    confirmModel.instrumentRows.setShortNameInScore(index, newTextValue)
                                                }

                                                navigation.panel: shortNavPanel
                                                navigation.order: 0

                                                Binding { target: shortNameInScoreField.background; property: "color"; value: "#FFFFFF" }
                                                Binding { target: shortNameInScoreField.inputField; property: "color"; value: "#2A2E3F" }
                                                Binding { target: shortNameInScoreField.inputField; property: "placeholderTextColor"; value: "#B9B2A0" }
                                            }
                                        }
                                    }
                                }
                                }
                            }
                        }
                    }
                }
            }   // bodyColumn
            }   // bodyFlick

            // ===== Footer (cream) =====
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: footerRow.implicitHeight + 28

                color: root.cardFooter

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: root.cardStroke
                }

                RowLayout {
                    id: footerRow

                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
                    anchors.topMargin: 14
                    anchors.bottomMargin: 14
                    spacing: 12

                    Item { Layout.fillWidth: true }

                    //! Cancel = NAVY (increment-1 stub: dismiss without applying).
                    FlatButton {
                        id: cancelButton
                        text: qsTrc("global", "Cancel")

                        normalColor: root.brandNavy
                        hoverHitColor: root.brandNavyDeep

                        //! 0.21.9 Tab navigation (#5): the last stop in the Instrument Names tab's Tab cycle, its own panel
                        //! (navCancel, order 100 + 2*count + 1). Gated on that tab so Escape-only Cancel behaviour on the other
                        //! tabs is untouched; still mouse-clickable everywhere. muse's own nav walks it -- no per-button Keys.
                        navigation.panel: navCancel
                        navigation.order: 0

                        contentItem: Component {
                            StyledTextLabel {
                                text: qsTrc("global", "Cancel")
                                color: "#FFFFFF"
                                font: ui.theme.bodyFont
                            }
                        }

                        onClicked: {
                            confirmModel.cancel()
                            root.hide()
                        }
                    }

                    //! Save and Continue = GOLD (the spec's primary action; apply is still a stub this increment, then close).
                    FlatButton {
                        id: saveButton
                        text: qsTrc("reprise", "Save and Continue")

                        normalColor: root.brandGold
                        hoverHitColor: root.brandGoldLight

                        //! 0.21.9 Tab navigation (#5): in the Instrument Names tab's Tab cycle right after the last row's Choose,
                        //! its own panel (navSave, order 100 + 2*count). Gated on that tab; still mouse-clickable (and the primary
                        //! action) everywhere. muse's own nav-next/prev-panel walks it -- no per-button Keys driver.
                        navigation.panel: navSave
                        navigation.order: 0

                        contentItem: Component {
                            StyledTextLabel {
                                text: qsTrc("reprise", "Save and Continue")
                                color: root.brandNavyDeep
                                font: ui.theme.bodyFont
                            }
                        }

                        onClicked: {
                            confirmModel.applyAndContinue()
                            root.hide()
                        }
                    }
                }
            }
        }
    }
}
