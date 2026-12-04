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
#include <openssl/crypto.h>
#include <ostream>
#include <vector>

#ifndef XNOTE_VERSION
    #error "XNOTE_VERSION is defined by the CMakeLists.txt (project version)"
#endif

const std::vector<xnote::core::ThirdParty>& xnote::core::third_party(void)
{
    // Linked in the binary (the versions of the vendored code are checked by the tests)
    static const std::vector<xnote::core::ThirdParty> list = {
        {"libutils", utils::version.substr(1), "MIT", "https://github.com/TsukiNi22/libutils"},
        {"OpenSSL", OpenSSL_version(OPENSSL_VERSION_STRING), "Apache-2.0", "https://www.openssl.org"},
        {"SQLite", "3.54.1", "Public domain", "https://sqlite.org"},
        {"yyjson", "0.13.0", "MIT", "https://github.com/ibireme/yyjson"},
        {"cpp-httplib", "0.69.0", "MIT", "https://github.com/yhirose/cpp-httplib"},
    };
    return list;
}

void xnote::core::print_licenses(std::ostream& os)
{
    os << "xnote v" << XNOTE_VERSION << " (MIT), with:" << std::endl;
    for (const xnote::core::ThirdParty& code: xnote::core::third_party())
        os << "  " << code.name << " " << code.version << " (" << code.license << ") " << code.url << std::endl;
}
