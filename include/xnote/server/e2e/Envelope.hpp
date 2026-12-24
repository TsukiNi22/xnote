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
##  @file Envelope.hpp

File Description:
##  The sealed frames of a paired device: keys, XChaCha20-Poly1305, anti replay window, base64
\**************************************************************/

#ifndef ENVELOPE_H
    #define ENVELOPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _hot, _nodiscard
    #include "../../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <string_view>                   // std::string_view
    #include <optional>                      // std::optional
    #include <cstddef>                       // std::size_t
    #include <cstdint>                       // std::uint8_t, std::uint64_t
    #include <string>                        // std::string
    #include <span>                          // std::span

namespace xnote::server::e2e { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

constexpr std::size_t KEY_SIZE = 32;
constexpr std::size_t NONCE_SIZE = 24; // random: 192 bits never repeat
constexpr std::size_t MAC_SIZE = 16;

//----------------------------------------------------------------//
/* STRUCT */

// One key per direction: a frame sent back to its sender does not open
struct LinkKeys {
    xnote::crypto::SecureBuffer receive; // device to server
    xnote::crypto::SecureBuffer send; // server to device
};

//----------------------------------------------------------------//
/* CLASS */

// Sequence numbers of the frames of one device: each one once, at most 64 behind the highest (requests run in parallel)
class Replay {
    private:
        std::uint64_t _last = 0;
        std::uint64_t _seen = 0; // bit n: _last - n was accepted

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard bool accept(const std::uint64_t sequence); // false: 0, already seen or too old

        // ------------ Operator ---------- //
        Replay& operator=(const Replay& other) = default;
        Replay& operator=(Replay&& other) = default;

        // ---------- Constructor --------- //
        Replay() = default;
        Replay(const Replay& other) = default;
        Replay(Replay&& other) = default;

        // ----------- Destructor --------- //
        ~Replay() = default;
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard xnote::server::e2e::LinkKeys link_keys(const std::span<const std::uint8_t> isk);
_hot _nodiscard std::string seal(const std::span<const std::uint8_t> key, const std::string_view aad, const std::string_view plain); // nonce || ciphertext || tag
_hot _nodiscard std::optional<xnote::crypto::SecureBuffer> open(const std::span<const std::uint8_t> key, const std::string_view aad, const std::string_view wire); // nothing: not authentic
_hot _nodiscard std::string to_base64(const std::string_view bytes);
_hot _nodiscard std::optional<std::string> from_base64(const std::string_view text);

} // namespace end
#endif /* ENVELOPE_H */
