/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Fingerprint.cpp

File Description:
##  SHA-256 of an answer
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>         // utils::exception
#include "xnote/net/Fingerprint.hpp"
#include <openssl/evp.h>           // EVP_Digest, EVP_sha256
#include <array>                   // std::array

std::string xnote::net::sha256Hex(const std::string_view text)
{
    constexpr std::string_view HEX = "0123456789abcdef";
    std::array<unsigned char, 32> raw = {};
    std::string out;

    if (EVP_Digest(text.data(), text.size(), raw.data(), nullptr, EVP_sha256(), nullptr) != 1)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::NetRequestFailed, "SHA-256");
    for (const unsigned char byte: raw) {
        out.push_back(HEX[byte >> 4]);
        out.push_back(HEX[byte & 0xF]);
    }
    return out;
}
