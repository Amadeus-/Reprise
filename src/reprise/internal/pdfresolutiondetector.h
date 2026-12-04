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

#pragma once

#include <cstdint>
#include <string>

#include "global/io/path.h"

namespace mu::reprise {
//! Result of sniffing a PDF's native scan resolution. matched == true ONLY when BOTH a page /MediaBox and an
//! embedded image XObject's pixel dimensions were cleanly parsed AND the derived dpi is sane; otherwise dpi falls
//! back to the Standard tier (300) and matched stays false.
struct PdfResolutionResult
{
    int32_t dpi = 300;
    bool matched = false;
};

//! Sniff the first page's native image resolution from a PDF by parsing the first /MediaBox + first /Image XObject
//! near the file head (bounded read). Deliberately shallow: no xref walking, no FlateDecode -- a PDF-1.5 compressed
//! object/xref stream, a vector/born-digital score, or any parse miss simply returns matched == false, dpi == 300.
PdfResolutionResult detectPdfResolution(const muse::io::path_t& pdfPath);

//! Snap an arbitrary dpi to the nearest recognition tier: one of 200 (Faster) / 300 (Standard) / 400 (Best).
int32_t snapToTier(int32_t dpi);

//! Result of counting a PDF's pages. The PRIMARY counter is QPdfDocument (authoritative for ALL PDFs, incl. the
//! PDF-1.5+ compressed-xref-stream / object-stream files a byte-scan cannot read); if it cannot load the file, an
//! in-house byte-scan of the page-tree root's /Count is the fallback. confident == true when QPdfDocument loaded
//! with a positive pageCount, OR (fallback) the whole file was read, no compressed object streams were present, and
//! the active trailer -> /Root -> /Pages -> /Count chain resolved to a positive inline count; in that case pageCount
//! is the authoritative count. Any uncertainty (QPdfDocument failed AND the byte-scan hit a file past the read cap,
//! an /ObjStm compressed object stream, or any chain link it cannot resolve from plaintext) returns confident ==
//! false, pageCount == 0. The caller must SHOW the page range whenever confident is false, so pages are never
//! silently dropped.
struct PdfPageCountResult
{
    int32_t pageCount = 0;
    bool confident = false;
};

//! Count a PDF's pages. PRIMARY: QPdfDocument::pageCount() after a synchronous load() of the local file -- the true
//! count for every PDF, including compressed-xref-stream / object-stream files. FALLBACK (QPdfDocument could not
//! load): byte-scan the page-tree root's /Count, resolved via the active (last) trailer -> /Root -> /Pages so
//! incremental updates resolve to the current revision (an earlier "/Type /Page" leaf scan over-counted PDFs whose
//! incremental saves left stale duplicate page objects); a compressed object stream (/ObjStm) or any unresolvable
//! chain link then returns confident == false. See PdfPageCountResult for the full confidence contract.
PdfPageCountResult detectPdfPageCount(const muse::io::path_t& pdfPath);

//! Result of probing a PDF for read-blocking encryption. encrypted == true ONLY when QtPdf (PDFium) could not open the
//! file BECAUSE a user password is required (QPdfDocument::Error::IncorrectPassword) or the file uses an encryption /
//! security scheme QtPdf cannot handle (QPdfDocument::Error::UnsupportedSecurityScheme). An owner-password-only PDF
//! that PDFium opens with the empty user password loads cleanly (Error::None) and is NOT flagged -- it imports normally.
//! Any OTHER load failure (file not found, invalid format) also leaves encrypted == false, so this probe never turns a
//! merely-corrupt or missing file into a spurious "password-protected" message -- those fall through to the existing
//! page-count / resolution handling. detail carries the specific QtPdf error name for the log (never shown to the user).
struct PdfEncryptionResult
{
    bool encrypted = false;
    std::string detail;
};

//! Probe a PDF for read-blocking encryption via a synchronous QPdfDocument::load() of the local file. See
//! PdfEncryptionResult for the exact contract: encrypted is set ONLY for IncorrectPassword / UnsupportedSecurityScheme,
//! so a readable (incl. owner-password-only) PDF, and any non-encryption load failure, return encrypted == false.
PdfEncryptionResult detectPdfEncryption(const muse::io::path_t& pdfPath);
}
