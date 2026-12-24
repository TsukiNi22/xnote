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
##  @file Pake.hpp

File Description:
##  CPace on X25519 and SHA-512 (draft-irtf-cfrg-cpace): the pairing of a device from the short code
\**************************************************************/

#ifndef PAKE_H
    #define PAKE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _nodiscard
    #include "../../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <initializer_list>              // std::initializer_list
    #include <string_view>                   // std::string_view
    #include <optional>                      // std::optional
    #include <cstddef>                       // std::size_t
    #include <cstdint>                       // std::uint8_t
    #include <string>                        // std::string
    #include <array>                         // std::array
    #include <span>                          // std::span

namespace xnote::server::e2e { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

constexpr std::size_t POINT_SIZE = 32; // a Curve25519 u coordinate
constexpr std::size_t HASH_SIZE = 64; // SHA-512

//----------------------------------------------------------------//
/* TYPEDEF */

using Point = std::array<std::uint8_t, xnote::server::e2e::POINT_SIZE>;

//----------------------------------------------------------------//
/* FUNCTION */

// The primitives are Monocypher (X25519, Elligator 2) and OpenSSL (SHA-512, HMAC); only their order is here
_cold _nodiscard std::string lv_cat(const std::initializer_list<std::string_view> parts); // every part behind its LEB128 length
_cold _nodiscard std::string sha512(const std::string_view bytes);
_cold _nodiscard std::string hmac_sha512(const std::span<const std::uint8_t> key, const std::string_view bytes);
_cold _nodiscard xnote::server::e2e::Point pake_generator(const std::span<const std::uint8_t> password, const std::string_view ci, const std::string_view sid); // the base point of this password and session
_cold _nodiscard xnote::server::e2e::Point pake_share(const std::span<const std::uint8_t> scalar, const xnote::server::e2e::Point& generator); // X25519(scalar, g)
_cold _nodiscard std::optional<xnote::crypto::SecureBuffer> pake_secret(const std::span<const std::uint8_t> scalar, const xnote::server::e2e::Point& peer); // K; nothing for a point of low order (abort)
_cold _nodiscard xnote::crypto::SecureBuffer pake_key(const std::string_view sid, const std::span<const std::uint8_t> secret, const xnote::server::e2e::Point& ya, const std::string_view ada, const xnote::server::e2e::Point& yb, const std::string_view adb); // ISK, initiator / responder order
_cold _nodiscard std::string pake_tag(const std::span<const std::uint8_t> isk, const std::string_view sid, const xnote::server::e2e::Point& share, const std::string_view ad); // key confirmation of one side, 64 bytes

_cold _nodiscard inline std::string_view as_text(const std::span<const std::uint8_t> bytes) {return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};};
_cold _nodiscard inline std::span<const std::uint8_t> as_bytes(const std::string_view text) {return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};};

} // namespace end
#endif /* PAKE_H */
