/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Licenses.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/core/Licenses.hpp"
#include <lexbor/core/base.h>
#include <openssl/crypto.h>
#include <curl/curl.h>
#include <archive.h>
#include <ostream>
#include <hpdf.h>
#include <lzma.h>
#include <zlib.h>
#include <vector>

#ifndef XNOTE_VERSION
    #error "XNOTE_VERSION is defined by the CMakeLists.txt (project version)"
#endif

const std::vector<xnote::core::ThirdParty>& xnote::core::third_party(void)
{
    // Linked in the binary (the versions of the vendored code are checked by the tests)
    static const char* zstd = archive_libzstd_version(); // null when libarchive is built without it
    static const std::vector<xnote::core::ThirdParty> list = {
        {"libutils", utils::version.substr(1), "MIT", "https://github.com/TsukiNi22/libutils"},
        {"OpenSSL", OpenSSL_version(OPENSSL_VERSION_STRING), "Apache-2.0", "https://www.openssl.org"},
        {"SQLite", "3.54.1", "Public domain", "https://sqlite.org"},
        {"yyjson", "0.13.0", "MIT", "https://github.com/ibireme/yyjson"},
        {"BLAKE3", "1.8.9", "CC0-1.0 OR Apache-2.0", "https://github.com/BLAKE3-team/BLAKE3"},
        {"bcrypt_pbkdf (OpenSSH portable)", "10.6p2", "ISC and BSD-3-Clause", "https://github.com/openssh/openssh-portable"},
        {"pugixml", "1.16", "MIT", "https://pugixml.org"},
        {"md4c", "0.6.0", "MIT", "https://github.com/mity/md4c"},
        {"Monocypher", "4.0.3", "CC0-1.0 OR BSD-2-Clause", "https://monocypher.org"},
        {"QR Code generator", "1.8.0", "MIT", "https://github.com/nayuki/QR-Code-generator"},
        {"zlib", zlibVersion(), "Zlib", "https://zlib.net"},
        {"libarchive", ARCHIVE_VERSION_ONLY_STRING, "BSD-2-Clause", "https://libarchive.org"},
        {"liblzma (XZ Utils)", lzma_version_string(), "0BSD", "https://tukaani.org/xz/"},
        {"zstd", zstd != nullptr ? zstd : "-", "BSD-3-Clause", "https://github.com/facebook/zstd"},
        {"libharu", HPDF_VERSION_TEXT, "Zlib", "https://github.com/libharu/libharu"},
        {"libcurl", curl_version_info(CURLVERSION_NOW)->version, "curl", "https://curl.se"},
        {"lexbor", LEXBOR_VERSION_STRING, "Apache-2.0", "https://github.com/lexbor/lexbor"},
        #ifdef XNOTE_WITH_TOR
            {"Tor", "0.4.9.18", "BSD-3-Clause", "https://www.torproject.org"}, // libtor.a of the superbuild
            {"libevent", "2.1.12-stable", "BSD-3-Clause", "https://libevent.org"},
        #endif
        {"cpp-httplib", "0.69.0", "MIT", "https://github.com/yhirose/cpp-httplib"},
        {"WebView2 SDK", "1.0.4314.35", "BSD-3-Clause", "https://www.nuget.org/packages/Microsoft.Web.WebView2"}, // the header, and WebView2Loader.dll shipped beside xnote.exe (Windows)
        {"PDF.js", "6.5.438", "Apache-2.0", "https://github.com/mozilla/pdf.js"}, // web/vendor/pdfjs, in the embedded web pack
        {"PDF.js standard fonts (Foxit, Liberation Sans)", "6.5.438", "Foxit license, Liberation license (GPLv2 with the font exception)", "https://github.com/mozilla/pdf.js"}, // web/vendor/pdfjs/standard_fonts
        {"noble-curves", "1.9.7", "MIT", "https://github.com/paulmillr/noble-curves"}, // web/vendor/noble, in the embedded web pack
        {"noble-ciphers", "1.3.0", "MIT", "https://github.com/paulmillr/noble-ciphers"}, // web/vendor/noble, in the embedded web pack
        {"three.js", "0.187.0", "MIT", "https://threejs.org"}, // web/vendor/three, in the embedded web pack
    };
    return list;
}

void xnote::core::print_licenses(std::ostream& os)
{
    os << "xnote v" << XNOTE_VERSION << " (MIT), with:" << std::endl;
    for (const xnote::core::ThirdParty& code: xnote::core::third_party())
        os << "  " << code.name << " " << code.version << " (" << code.license << ") " << code.url << std::endl;
}
