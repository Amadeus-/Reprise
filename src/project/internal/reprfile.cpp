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

#include "reprfile.h"

#include "global/serialization/json.h"
#include "global/serialization/zipreader.h"
#include "global/serialization/zipwriter.h"
#include "global/io/buffer.h"
#include "global/log.h"

using namespace muse;
using namespace muse::io;
using namespace mu::reprise;

namespace mu::project {
namespace {
//! Build the manifest "import" JsonObject back from a compact JSON string (empty / malformed -> an invalid, dropped obj).
JsonObject importObjectFromJson(const std::string& importJson)
{
    if (importJson.empty())
    {
        return JsonObject();
    }

    std::string err;
    JsonDocument doc = JsonDocument::fromJson(ByteArray(importJson.c_str(), importJson.size()), &err);
    if (!doc.isObject())
    {
        return JsonObject();
    }

    return doc.rootObject();
}

std::string byteArrayToStdString(const ByteArray& ba)
{
    if (ba.empty())
    {
        return std::string();
    }

    return std::string(ba.constChar(), ba.size());
}
}

ByteArray serializeProofingMap(const ProofingMap& map)
{
    JsonObject root;
    root.set("measureCount", map.measureCount);

    JsonArray pages;
    for (const ProofingPageInfo& p : map.pages)
    {
        JsonObject o;
        o.set("index", p.index);
        o.set("sourcePage", p.sourcePage);
        o.set("imageWidth", p.imageWidth);
        o.set("imageHeight", p.imageHeight);
        o.set("dpi", p.dpi);
        pages << o;
    }
    root.set("pages", pages);

    JsonArray measures;
    for (const ProofingMeasureRect& m : map.measures)
    {
        JsonObject o;
        o.set("gm", m.globalMeasureIndex);
        o.set("page", m.pageIndex);
        o.set("x", m.x);
        o.set("y", m.y);
        o.set("w", m.w);
        o.set("h", m.h);
        measures << o;
    }
    root.set("measures", measures);

    JsonArray notes;
    for (const ProofingNoteBox& b : map.notes)
    {
        JsonObject o;
        o.set("gm", b.key.globalMeasureIndex);
        o.set("staff", b.key.staffIdx);
        o.set("tick", b.key.tickInMeasure);
        o.set("step", b.key.step);
        o.set("octave", b.key.octave);
        o.set("voice", b.key.voice);
        o.set("page", b.pageIndex);
        o.set("x", b.x);
        o.set("y", b.y);
        o.set("w", b.w);
        o.set("h", b.h);
        notes << o;
    }
    root.set("notes", notes);

    return JsonDocument(root).toJson(JsonDocument::Format::Compact);
}

bool parseProofingMap(const ByteArray& bytes, ProofingMap& out)
{
    std::string err;
    JsonDocument doc = JsonDocument::fromJson(bytes, &err);
    if (!doc.isObject())
    {
        return false;
    }

    JsonObject root = doc.rootObject();

    out = ProofingMap();
    out.measureCount = root.value("measureCount").toInt();

    //! Guard each optional array (pages/measures/notes). serializeProofingMap ALWAYS writes all three, so a well-formed
    //! current map loads identically; but a hand-edited / truncated / foreign proofingmap.json may omit one or set it to a
    //! non-array. Calling .toArray().size() on the null JsonValue a MISSING muse-JSON key returns is a RELEASE-mode null-deref
    //! (picojson get<array>() hands back *null_ptr, JsonArray::size() then reads [null+8] -> SIGSEGV; the DEBUG assert is
    //! compiled out). isArray() reads only the picojson type tag, so it is safe on null; a non-array degrades to an empty loop.
    const JsonValue pagesVal = root.value("pages");
    if (!pagesVal.isArray() && root.contains("pages"))
    {
        LOGW() << "Reprise: proofingmap.json 'pages' is present but not an array; treating as empty.";
    }
    const JsonArray pages = pagesVal.isArray() ? pagesVal.toArray() : JsonArray();
    for (size_t i = 0; i < pages.size(); ++i)
    {
        const JsonObject o = pages.at(i).toObject();
        ProofingPageInfo p;
        p.index = o.value("index").toInt();
        //! sourcePage (0.19.8+): the real source page to render for this sheet. ABSENT in a pre-0.19.8 bundle -> default to
        //! the page index, which is exactly the old behaviour (the ordinal WAS the rendered page), so old .repr files stay
        //! valid. Guarded with isNumber() so a missing muse-JSON key is tolerated (no release-mode null-value use).
        const JsonValue srcPageVal = o.value("sourcePage");
        p.sourcePage = srcPageVal.isNumber() ? static_cast<int32_t>(srcPageVal.toInt()) : p.index;
        p.imageWidth = o.value("imageWidth").toInt();
        p.imageHeight = o.value("imageHeight").toInt();
        p.dpi = o.value("dpi").toInt();
        out.pages.push_back(p);
    }

    const JsonValue measuresVal = root.value("measures");
    if (!measuresVal.isArray() && root.contains("measures"))
    {
        LOGW() << "Reprise: proofingmap.json 'measures' is present but not an array; treating as empty.";
    }
    const JsonArray measures = measuresVal.isArray() ? measuresVal.toArray() : JsonArray();
    for (size_t i = 0; i < measures.size(); ++i)
    {
        const JsonObject o = measures.at(i).toObject();
        ProofingMeasureRect m;
        m.globalMeasureIndex = o.value("gm").toInt();
        m.pageIndex = o.value("page").toInt();
        m.x = o.value("x").toInt();
        m.y = o.value("y").toInt();
        m.w = o.value("w").toInt();
        m.h = o.value("h").toInt();
        out.measures.push_back(m);
    }

    const JsonValue notesVal = root.value("notes");
    if (!notesVal.isArray() && root.contains("notes"))
    {
        LOGW() << "Reprise: proofingmap.json 'notes' is present but not an array; treating as empty.";
    }
    const JsonArray notes = notesVal.isArray() ? notesVal.toArray() : JsonArray();
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const JsonObject o = notes.at(i).toObject();
        ProofingNoteBox b;
        b.key.globalMeasureIndex = o.value("gm").toInt();
        b.key.staffIdx = o.value("staff").toInt();
        b.key.tickInMeasure = o.value("tick").toInt();
        b.key.step = o.value("step").toInt();
        b.key.octave = o.value("octave").toInt();
        b.key.voice = o.value("voice").toInt();
        b.pageIndex = o.value("page").toInt();
        b.x = o.value("x").toInt();
        b.y = o.value("y").toInt();
        b.w = o.value("w").toInt();
        b.h = o.value("h").toInt();
        out.notes.push_back(b);
    }

    //! measureCount is advisory; trust the actual measures vector so a hand-edited / partial map stays self-consistent.
    out.measureCount = static_cast<int32_t>(out.measures.size());
    out.valid = true;

    return true;
}

ByteArray serializeNavigatorState(const NavigatorStateMap& states)
{
    JsonObject root;

    JsonArray records;
    for (const auto& pair : states)
    {
        //! DEFAULT records (0.18.0: collapsed + active) carry no information -> skip (the model also prunes these, but guard
        //! here too). isDefaultNavigatorState centralizes the collapsed-default polarity.
        if (isDefaultNavigatorState(pair.second))
        {
            continue;
        }

        JsonObject o;
        o.set("key", pair.first);
        o.set("collapsed", pair.second.collapsed);
        o.set("ignored", pair.second.ignored);
        records << o;
    }
    root.set("records", records);

    return JsonDocument(root).toJson(JsonDocument::Format::Compact);
}

bool parseNavigatorState(const ByteArray& bytes, NavigatorStateMap& out)
{
    std::string err;
    JsonDocument doc = JsonDocument::fromJson(bytes, &err);
    if (!doc.isObject())
    {
        return false;
    }

    out.clear();

    //! Guard the optional "records" key: calling .toArray() on the null-type JsonValue that a MISSING muse-JSON key returns
    //! is a RELEASE-mode (NDEBUG) null-deref -- JsonArray::size() then reads [null+8] -> SIGSEGV. isArray() only reads the
    //! picojson type tag, so it is safe on a null value. A well-formed-but-recordless object is valid -> empty state, not an error.
    const JsonValue recordsVal = doc.rootObject().value("records");
    if (!recordsVal.isArray())
    {
        return true;
    }

    const JsonArray records = recordsVal.toArray();
    for (size_t i = 0; i < records.size(); ++i)
    {
        const JsonObject o = records.at(i).toObject();
        const std::string key = o.value("key").toStdString();
        if (key.empty())
        {
            continue;
        }

        reprise::NavigatorRecordState st;
        st.collapsed = o.value("collapsed").toBool();
        st.ignored = o.value("ignored").toBool();

        //! Keep the map minimal: only NON-default records are stored (0.18.0 default == collapsed + active). An older/foreign
        //! entry that happens to equal the default is dropped here. isDefaultNavigatorState centralizes the polarity.
        if (!isDefaultNavigatorState(st))
        {
            out[key] = st;
        }
    }

    return true;
}

ByteArray serializeViewState(const reprise::ProofingViewState& state)
{
    JsonObject root;
    root.set("followedMeasure", state.followedMeasure);
    root.set("bandZoom", state.bandZoom);
    root.set("magnifierZoom", state.magnifierZoom);

    return JsonDocument(root).toJson(JsonDocument::Format::Compact);
}

bool parseViewState(const ByteArray& bytes, reprise::ProofingViewState& out)
{
    std::string err;
    JsonDocument doc = JsonDocument::fromJson(bytes, &err);
    if (!doc.isObject())
    {
        return false;
    }

    const JsonObject root = doc.rootObject();

    //! Guard each optional key: reading a MISSING muse-JSON key then using the value is a RELEASE-mode hazard, so only
    //! overwrite the default when the key is actually present (a partial/older object keeps the defaults for absent fields).
    const JsonValue measureVal = root.value("followedMeasure");
    if (measureVal.isNumber())
    {
        out.followedMeasure = static_cast<int32_t>(measureVal.toInt());
    }

    const JsonValue bandVal = root.value("bandZoom");
    if (bandVal.isNumber())
    {
        out.bandZoom = bandVal.toDouble();
    }

    const JsonValue magVal = root.value("magnifierZoom");
    if (magVal.isNumber())
    {
        out.magnifierZoom = magVal.toDouble();
    }

    return true;
}

//! One ImportConfirmFields -> a flat JsonObject (shared by the confirmed-block + the detected-block).
static JsonObject importConfirmFieldsToJson(const reprise::ImportConfirmFields& f)
{
    JsonObject o;
    o.set("title", f.title);
    o.set("subtitle", f.subtitle);
    o.set("composer", f.composer);
    o.set("arranger", f.arranger);
    o.set("lyricist", f.lyricist);
    o.set("translator", f.translator);
    o.set("copyright", f.copyright);
    o.set("timeSig", f.timeSig);
    o.set("keyFifths", f.keyFifths);
    o.set("tempoWord", f.tempoWord);
    o.set("tempoBpm", f.tempoBpm);
    o.set("tempoNoteIndex", f.tempoNoteIndex);
    o.set("pickup", f.pickup);
    o.set("pickupBeats", f.pickupBeats);

    return o;
}

//! Fill an ImportConfirmFields from a JsonObject; each key is guarded so a missing/partial object keeps the field default.
static void importConfirmFieldsFromJson(const JsonObject& o, reprise::ImportConfirmFields& f)
{
    if (o.value("title").isString())        { f.title = o.value("title").toStdString(); }
    if (o.value("subtitle").isString())     { f.subtitle = o.value("subtitle").toStdString(); }
    if (o.value("composer").isString())     { f.composer = o.value("composer").toStdString(); }
    if (o.value("arranger").isString())     { f.arranger = o.value("arranger").toStdString(); }
    if (o.value("lyricist").isString())     { f.lyricist = o.value("lyricist").toStdString(); }
    if (o.value("translator").isString())   { f.translator = o.value("translator").toStdString(); }
    if (o.value("copyright").isString())    { f.copyright = o.value("copyright").toStdString(); }
    if (o.value("timeSig").isString())      { f.timeSig = o.value("timeSig").toStdString(); }
    if (o.value("keyFifths").isNumber())    { f.keyFifths = o.value("keyFifths").toInt(); }
    if (o.value("tempoWord").isString())    { f.tempoWord = o.value("tempoWord").toStdString(); }
    if (o.value("tempoBpm").isNumber())     { f.tempoBpm = o.value("tempoBpm").toInt(); }
    if (o.value("tempoNoteIndex").isNumber()) { f.tempoNoteIndex = o.value("tempoNoteIndex").toInt(); }
    if (o.contains("pickup"))               { f.pickup = o.value("pickup").toBool(); }
    if (o.value("pickupBeats").isString())  { f.pickupBeats = o.value("pickupBeats").toStdString(); }
}

ByteArray serializeImportConfirm(const reprise::ImportConfirmState& state)
{
    //! Confirmed fields are flat at the root; the detected baseline is nested under "detected".
    JsonObject root = importConfirmFieldsToJson(state.confirmed);
    root.set("version", state.version);
    root.set("detected", importConfirmFieldsToJson(state.detected));

    //! 0.21.10 BUG-5: the per-part instrument selection as a "parts" array (one object per part). Written only when present, so
    //! an import with no instrument changes stays byte-identical to a pre-0.21.10 bundle; an old reader ignores the key.
    if (!state.parts.empty())
    {
        JsonArray parts;
        for (const reprise::PartInstrumentConfirm& pc : state.parts)
        {
            JsonObject o;
            o.set("partId", pc.partId);
            o.set("chosenTemplateId", pc.chosenTemplateId);
            o.set("nameInScore", pc.nameInScore);
            o.set("shortName", pc.shortName);
            o.set("guessState", pc.guessState);
            //! 0.29.0 BRACKET GROUP/SPLIT: write the deferred-intent fields ONLY when non-default, so an import with no
            //! grand-staff group/split stays byte-identical to a pre-0.29.0 bundle (an old reader ignores unknown keys).
            if (pc.groupKey != 0)
            {
                o.set("groupKey", pc.groupKey);
            }
            if (pc.splitRequested)
            {
                o.set("splitRequested", pc.splitRequested);
            }
            parts << o;
        }
        root.set("parts", parts);
    }

    return JsonDocument(root).toJson(JsonDocument::Format::Indented);
}

bool parseImportConfirm(const ByteArray& bytes, reprise::ImportConfirmState& out)
{
    std::string err;
    JsonDocument doc = JsonDocument::fromJson(bytes, &err);
    if (!doc.isObject())
    {
        return false;
    }

    const JsonObject root = doc.rootObject();

    const JsonValue verVal = root.value("version");
    if (verVal.isNumber())
    {
        out.version = verVal.toInt();
    }

    importConfirmFieldsFromJson(root, out.confirmed);

    const JsonValue detVal = root.value("detected");
    if (detVal.isObject())
    {
        importConfirmFieldsFromJson(detVal.toObject(), out.detected);
    }

    //! 0.21.10 BUG-5: the optional per-part selection array. Guard isArray() first -- .toArray() on the null JsonValue a
    //! MISSING key returns is a RELEASE-mode null-deref (see parseNavigatorState). An absent/old bundle leaves out.parts empty.
    const JsonValue partsVal = root.value("parts");
    if (partsVal.isArray())
    {
        const JsonArray parts = partsVal.toArray();
        for (size_t i = 0; i < parts.size(); ++i)
        {
            const JsonObject o = parts.at(i).toObject();
            reprise::PartInstrumentConfirm pc;
            if (o.value("partId").isString())           { pc.partId = o.value("partId").toStdString(); }
            if (o.value("chosenTemplateId").isString())  { pc.chosenTemplateId = o.value("chosenTemplateId").toStdString(); }
            if (o.value("nameInScore").isString())       { pc.nameInScore = o.value("nameInScore").toStdString(); }
            if (o.value("shortName").isString())         { pc.shortName = o.value("shortName").toStdString(); }
            if (o.value("guessState").isNumber())        { pc.guessState = o.value("guessState").toInt(); }
            //! 0.29.0 BRACKET GROUP/SPLIT: absent on a pre-0.29.0 bundle (and on an import with no group/split) -> defaults.
            if (o.value("groupKey").isNumber())          { pc.groupKey = o.value("groupKey").toInt(); }
            if (o.value("splitRequested").isBool())      { pc.splitRequested = o.value("splitRequested").toBool(); }
            out.parts.push_back(std::move(pc));
        }
    }

    return true;
}

ByteArray assembleRepr(const ByteArray& scoreMscz, const ByteArray& original,
                       const std::string& originalFileName, const std::string& originalSuffix,
                       const std::string& importJson, const ProofingMap& map,
                       const ByteArray& proofingScan, const std::string& proofingScanSuffix,
                       const std::vector<double>& skewAnglesDeg,
                       const NavigatorStateMap& navigatorState,
                       const reprise::ProofingViewState& viewState,
                       bool hasImportConfirm, const reprise::ImportConfirmState& importConfirm)
{
    ByteArray out;
    Buffer buf(&out);
    buf.open(IODevice::WriteOnly);

    ZipWriter zw(&buf);

    //! manifest.json -- the version gate + import provenance, read first on open.
    JsonObject manifest;
    manifest.set("formatVersion", REPR_FORMAT_VERSION);
    manifest.set("app", std::string("Reprise"));

    JsonObject origObj;
    origObj.set("fileName", originalFileName);
    origObj.set("suffix", originalSuffix);
    manifest.set("original", origObj);

    const JsonObject importObj = importObjectFromJson(importJson);
    if (importObj.isValid() && !importObj.empty())
    {
        manifest.set("import", importObj);
    }

    //! proofingScan -- the deskewed render, recorded ONLY when a straightened copy was produced (proofingScan non-empty).
    //! Old builds ignore this unknown manifest object; when absent, the bundle is byte-identical to a pre-0.16.5 save.
    const std::string proofingScanSfx = proofingScanSuffix.empty() ? std::string("pdf") : proofingScanSuffix;
    if (!proofingScan.empty())
    {
        JsonObject psObj;
        psObj.set("suffix", proofingScanSfx);
        psObj.set("deskewed", true);
        if (!skewAnglesDeg.empty())
        {
            JsonArray angles;
            for (double a : skewAnglesDeg)
            {
                angles << a;
            }
            psObj.set("skewAnglesDeg", angles);
        }
        manifest.set("proofingScan", psObj);
    }

    zw.addFile(REPR_ENTRY_MANIFEST, JsonDocument(manifest).toJson(JsonDocument::Format::Indented));

    //! score.mscz -- a real standalone .mscz stored verbatim (ZIP-in-ZIP; already compressed, so deflate costs ~0).
    zw.addFile(REPR_ENTRY_SCORE, scoreMscz);

    //! original.<ext> -- the scan, byte-for-byte, extension preserved from the import source.
    const std::string origEntry = "original." + (originalSuffix.empty() ? std::string("dat") : originalSuffix);
    zw.addFile(origEntry, original);

    //! proofing-scan.<ext> -- the deskewed render, written ONLY when present (keeps a straight import byte-identical).
    if (!proofingScan.empty())
    {
        zw.addFile(REPR_ENTRY_PROOFINGSCAN + "." + proofingScanSfx, proofingScan);
    }

    //! proofingmap.json -- the scan<->score coordinate map (sourcePath omitted; re-derived on open).
    zw.addFile(REPR_ENTRY_PROOFINGMAP, serializeProofingMap(map));

    //! navigatorstate.json (0.18.0+) -- the bad-timing navigator per-record collapse/ignore state. Written ONLY when a
    //! non-default record exists, so a bundle the user never collapsed/ignored stays byte-identical to a pre-0.18.0 save;
    //! old builds ignore this unknown entry. serializeNavigatorState already drops default records, so count them here.
    bool anyNavState = false;
    for (const auto& pair : navigatorState)
    {
        if (!isDefaultNavigatorState(pair.second))
        {
            anyNavState = true;
            break;
        }
    }
    if (anyNavState)
    {
        zw.addFile(REPR_ENTRY_NAVIGATORSTATE, serializeNavigatorState(navigatorState));
    }

    //! viewstate.json (0.18.2+) -- the followed measure + band + magnifier per-document zoom. Written always so the view state
    //! round-trips; old builds ignore this unknown entry. A bundle never navigated/zoomed simply carries the defaults.
    zw.addFile(REPR_ENTRY_VIEWSTATE, serializeViewState(viewState));

    //! importconfirm.json (0.19.0+) -- the "Confirm the basics" record. Written ONLY when the user resolved the dialog via Save
    //! and Continue (hasImportConfirm); Cancel / a plain import never carries it, so the bundle stays byte-identical otherwise.
    //! Old builds ignore this unknown entry.
    if (hasImportConfirm)
    {
        zw.addFile(REPR_ENTRY_IMPORTCONFIRM, serializeImportConfirm(importConfirm));
    }

    zw.close();
    buf.close();

    return out;
}

Ret readRepr(const path_t& path, ReprBundle& out)
{
    ZipReader zip(path);
    if (!zip.exists() || zip.hasError())
    {
        return Ret(static_cast<int>(Ret::Code::UnknownError), "Reprise: cannot open .repr bundle: " + path.toStdString());
    }

    const ByteArray manifestBytes = zip.fileData(REPR_ENTRY_MANIFEST);
    if (manifestBytes.empty())
    {
        return Ret(static_cast<int>(Ret::Code::UnknownError), "Reprise: .repr is missing manifest.json");
    }

    std::string err;
    const JsonDocument mdoc = JsonDocument::fromJson(manifestBytes, &err);
    const JsonObject manifest = mdoc.rootObject();

    out.formatVersion = manifest.value("formatVersion").toInt();
    if (out.formatVersion > REPR_FORMAT_VERSION)
    {
        return Ret(static_cast<int>(Ret::Code::UnknownError),
                   "This Reprise project was created by a newer version of Reprise and cannot be opened by this build.");
    }

    const JsonObject origObj = manifest.value("original").toObject();
    out.originalFileName = origObj.value("fileName").toStdString();
    out.originalSuffix = origObj.value("suffix").toStdString();

    //! import is OPTIONAL and must be an object. contains() separates the normal "absent" case (a plain import, silent) from a
    //! present-but-wrong-typed value (hand-edited / foreign); a non-object is dropped so garbage never rides into importJson
    //! (which is re-emitted verbatim on the next save). toObject() itself is null-safe here, but the type check keeps the
    //! round-tripped value well-formed, matching the "wrong type -> default + warning" contract.
    if (manifest.contains("import"))
    {
        const JsonValue importVal = manifest.value("import");
        if (importVal.isObject())
        {
            out.importJson = byteArrayToStdString(JsonDocument(importVal.toObject())
                                                  .toJson(JsonDocument::Format::Compact));
        }
        else
        {
            LOGW() << "Reprise: .repr manifest 'import' is present but not an object; ignoring.";
        }
    }

    out.scoreMscz = zip.fileData(REPR_ENTRY_SCORE);
    if (out.scoreMscz.empty())
    {
        return Ret(static_cast<int>(Ret::Code::UnknownError), "Reprise: .repr is missing or has an empty score.mscz");
    }

    //! Prefer the manifest-recorded original.<ext>; fall back to scanning for any "original.*" entry (so a bundle whose
    //! manifest lost the suffix still restores the scan), backfilling the suffix from the found entry name.
    if (!out.originalSuffix.empty())
    {
        out.original = zip.fileData("original." + out.originalSuffix);
    }
    if (out.original.empty())
    {
        for (const ZipReader::FileInfo& fi : zip.fileInfoList())
        {
            if (!fi.isFile)
            {
                continue;
            }

            const std::string name = fi.filePath.toStdString();
            if (name.rfind("original.", 0) == 0)
            {
                out.original = zip.fileData(name);
                out.originalSuffix = name.substr(std::string("original.").size());
                if (out.originalFileName.empty())
                {
                    out.originalFileName = name;
                }
                break;
            }
        }
    }

    //! Optional (0.16.5+) proofing-scan.<ext> -- the deskewed render. Read the manifest proofingScan object first (its
    //! suffix + the per-page skew angles), then extract the entry. Mirror the original's manifest-preferred-then-glob
    //! fallback so a bundle whose manifest lost the suffix still restores the render. Absence is tolerated (legacy bundles).
    //! proofingScan is OPTIONAL and must be an object. contains() separates the normal "absent" case (a non-deskewed bundle)
    //! from a present-but-wrong-typed value; a non-object is ignored here and the proofing-scan.<ext> entry (if any) is still
    //! recovered by the glob fallback below, so the scan is never lost to a damaged manifest field.
    if (manifest.contains("proofingScan"))
    {
        const JsonValue psVal = manifest.value("proofingScan");
        if (psVal.isObject())
        {
            const JsonObject psObj = psVal.toObject();
            out.proofingScanSuffix = psObj.value("suffix").toStdString();

            //! skewAnglesDeg is OPTIONAL: assembleRepr emits it only when the angle vector is non-empty, so a deskewed bundle
            //! saved with no recorded angles has no such key. JsonObject::value() then returns a null JsonValue, and calling
            //! .toArray().size() on a non-array value dereferences a null picojson array pointer -> SIGSEGV. Guard with isArray()
            //! so a missing/non-array key is tolerated (leaves skewAnglesDeg empty), matching the "absence tolerated" contract.
            const JsonValue anglesVal = psObj.value("skewAnglesDeg");
            if (anglesVal.isArray())
            {
                const JsonArray angles = anglesVal.toArray();
                for (size_t i = 0; i < angles.size(); ++i)
                {
                    out.skewAnglesDeg.push_back(angles.at(i).toDouble());
                }
            }
        }
        else
        {
            LOGW() << "Reprise: .repr manifest 'proofingScan' is present but not an object; ignoring (scan recovered by entry scan).";
        }
    }

    if (!out.proofingScanSuffix.empty())
    {
        out.proofingScan = zip.fileData(REPR_ENTRY_PROOFINGSCAN + "." + out.proofingScanSuffix);
    }
    if (out.proofingScan.empty())
    {
        const std::string prefix = REPR_ENTRY_PROOFINGSCAN + ".";
        for (const ZipReader::FileInfo& fi : zip.fileInfoList())
        {
            if (!fi.isFile)
            {
                continue;
            }

            const std::string name = fi.filePath.toStdString();
            if (name.rfind(prefix, 0) == 0)
            {
                out.proofingScan = zip.fileData(name);
                out.proofingScanSuffix = name.substr(prefix.size());
                break;
            }
        }
    }
    out.hasProofingScan = !out.proofingScan.empty();

    const ByteArray mapBytes = zip.fileData(REPR_ENTRY_PROOFINGMAP);
    if (!mapBytes.empty() && parseProofingMap(mapBytes, out.map))
    {
        out.hasMap = true;
    }

    //! Optional (0.18.0+) navigatorstate.json -- the bad-timing navigator collapse/ignore state. Absence tolerated (an
    //! older bundle, or one the user never collapsed/ignored) -> out.navigatorState stays empty, every record default.
    const ByteArray navBytes = zip.fileData(REPR_ENTRY_NAVIGATORSTATE);
    if (!navBytes.empty() && parseNavigatorState(navBytes, out.navigatorState))
    {
        out.hasNavigatorState = true;
    }

    //! Optional (0.18.2+) viewstate.json -- the followed measure + band/magnifier zoom. Absence tolerated (an older bundle, or
    //! one never navigated/zoomed) -> out.viewState stays at its defaults (followedMeasure -1 / band 0.5 / magnifier 1.0).
    const ByteArray viewBytes = zip.fileData(REPR_ENTRY_VIEWSTATE);
    if (!viewBytes.empty() && parseViewState(viewBytes, out.viewState))
    {
        out.hasViewState = true;
    }

    //! Optional (0.19.0+) importconfirm.json -- the "Confirm the basics" record. Absence tolerated (Cancel, plain import, or a
    //! pre-0.19 bundle) -> out.importConfirm stays empty + hasImportConfirm false.
    const ByteArray confirmBytes = zip.fileData(REPR_ENTRY_IMPORTCONFIRM);
    if (!confirmBytes.empty() && parseImportConfirm(confirmBytes, out.importConfirm))
    {
        out.hasImportConfirm = true;
    }

    return muse::make_ok();
}

Ret readReprOriginal(const path_t& path, ByteArray& out, std::string& outSuffix, std::string& outFileName)
{
    out = ByteArray();
    outSuffix.clear();
    outFileName.clear();

    ZipReader zip(path);
    if (!zip.exists() || zip.hasError())
    {
        return Ret(static_cast<int>(Ret::Code::UnknownError),
                   "Reprise: cannot open .repr bundle for original extraction: " + path.toStdString());
    }

    //! Manifest first for the recorded original suffix + file name (the same source of truth readRepr uses).
    const ByteArray manifestBytes = zip.fileData(REPR_ENTRY_MANIFEST);
    if (!manifestBytes.empty())
    {
        std::string err;
        const JsonDocument mdoc = JsonDocument::fromJson(manifestBytes, &err);
        const JsonObject origObj = mdoc.rootObject().value("original").toObject();
        outFileName = origObj.value("fileName").toStdString();
        outSuffix = origObj.value("suffix").toStdString();
    }

    //! Prefer the manifest-recorded original.<ext>; fall back to scanning for any "original.*" entry (mirrors readRepr) so a
    //! bundle whose manifest lost the suffix still yields the scan, backfilling the suffix/name from the found entry.
    if (!outSuffix.empty())
    {
        out = zip.fileData("original." + outSuffix);
    }
    if (out.empty())
    {
        for (const ZipReader::FileInfo& fi : zip.fileInfoList())
        {
            if (!fi.isFile)
            {
                continue;
            }

            const std::string name = fi.filePath.toStdString();
            if (name.rfind("original.", 0) == 0)
            {
                out = zip.fileData(name);
                outSuffix = name.substr(std::string("original.").size());
                if (outFileName.empty())
                {
                    outFileName = name;
                }
                break;
            }
        }
    }

    return muse::make_ok();
}
}
