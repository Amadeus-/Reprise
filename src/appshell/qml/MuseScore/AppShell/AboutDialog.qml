/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021-2024 MuseScore Limited and others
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

import MuseScore.AppShell

StyledDialogView {
    id: root

    title: qsTrc("appshell/about", "About Reprise")

    contentHeight: content.implicitHeight
    contentWidth: 400

    margins: 40

    AboutModel {
        id: aboutModel
    }

    ColumnLayout {
        id: content

        anchors.fill: parent
        spacing: 18

        Image {
            id: logo
            Layout.alignment: Qt.AlignHCenter

            source: "resources/titlebar-mark.svg"
            sourceSize: Qt.size(200, 200)
            Layout.preferredWidth: 100
            Layout.preferredHeight: 100
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true

            MouseArea {
                anchors.fill: parent

                property int clickCount: 0

                onClicked: {
                    clickCount++

                    if (clickCount % 3 == 0) {
                        aboutModel.toggleDevMode()
                    }
                }
            }
        }

        StyledTextLabel {
            Layout.alignment: Qt.AlignHCenter
            text: qsTrc("appshell/about", "Version: %1").arg(aboutModel.museScoreVersion())
            font: ui.theme.bodyBoldFont
        }

        StyledTextLabel {
            Layout.fillWidth: true

            text: qsTrc("appshell/about", "Build date: %1")
                  .arg(aboutModel.museScoreBuildDateTime())

            wrapMode: Text.WordWrap
            maximumLineCount: 2
        }

        StyledTextLabel {
            Layout.fillWidth: true
            text: {
                let repriseUrl = "https://github.com/Amadeus-/Reprise"

                //: %1 will be a link reading "Github" to the Reprise GitHub repository
                return qsTrc("appshell/about", "Visit %1 for new versions and more information.")
                       .arg(`<a href="${repriseUrl}">Github</a>`)
            }
            wrapMode: Text.WordWrap
            maximumLineCount: 2
        }

        Column {
            spacing: 4
            Layout.fillWidth: true

            StyledTextLabel {
                width: parent.width
                horizontalAlignment: Text.AlignLeft
                text: qsTrc("appshell/about", "Components")
                font: ui.theme.bodyBoldFont
            }

            StyledTextLabel {
                width: parent.width
                horizontalAlignment: Text.AlignLeft
                //: %1 is a link reading "Qt", %2 is the version number (plain text)
                text: qsTrc("appshell/about", "%1 %2")
                      .arg('<a href="https://www.qt.io">Qt</a>')
                      .arg(aboutModel.qtVersion())
            }

            StyledTextLabel {
                width: parent.width
                horizontalAlignment: Text.AlignLeft
                //: %1 is a link reading "MuseScore Studio"
                text: qsTrc("appshell/about", "Built on %1 5.0")
                      .arg('<a href="https://github.com/musescore/MuseScore">MuseScore Studio</a>')
            }

            StyledTextLabel {
                width: parent.width
                horizontalAlignment: Text.AlignLeft
                text: {
                    let audiverisLink = '<a href="https://github.com/Audiveris/audiveris">Audiveris</a>'

                    //: %1 is a link reading "Audiveris", %2 (where present) is the version number (plain text)
                    return aboutModel.audiverisVersion.length > 0
                           ? qsTrc("appshell/about", "%1 %2").arg(audiverisLink).arg(aboutModel.audiverisVersion)
                           : (aboutModel.componentsProbed
                              ? qsTrc("appshell/about", "%1: not detected").arg(audiverisLink)
                              : qsTrc("appshell/about", "%1: checking...").arg(audiverisLink))
                }
            }

            StyledTextLabel {
                width: parent.width
                horizontalAlignment: Text.AlignLeft
                text: {
                    let tesseractLink = '<a href="https://github.com/tesseract-ocr/tesseract">Tesseract</a>'

                    //: %1 is a link reading "Tesseract", %2 (where present) is the version number (plain text)
                    return aboutModel.tesseractVersion.length > 0
                           ? qsTrc("appshell/about", "%1 %2").arg(tesseractLink).arg(aboutModel.tesseractVersion)
                           : (aboutModel.componentsProbed
                              ? qsTrc("appshell/about", "%1: not detected").arg(tesseractLink)
                              : qsTrc("appshell/about", "%1: checking...").arg(tesseractLink))
                }
            }
        }

        StyledTextLabel {
            Layout.fillWidth: true
            text: qsTrc("appshell/about", "Copyright © 1999-2026 MuseScore Limited and others.\nPublished under the <a href=\"%1\">GNU General Public License version 3</a>.")
                  .arg("https://www.gnu.org/licenses/gpl-3.0.html")
                  .replace("\n", "<br>")

            wrapMode: Text.WordWrap
            maximumLineCount: 3
        }

        StyledTextLabel {
            Layout.fillWidth: true
            text: qsTrc("appshell/about", "Reprise is built on MuseScore Studio (GPLv3).\nCopyright © 2026 The Reprise contributors.")
                  .replace("\n", "<br>")

            wrapMode: Text.WordWrap
            maximumLineCount: 3
        }
    }
}
