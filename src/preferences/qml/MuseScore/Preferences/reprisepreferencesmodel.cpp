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
#include "reprisepreferencesmodel.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "io/path.h"
#include "translation.h"

using namespace mu::preferences;

//! Serialize a list of language packs to a JSON array of {code, name} the QML builds its models from.
static QString packsToJson(const std::vector<mu::reprise::LanguagePackInfo>& packs)
{
    QJsonArray arr;
    for (const mu::reprise::LanguagePackInfo& pack : packs)
    {
        QJsonObject obj;
        obj["code"] = QString::fromStdString(pack.code);
        obj["name"] = QString::fromStdString(pack.name);
        arr.append(obj);
    }

    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

ReprisePreferencesModel::ReprisePreferencesModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

void ReprisePreferencesModel::load()
{
}

QString ReprisePreferencesModel::detectAudiveris() const
{
    return repriseConfiguration()->detectAudiveris().toQString();
}

bool ReprisePreferencesModel::isAudiverisPathValid() const
{
    return repriseConfiguration()->isAudiverisPathValid();
}

QString ReprisePreferencesModel::detectSibelius() const
{
    return repriseConfiguration()->detectSibelius().toQString();
}

QString ReprisePreferencesModel::detectFinale() const
{
    return repriseConfiguration()->detectFinale().toQString();
}

QString ReprisePreferencesModel::detectMuseScore() const
{
    return repriseConfiguration()->detectMuseScore().toQString();
}

QString ReprisePreferencesModel::detectDorico() const
{
    return repriseConfiguration()->detectDorico().toQString();
}

QString ReprisePreferencesModel::firstRunDetectNotationApps()
{
    QJsonObject detected;

    //! Sentinel semantics: the flag flips to true on the app's FIRST pass whether or not anything was found, so a later cleared
    //! field is never silently refilled -- from then on only the explicit Detect button fills it.
    if (!repriseConfiguration()->notationAutoDetectDone("sibelius"))
    {
        const QString found = detectSibelius();
        if (!found.isEmpty())
        {
            setSibeliusPath(found);
            detected["sibelius"] = found;
        }
        repriseConfiguration()->setNotationAutoDetectDone("sibelius", true);
    }

    if (!repriseConfiguration()->notationAutoDetectDone("finale"))
    {
        const QString found = detectFinale();
        if (!found.isEmpty())
        {
            setFinalePath(found);
            detected["finale"] = found;
        }
        repriseConfiguration()->setNotationAutoDetectDone("finale", true);
    }

    if (!repriseConfiguration()->notationAutoDetectDone("musescore"))
    {
        const QString found = detectMuseScore();
        if (!found.isEmpty())
        {
            setMusescorePath(found);
            detected["musescore"] = found;
        }
        repriseConfiguration()->setNotationAutoDetectDone("musescore", true);
    }

    if (!repriseConfiguration()->notationAutoDetectDone("dorico"))
    {
        const QString found = detectDorico();
        if (!found.isEmpty())
        {
            setDoricoPath(found);
            detected["dorico"] = found;
        }
        repriseConfiguration()->setNotationAutoDetectDone("dorico", true);
    }

    return QString::fromUtf8(QJsonDocument(detected).toJson(QJsonDocument::Compact));
}

QString ReprisePreferencesModel::fileDirectory(const QString& filePath) const
{
    return muse::io::dirpath(filePath.toStdString()).toQString();
}

QString ReprisePreferencesModel::installedPacksJson() const
{
    return packsToJson(languagePackService()->installedPacks());
}

QString ReprisePreferencesModel::availablePacksJson() const
{
    return packsToJson(languagePackService()->availablePacks());
}

QString ReprisePreferencesModel::addOrUpdateLanguage(const QString& code)
{
    const muse::Ret ret = languagePackService()->addOrUpdatePack(code.toStdString());
    if (ret)
    {
        return QString();
    }

    return QString::fromStdString(ret.text());
}

QString ReprisePreferencesModel::removeLanguage(const QString& code)
{
    const muse::Ret ret = languagePackService()->removePack(code.toStdString());
    if (ret)
    {
        return QString();
    }

    return QString::fromStdString(ret.text());
}

QStringList ReprisePreferencesModel::allFonts() const
{
    return uiConfiguration()->possibleFontFamilies();
}

void ReprisePreferencesModel::requestClearInstrumentNames()
{
    const std::string title = muse::trc("preferences", "Clear remembered instrument names?");
    const std::string question = muse::trc("preferences", "Reprise will forget the instrument (staff) and short names it has learned from your "
                                                          "earlier scans, so future imports stop auto-filling them. This affects only future "
                                                          "imports -- it does not change any score you have already opened or saved.\n\n"
                                                          "This action cannot be undone.");

    muse::IInteractive::ButtonData cancelBtn = interactive()->buttonData(muse::IInteractive::Button::Cancel);
    cancelBtn.accent = true;

    //! muse supplies no default text for Button::Clear, so build it explicitly as a destructive (non-accent) button keyed by
    //! Button::Clear, so res.isButton(Button::Clear) below matches. Cancel stays the accented default.
    muse::IInteractive::ButtonData clearBtn(muse::IInteractive::Button::Clear,
                                            muse::trc("preferences", "Clear"), false, false,
                                            muse::IInteractive::ButtonRole::DestructiveRole);

    interactive()->warning(title, question, { cancelBtn, clearBtn }, cancelBtn.btn,
                           { muse::IInteractive::Option::WithIcon },
                           muse::trc("preferences", "Clear remembered instrument names"))
    .onResolve(this, [this](const muse::IInteractive::Result& res) {
        if (res.isButton(muse::IInteractive::Button::Clear)) {
            repriseConfiguration()->clearInstrumentNamePrefs();
        }
    });

    return;
}

QString ReprisePreferencesModel::audiverisPath() const
{
    return repriseConfiguration()->audiverisPath().toQString();
}

QString ReprisePreferencesModel::sibeliusPath() const
{
    return repriseConfiguration()->sibeliusPath().toQString();
}

QString ReprisePreferencesModel::finalePath() const
{
    return repriseConfiguration()->finalePath().toQString();
}

QString ReprisePreferencesModel::musescorePath() const
{
    return repriseConfiguration()->musescorePath().toQString();
}

QString ReprisePreferencesModel::doricoPath() const
{
    return repriseConfiguration()->doricoPath().toQString();
}

void ReprisePreferencesModel::setSibeliusPath(QString path)
{
    if (path == sibeliusPath())
    {
        return;
    }

    repriseConfiguration()->setSibeliusPath(path.toStdString());
    emit sibeliusPathChanged(path);
}

void ReprisePreferencesModel::setFinalePath(QString path)
{
    if (path == finalePath())
    {
        return;
    }

    repriseConfiguration()->setFinalePath(path.toStdString());
    emit finalePathChanged(path);
}

void ReprisePreferencesModel::setMusescorePath(QString path)
{
    if (path == musescorePath())
    {
        return;
    }

    repriseConfiguration()->setMusescorePath(path.toStdString());
    emit musescorePathChanged(path);
}

void ReprisePreferencesModel::setDoricoPath(QString path)
{
    if (path == doricoPath())
    {
        return;
    }

    repriseConfiguration()->setDoricoPath(path.toStdString());
    emit doricoPathChanged(path);
}

int ReprisePreferencesModel::scanResolution() const
{
    return repriseConfiguration()->scanResolution();
}

QString ReprisePreferencesModel::ocrLanguage() const
{
    return QString::fromStdString(repriseConfiguration()->ocrLanguage());
}

void ReprisePreferencesModel::setAudiverisPath(QString path)
{
    if (path == audiverisPath())
    {
        return;
    }

    repriseConfiguration()->setAudiverisPath(path.toStdString());
    emit audiverisPathChanged(path);
}

void ReprisePreferencesModel::setScanResolution(int dpi)
{
    if (dpi == scanResolution())
    {
        return;
    }

    repriseConfiguration()->setScanResolution(dpi);
    emit scanResolutionChanged(dpi);
}

void ReprisePreferencesModel::setOcrLanguage(QString code)
{
    if (code == ocrLanguage())
    {
        return;
    }

    repriseConfiguration()->setOcrLanguage(code.toStdString());
    emit ocrLanguageChanged(code);
}

QString ReprisePreferencesModel::lyricsFontFace() const
{
    return QString::fromStdString(repriseConfiguration()->importLyricsFontFace());
}

double ReprisePreferencesModel::lyricsFontSize() const
{
    return repriseConfiguration()->importLyricsFontSize();
}

void ReprisePreferencesModel::setLyricsFontFace(QString face)
{
    if (face == lyricsFontFace())
    {
        return;
    }

    repriseConfiguration()->setImportLyricsFontFace(face.toStdString());
    emit lyricsFontFaceChanged(face);
}

void ReprisePreferencesModel::setLyricsFontSize(double pt)
{
    if (qFuzzyCompare(pt, lyricsFontSize()))
    {
        return;
    }

    repriseConfiguration()->setImportLyricsFontSize(pt);
    emit lyricsFontSizeChanged(pt);
}
