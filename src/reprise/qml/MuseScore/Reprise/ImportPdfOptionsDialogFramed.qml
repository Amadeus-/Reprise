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

import Muse.Ui
import Muse.UiComponents

import MuseScore.Reprise

//! NOTE: 0.22.22 FRAMELESS Reprise Import-Scan intake dialog. This is the branded-card sibling of the ORIGINAL native
//! ImportPdfOptionsDialog.qml (kept intact beside it): it carries the IDENTICAL properties, header/controls layout,
//! submit()/dismiss() contract and --test offscreen-capture wiring, so the controller (importpdfcontroller.cpp) and the
//! dev capture-import-dialog path drive it exactly as before. The ONLY difference is the chrome: instead of a native
//! OS-framed window this is a FRAMELESS window hosting the shared RepriseDialogSurface (Material-elevation drop shadow +
//! 1px hairline) under a branded navy header, matching Reprise's other four frameless dialogs (Confirm/Feedback/Progress/
//! Error). A runtime pref (reprise/ui/importPdfOptionsFrameless, default true) chooses THIS file vs the native one at the
//! URI registration in reprisemodule.cpp, so the native dialog is restorable by flipping the pref + relaunch -- NO rebuild.
//!
//! The BODY card uses the APP THEME background (not the Confirm dialog's fixed cream) so every theme-driven control
//! (radios, checkboxes, dropdown, text field, labels) stays correct + legible in BOTH light and dark themes with no
//! per-control restyle; the floating-surface chrome (shadow + hairline) + the navy brand header are what carry the
//! Reprise look here. The frameless window loses the native title bar, so the navy header re-implements the drag-to-move
//! (mirroring ImportConfirmDialog's headerDrag idiom). The native dialog was NOT resizable, so no resize is added.
//! REPRISE DIVERGENCE (src\reprise).
StyledDialogView {
    id: root

    //! Set from the opening UriQuery params. "tier" is the controller's pre-selected quality (200/300/400, already
    //! snapped); "matched" is true when it came from a successful auto-detect (drives the badge + the "why" caption).
    property string pages: "all"
    property int tier: 300
    property bool matched: false

    //! True when the picked file is an image (not a PDF): the controller derives this from the file extension. When set,
    //! the recognition-quality tier is always hidden (an image has no PDF resolution to pick); submit() keeps the
    //! seeded default tier 300. The tier is shown for ALL PDFs (it drives PDF rasterization).
    property bool isImage: false

    //! Whether the page-range controls (the instruction label + the "Pages:" row) are shown. The controller decides this
    //! (single source of truth, also logged): shown for a multi-page PDF or a multi-frame TIFF; HIDDEN for a single image
    //! and for a confidently-single-page PDF. When hidden, submit() defaults pages to "all".
    property bool showPageRange: true

    //! Read-only header fields, all passed by the controller. fileName is the picked file's FULL native path (e.g.
    //! C:\Dev\...\x.png on Windows -- the complete absolute path incl. the drive letter, in platform separator form).
    //! pageCount is the frame count for an image, or the byte-scan page count for a PDF (0 == unknown). pdfConfident is
    //! true only when the PDF page count was determined with certainty -- when false the header shows "multiple" rather
    //! than a guessed number, so a wrong count is never displayed.
    property string fileName: ""
    property int pageCount: 0
    property bool pdfConfident: false

    //! Native pixel dimensions of an image input (0 for a PDF or when the dimensions could not be read), plus the
    //! embedded DPI when the image file actually carries resolution metadata (0 == none present). embeddedDpi > 0 is a
    //! genuine value read from the file's bytes (PNG pHYs / JPEG JFIF-EXIF / TIFF IFD / BMP DIB); when it is 0 the
    //! resolution line still shows a value using the labelled "assumed" default (never a silently-invented measurement).
    //! The resolution line is shown for ANY image (single or multi-frame), never a PDF.
    property int imageWidth: 0
    property int imageHeight: 0
    property int embeddedDpi: 0

    //! DPI shown (labelled "assumed") when an image carries no real resolution metadata, for EVERY image type. Mirrors the
    //! C++ DEFAULT_IMAGE_DPI; the user prefers a shown value over a blank, and for images DPI is informational (Audiveris
    //! uses native pixels). "assumed" is deliberately distinct from the PDF path's "default" (a real applied tier setting).
    readonly property int defaultDpi: 300

    //! The PDF's detected native resolution (raw, un-snapped) that drove the tier match; shown in the "why" caption
    //! when matched. 0/absent for an image or when nothing was detected.
    property int detectedDpi: 0

    //! "Options" panel data + values (see the Options disclosure below). languagesJson is a JSON array of {code, name}
    //! the controller builds in C++ from the installed tessdata packs (QML cannot enumerate files; 'osd' is excluded).
    //! The master + sub-option values are seeded from the controller defaults and returned by submit(), then wired to
    //! Audiveris. Defaults mirror Audiveris's own (text on, eng, chords off, lyrics below), so the default run is
    //! unchanged. Text/OCR applies to every scan, so the panel appears in BOTH the single-image and the PDF states.
    property string languagesJson: "[]"
    property bool recognizeText: true
    property string language: "eng"
    property bool chordSymbols: false
    property bool lyricsAboveStaff: false

    //! The Options disclosure is DEFAULT COLLAPSED so the dialog is no taller by default.
    property bool optionsExpanded: false

    //! {text, value} model for the language dropdown (friendly display name -> Tesseract code), parsed from
    //! languagesJson. Never empty -- falls back to English so the dropdown always has at least one entry.
    readonly property var languageModel: {
        var out = []
        try {
            var arr = JSON.parse(root.languagesJson)
            for (var i = 0; i < arr.length; ++i) {
                out.push({ "text": arr[i].name, "value": arr[i].code })
            }
        } catch (e) {
        }
        if (out.length === 0) {
            out.push({ "text": qsTrc("reprise", "English"), "value": "eng" })
        }
        return out
    }

    //! Size the Text-language dropdown (in the Options panel) to its content -- the widest option measured in the body
    //! font plus the StyledDropdown chrome (12px left margin + 6px icon spacing + chevron glyph + 8px right margin = 26px
    //! fixed) -- matching the tight Preferences language dropdowns (RepriseTextRecognitionSection) rather than a fixed
    //! width. Recomputed whenever the derived languageModel changes; seeded in Component.onCompleted below.
    TextMetrics {
        id: optionMetrics
        font.family: ui.theme.bodyFont.family
        font.pixelSize: ui.theme.bodyFont.pixelSize
    }

    TextMetrics {
        id: chevronMetrics
        font.family: ui.theme.iconsFont.family
        font.pixelSize: ui.theme.iconsFont.pixelSize
        text: String.fromCharCode(IconCode.SMALL_ARROW_DOWN)
    }

    property int languageDropdownWidth: 0

    function recomputeLanguageDropdownWidth() {
        var textWidth = 0
        for (var i = 0; i < root.languageModel.length; ++i) {
            optionMetrics.text = root.languageModel[i].text
            textWidth = Math.max(textWidth, optionMetrics.advanceWidth)
        }
        root.languageDropdownWidth = Math.ceil(textWidth) + Math.ceil(chevronMetrics.advanceWidth) + 26
    }

    onLanguageModelChanged: root.recomputeLanguageDropdownWidth()

    //! Brand palette for the navy header (fixed brand colors, independent of the app theme -- the header is its own navy
    //! strip above the themed body, exactly like a branded title bar).
    readonly property color brandNavy: "#23264A"
    readonly property color brandNavyDeep: "#191C38"
    readonly property color brandGold: "#C9A24B"
    readonly property color brandCream: "#EFE7D6"

    objectName: "ImportPdfOptionsDialog"

    title: qsTrc("reprise", "Import Scan")

    //! Inner card body width 440 (matches the native dialog) + 16px padding each side -> 472 content width.
    contentWidth: 472
    contentHeight: mainColumn.implicitHeight

    //! FLOATING-SURFACE CHROME: a transparent gutter for the shared RepriseDialogSurface's drop shadow (the window grows
    //! by 2*margins each dimension); the base background is neutralized below so the gutter is see-through. 4px matches the
    //! lightened directional shadow the other frameless dialogs settled on (0.21.17).
    margins: 4

    modal: true
    frameless: true
    closeOnEscape: true

    //! Neutralize the muse base dialog background so ONLY the RepriseDialogSurface card paints (transparent fill + no
    //! border), leaving the margins gutter see-through for the shadow. (StyledDialogView exposes `background` as
    //! contentBackground.)
    Binding { target: root.background; property: "color"; value: "transparent" }
    Binding { target: root.background; property: "border.width"; value: 0 }

    //! REPRISE_TEST_MODE: open with NO focus activation -- WindowView::showView() (windowview.cpp) then sets
    //! Qt::WindowDoesNotAcceptFocus BEFORE the first show and skips its post-show forceActiveFocus(), so a headless --test
    //! instance never raises this dialog or steals the user's foreground. Default (activate as normal) outside test mode.
    //! REPRISE DIVERGENCE (src\reprise).
    openPolicies: repriseTest.active ? WindowView.NoActivateFocus : WindowView.Default

    //! Headless-capture window-suppression flag (see reprisetestmode.h + the Component.onCompleted below).
    RepriseTestMode {
        id: repriseTest
    }

    //! REPRISE_TEST_MODE: pin this dialog's window off any physical screen for its whole life. WindowView::showView()
    //! (windowview.cpp doOpen) sets the centred geometry and shows the window on the SAME synchronous call stack, emitting
    //! opened() only AFTER the show -- so moving it offscreen in onOpened alone lands too late (a one-frame centre flash).
    //! Clamping on the window's OWN x/y change instead fires the instant showView's setGeometry moves it on-screen and yanks
    //! it straight back to -32000, so it is never left centred. The CONTENT stays visible: this dialog MUST render for the
    //! software-backend grab (capture-import-dialog). Pinned for the process lifetime (test mode is constant). REPRISE
    //! DIVERGENCE (src\reprise).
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

    Component.onCompleted: {
        root.recomputeLanguageDropdownWidth()

        //! REPRISE_TEST_MODE (headless MCP capture): keep this top-level fork window off the user's screen while it stays
        //! logically shown + exposed so the software-backend QQuickWindow grab (capture-import-dialog) still renders it. The
        //! offscreen park (reinforced by the x/y clamp above) is what guarantees it is never seen; opacity 0 is a harmless belt.
        //! Mirrors the hidden main window (startupwindowmodel.cpp) for the window class that hook does not cover. REPRISE
        //! DIVERGENCE (src\reprise).
        if (repriseTest.active && root.window) {
            root.window.opacity = 0
            root.window.x = -32000
            root.window.y = -32000

            //! Frameless/per-pixel-alpha: window opacity is a no-op, so hide the content item outright (never paints a frame).
            //! The capture-import-dialog grab re-enables it for the grab only (importpdfcontroller.cpp).
            if (root.contentItem) {
                root.contentItem.visible = false
            }
        }
    }

    //! The quality tier the control is currently on. Seeded by snapping the incoming "tier" (defensive: a stored
    //! free-form scanResolution like 350 must map to the nearest tier, never be assumed to already be 200/300/400).
    property int selectedTier: root.snapTier(root.tier)

    //! The tier the auto-detect matched to; the badge is pinned here regardless of what the user later picks.
    readonly property int detectedTier: root.snapTier(root.tier)

    //! The resolution line is shown for any image whose native pixel dimensions were read; never for a PDF.
    readonly property bool showResolution: root.isImage && root.imageWidth > 0 && root.imageHeight > 0

    //! The page-count value for the header. Never a guessed number: an image with an unknown frame count, or a PDF whose
    //! count is not confident, reads "multiple".
    readonly property string pagesText: {
        if (root.isImage) {
            return root.pageCount >= 1 ? root.pageCount.toString() : qsTrc("reprise", "multiple")
        }
        return (root.pdfConfident && root.pageCount >= 1) ? root.pageCount.toString() : qsTrc("reprise", "multiple")
    }

    //! The resolution line text: native pixel dimensions, always followed by a dpi value for consistency across every
    //! file type. A measured dpi (embeddedDpi > 0) shows plainly as the file's true embedded value (NOT snapped to a
    //! 200/300/400 tier -- images are not tiered); when none is present, the labelled "assumed" default makes clear it is
    //! a guess, not a measurement. Identical treatment for PNG/JPG/TIFF/BMP/GIF.
    readonly property string resolutionText: {
        var base = qsTrc("reprise", "%1 x %2 px (native)").arg(root.imageWidth).arg(root.imageHeight)
        if (root.embeddedDpi > 0) {
            base += " " + qsTrc("reprise", "(~%1 dpi)").arg(root.embeddedDpi)
        } else {
            base += " " + qsTrc("reprise", "(~%1 dpi, assumed)").arg(root.defaultDpi)
        }
        return base
    }

    readonly property var tierOptions: [
        { "value": 200, "title": qsTrc("reprise", "Faster (200 dpi)"), "subtitle": qsTrc("reprise", "Quicker, less detail") },
        { "value": 300, "title": qsTrc("reprise", "Standard (300 dpi)"), "subtitle": qsTrc("reprise", "Recommended for most scores") },
        { "value": 400, "title": qsTrc("reprise", "Best (400 dpi)"), "subtitle": qsTrc("reprise", "Slower, most detail") }
    ]

    //! Nearest of {200, 300, 400} to an arbitrary value (mirrors the C++ snapToTier()).
    function snapTier(value) {
        var tiers = [200, 300, 400]
        var best = tiers[0]
        var bestDist = Math.abs(value - best)
        for (var i = 1; i < tiers.length; ++i) {
            var dist = Math.abs(value - tiers[i])
            if (dist < bestDist) {
                bestDist = dist
                best = tiers[i]
            }
        }
        return best
    }

    function submit() {
        var typedPages = pagesField.currentText.trim()
        root.ret = {
            errcode: 0,
            value: {
                "accepted": true,
                "pages": typedPages.length > 0 ? typedPages : "all",
                "dpi": root.selectedTier,
                "recognizeText": root.recognizeText,
                "language": root.language,
                "chordSymbols": root.chordSymbols,
                "lyricsAboveStaff": root.lyricsAboveStaff
            }
        }
        root.hide()
    }

    function dismiss() {
        root.ret = { errcode: 0, value: { "accepted": false } }
        root.hide()
    }

    onNavigationActivateRequested: {
        pagesField.navigation.requestActive()
    }

    RepriseDialogSurface {
        id: surface

        anchors.fill: parent

        //! Themed body card (not the Confirm dialog's fixed cream): the floating-surface shadow + hairline are what brand
        //! this, while the inner theme-driven controls stay legible in light AND dark. The navy header strip sits on top.
        cardColor: ui.theme.backgroundPrimaryColor
        strokeColor: ui.theme.strokeColor

        Column {
            id: mainColumn

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            spacing: 0

            // ===== Branded navy header (re-implements the lost native title bar: drag-to-move + close X) =====
            Rectangle {
                id: header

                width: parent.width
                height: 60

                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#2A2E54" }
                    GradientStop { position: 1.0; color: root.brandNavyDeep }
                }

                //! Title-bar drag handle (frameless window): declared first so it sits below the X in z-order. Mirrors
                //! ImportConfirmDialog's headerDrag. No position memory is kept (the native options dialog remembered none;
                //! it centred on each open), so this is an in-session drag only.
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
                            text: qsTrc("reprise", "Import Scan")
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                            horizontalAlignment: Text.AlignLeft
                        }
                    }

                    //! Slack-eating spacer: pushes the close-X to the header's right edge (the explicit-spacer idiom proven
                    //! in the Confirm/Feedback headers, where a nested Layout.alignment was silently ignored).
                    Item { Layout.fillWidth: true }

                    // Header close X -> cancels the dialog (accepted:false), exactly like Cancel / Escape.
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
                            onClicked: root.dismiss()
                        }
                    }
                }
            }

            //! Top padding above the body controls.
            Item { width: 1; height: 16 }

            // ===== Body: the SAME controls the native dialog shows (header fields / page range / tiers / Options / buttons) =====
            Column {
                id: content

                x: 16
                width: parent.width - 32
                spacing: 12

                //! Read-only header, shown on every import (file name, page count, and -- for images -- native resolution).
                //! The whole line mutes the default fontPrimaryColor at opacity 0.6 -- the SAME idiom this dialog's other
                //! secondary text uses (the page-range hint + the tier subtitles) -- so it reads as a muted gray AND flips
                //! correctly in BOTH light and dark themes (fontPrimaryColor is #111132 light / #EBEBEB dark). Deliberately
                //! NOT ui.theme.fontSecondaryColor: in muse that token is #FFFFFF in the LIGHT theme (it is meant for text on
                //! dark/accent surfaces), so on this light body card it rendered near-invisible -- the bug an earlier build
                //! hit. An even earlier build bound ui.theme.fontColor, which is not a real theme token at all and resolved
                //! to a fixed black that stayed dark and near-illegible in the dark theme. The read-only signal comes from
                //! the layout (no input control + the separator below) plus this muted secondary shade.
                Column {
                    id: fileHeader

                    width: parent.width
                    spacing: 2

                    StyledTextLabel {
                        width: parent.width

                        text: qsTrc("reprise", "File: %1").arg(root.fileName)
                        opacity: 0.6
                        horizontalAlignment: Text.AlignLeft
                        wrapMode: Text.Wrap
                    }

                    StyledTextLabel {
                        width: parent.width

                        text: qsTrc("reprise", "Pages: %1").arg(root.pagesText)
                        opacity: 0.6
                        horizontalAlignment: Text.AlignLeft
                    }

                    StyledTextLabel {
                        width: parent.width

                        visible: root.showResolution

                        text: qsTrc("reprise", "Resolution: %1").arg(root.resolutionText)
                        opacity: 0.6
                        horizontalAlignment: Text.AlignLeft
                        wrapMode: Text.Wrap
                    }
                }

                SeparatorLine {
                    //! Hidden in the single-image state (isImage with the page range hidden): there is no settable control
                    //! below, so no header/controls divider is wanted. Shown for a PDF (the tiers + page range sit below it)
                    //! and for a multi-page TIFF (the page range sits below it).
                    visible: !(root.isImage && !root.showPageRange)
                }

                StyledTextLabel {
                    width: parent.width

                    //! Page-range instruction: shown for a PDF or a multi-frame TIFF; hidden for a single-page image.
                    visible: root.showPageRange

                    text: qsTrc("reprise", "Please enter the range of pages to open from this scan.")
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }

                Row {
                    width: parent.width
                    spacing: 8

                    //! Page-range picker: shown for a PDF or a multi-frame TIFF; hidden for a single-page image (treated as one
                    //! page; submit() defaults pages to "all").
                    visible: root.showPageRange

                    StyledTextLabel {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTrc("reprise", "Pages:")
                    }

                    TextInputField {
                        id: pagesField

                        width: 160

                        currentText: root.pages
                        hint: qsTrc("reprise", "all, 1-5, 1,3,8")

                        navigation.panel: navPanel
                        navigation.order: 1
                        navigation.accessible.name: qsTrc("reprise", "Pages") + " " + pagesField.currentText

                        onTextChanged: function(newTextValue) {
                            pagesField.currentText = newTextValue
                        }

                        //! Escape while the Pages field has focus must cancel the whole dialog, exactly like clicking Cancel.
                        //! TextInputField consumes Escape itself (defocuses + emits escaped()) and never lets it reach the
                        //! dialog's NavigationSection, so the StyledDialogView closeOnEscape path alone would be swallowed here --
                        //! hence this explicit hook. For any OTHER focus (tier radios, buttons, nothing) Escape still reaches the
                        //! section and closeOnEscape (default true) cancels it; this covers the field-focused case. Same idiom as
                        //! SelectMeasuresCountDialog's onEscaped.
                        onEscaped: {
                            root.dismiss()
                        }
                    }

                    StyledTextLabel {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTrc("reprise", "(e.g. all, 1-5, 1,3,8)")
                        opacity: 0.6
                    }
                }

                StyledTextLabel {
                    width: parent.width

                    //! Recognition-quality label: PDF-only (an image has no PDF resolution to pick). Hidden for an image.
                    visible: !root.isImage

                    text: qsTrc("reprise", "Recognition quality")
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }

                RadioButtonGroup {
                    id: tierGroup

                    //! Recognition-quality tier picker: PDF-only; hidden for any image (submit() keeps the default 300).
                    visible: !root.isImage

                    width: parent.width
                    spacing: 10
                    orientation: ListView.Vertical

                    model: root.tierOptions

                    delegate: Item {
                        id: tierItem

                        required property var modelData
                        required property int index

                        width: tierGroup.width
                        height: Math.max(tierRadio.height, badgeRect.height)

                        readonly property bool isMatchedTier: root.matched && tierItem.modelData.value === root.detectedTier
                        //! The auto-chosen tier when detection FAILED (no real match) -> gets a neutral "Default" badge. detectedTier
                        //! here is the snapped preselect (now Standard/300 on a miss), so the badge pins to the pre-selected row.
                        readonly property bool isDefaultTier: !root.matched && tierItem.modelData.value === root.detectedTier

                        //! True on the ONE row that carries the auto-selection badge (a real match OR the no-detect preselect). Drives
                        //! badge visibility and tells the subtitle to yield its right edge to the badge (and elide) only on this row.
                        readonly property bool hasBadge: tierItem.isMatchedTier || tierItem.isDefaultTier

                        //! The badge caption: the long "Matched to your scan (~N dpi)" on a real detect (N == detectedDpi), the short
                        //! "Matched to your scan" when matched without a dpi, or the neutral "Default" on a no-detect preselect.
                        readonly property string badgeText: tierItem.isMatchedTier
                            ? (root.detectedDpi > 0
                                ? qsTrc("reprise", "Matched to your scan (~%1 dpi)").arg(root.detectedDpi)
                                : qsTrc("reprise", "Matched to your scan"))
                            : qsTrc("reprise", "Default")

                        RoundedRadioButton {
                            id: tierRadio

                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter

                            checked: root.selectedTier === tierItem.modelData.value
                            text: tierItem.modelData.title

                            navigation.panel: navPanel
                            navigation.order: 2 + tierItem.index
                            navigation.accessible.name: tierItem.modelData.title + ". " + tierItem.modelData.subtitle
                                + (tierItem.hasBadge ? ". " + tierItem.badgeText : "")

                            onToggled: root.selectedTier = tierItem.modelData.value
                        }

                        //! Inline auto-selection badge, pinned to the RIGHT edge of the row so it ALWAYS fits the fixed-width dialog:
                        //! the badge keeps its full implicit width (never clips, never widens the dialog) and the subtitle to its left
                        //! elides into whatever space is left. Accent-filled for a real match; a neutral outlined chip for the
                        //! no-detect "Default" preselect. Hidden on the two non-selected tiers.
                        Rectangle {
                            id: badgeRect

                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter

                            visible: tierItem.hasBadge
                            radius: 3
                            color: tierItem.isMatchedTier ? ui.theme.accentColor : ui.theme.buttonColor
                            border.width: tierItem.isMatchedTier ? 0 : 1
                            border.color: ui.theme.strokeColor
                            height: badgeLabel.implicitHeight + 4
                            width: badgeLabel.implicitWidth + 12

                            StyledTextLabel {
                                id: badgeLabel

                                anchors.centerIn: parent

                                text: tierItem.badgeText
                                color: tierItem.isMatchedTier ? "#FFFFFF" : ui.theme.fontPrimaryColor
                                opacity: tierItem.isMatchedTier ? 1.0 : 0.6
                            }
                        }

                        //! Tier subtitle, between the radio and the badge. On the badged row its right edge stops at the badge and it
                        //! elides; on the other rows it runs to the dialog edge. This is what keeps the long matched badge from
                        //! widening the dialog -- the subtitle yields space, the badge never does.
                        StyledTextLabel {
                            id: subtitleLabel

                            anchors.left: tierRadio.right
                            anchors.leftMargin: 8
                            anchors.right: tierItem.hasBadge ? badgeRect.left : parent.right
                            anchors.rightMargin: tierItem.hasBadge ? 8 : 0
                            anchors.verticalCenter: parent.verticalCenter

                            text: tierItem.modelData.subtitle
                            opacity: 0.6
                            elide: Text.ElideRight
                            horizontalAlignment: Text.AlignLeft
                        }
                    }
                }

                //! ===== "Options" disclosure: recognition controls, present in BOTH the single-image and PDF states =====
                //! Collapsed by default (so the dialog is no taller by default); a smooth height/opacity animation reveals a
                //! master toggle ("Recognize text & lyrics") with indented sub-options (language, chord symbols, lyrics-above)
                //! that grey out when the master is off. Wired to Audiveris per-import via submit() -> the controller ->
                //! AudiverisRunner. The chevron rotates; clicking anywhere on the header row toggles the panel.
                Column {
                    id: optionsSection

                    width: parent.width
                    spacing: 8

                    //! Header is an Item (not a Row) so the full-width MouseArea can fill it without clashing with a positioner.
                    Item {
                        id: optionsHeader

                        width: parent.width
                        height: optionsHeaderRow.implicitHeight

                        Row {
                            id: optionsHeaderRow

                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 6

                            StyledIconLabel {
                                id: discIcon

                                anchors.verticalCenter: parent.verticalCenter

                                iconCode: IconCode.SMALL_ARROW_DOWN
                                //! Points right when collapsed, down when expanded; the rotation animates for a smooth disclosure.
                                rotation: root.optionsExpanded ? 0 : -90
                                font.pixelSize: 12

                                Behavior on rotation {
                                    NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
                                }
                            }

                            StyledTextLabel {
                                anchors.verticalCenter: parent.verticalCenter

                                text: qsTrc("reprise", "Options")
                                font.bold: true
                                horizontalAlignment: Text.AlignLeft
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.optionsExpanded = !root.optionsExpanded
                        }
                    }

                    //! Animated reveal: the container's height tracks its content's implicitHeight when expanded (0 when
                    //! collapsed). Because the dialog's contentHeight binds to mainColumn.implicitHeight, animating this height
                    //! makes the whole dialog window resize smoothly rather than snapping. clip hides the content mid-animation.
                    Item {
                        id: optionsReveal

                        width: parent.width
                        clip: true

                        height: root.optionsExpanded ? optionsContent.implicitHeight : 0
                        opacity: root.optionsExpanded ? 1 : 0
                        visible: height > 0

                        Behavior on height {
                            NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
                        }
                        Behavior on opacity {
                            NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
                        }

                        Column {
                            id: optionsContent

                            width: parent.width
                            spacing: 10

                            //! Master toggle (default ON). When OFF the sub-options below grey out (enabled bound to it) and
                            //! the import runs notes-only (Audiveris useOCR=false).
                            Row {
                                width: parent.width
                                spacing: 6

                                CheckBox {
                                    id: masterCheck

                                    anchors.verticalCenter: parent.verticalCenter

                                    text: qsTrc("reprise", "Recognize text & lyrics")
                                    checked: root.recognizeText

                                    navigation.panel: navPanel
                                    navigation.order: 10
                                    navigation.accessible.name: qsTrc("reprise", "Recognize text and lyrics")

                                    onClicked: root.recognizeText = !root.recognizeText
                                }
                            }

                            //! Indented sub-options (greyed when the master is off).
                            Column {
                                id: subOptions

                                x: 26
                                width: parent.width - 26
                                spacing: 10

                                Row {
                                    width: parent.width
                                    spacing: 8

                                    StyledTextLabel {
                                        anchors.verticalCenter: parent.verticalCenter

                                        text: qsTrc("reprise", "Text language")
                                        opacity: root.recognizeText ? 1.0 : ui.theme.itemOpacityDisabled
                                    }

                                    StyledDropdown {
                                        id: languageDropdown

                                        anchors.verticalCenter: parent.verticalCenter

                                        //! Content-measured width (see root.languageDropdownWidth) + slim h:24 to match the
                                        //! tight Preferences language dropdowns; the muse StyledDropdown defaults to 30px tall
                                        //! with a fixed width, which overpadded this control. height is a plain root property
                                        //! whose content fills it, so this is overridable app-side with no muse edit.
                                        width: root.languageDropdownWidth
                                        height: 24
                                        enabled: root.recognizeText

                                        model: root.languageModel
                                        currentIndex: {
                                            var idx = indexOfValue(root.language)
                                            return idx >= 0 ? idx : 0
                                        }

                                        navigation.panel: navPanel
                                        navigation.order: 11

                                        onActivated: function(index, value) {
                                            root.language = value
                                        }
                                    }
                                }

                                CheckBox {
                                    id: chordCheck

                                    width: parent.width
                                    enabled: root.recognizeText

                                    text: qsTrc("reprise", "Also detect chord symbols")
                                    checked: root.chordSymbols

                                    navigation.panel: navPanel
                                    navigation.order: 12

                                    onClicked: root.chordSymbols = !root.chordSymbols
                                }

                                Row {
                                    width: parent.width
                                    spacing: 6

                                    CheckBox {
                                        id: lyricsAboveCheck

                                        anchors.verticalCenter: parent.verticalCenter

                                        enabled: root.recognizeText

                                        text: qsTrc("reprise", "Lyrics appear above the staff (uncommon)")
                                        checked: root.lyricsAboveStaff

                                        navigation.panel: navPanel
                                        navigation.order: 13

                                        onClicked: root.lyricsAboveStaff = !root.lyricsAboveStaff
                                    }
                                }
                            }
                        }
                    }
                }

                ButtonBox {
                    id: buttonBox

                    width: parent.width

                    navigationPanel.section: root.navigationSection
                    navigationPanel.order: 3

                    FlatButton {
                        text: qsTrc("global", "Cancel")

                        buttonRole: ButtonBoxModel.RejectRole
                        buttonId: ButtonBoxModel.CustomButton + 1

                        onClicked: root.dismiss()
                    }

                    FlatButton {
                        text: qsTrc("global", "OK")
                        accentButton: true

                        buttonRole: ButtonBoxModel.AcceptRole
                        buttonId: ButtonBoxModel.CustomButton + 2

                        onClicked: root.submit()
                    }
                }
            }

            //! Bottom padding below the buttons.
            Item { width: 1; height: 16 }
        }
    }

    NavigationPanel {
        id: navPanel

        name: "ImportPdfOptions"
        section: root.navigationSection
        order: 1
        direction: NavigationPanel.Vertical
    }
}
