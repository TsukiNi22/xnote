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
##  @file Pairing.hpp

File Description:
##  The short session code, the pairings under way and the paired devices: everything in memory, nothing written
\**************************************************************/

#ifndef PAIRING_H
    #define PAIRING_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _hot, _nodiscard
    #include "../../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "../ServerType.hpp"             // xnote::server::Right, Rights
    #include "Envelope.hpp"                  // xnote::server::e2e::LinkKeys, Replay
    #include "Pake.hpp"                      // xnote::server::e2e::Point
    #include <string_view>                   // std::string_view
    #include <functional>                    // std::function
    #include <utility>                       // std::move
    #include <cstddef>                       // std::size_t
    #include <cstdint>                       // std::int64_t
    #include <memory>                        // std::shared_ptr
    #include <chrono>                        // std::chrono::steady_clock
    #include <string>                        // std::string
    #include <vector>                        // std::vector
    #include <mutex>                         // std::mutex

namespace xnote::server::e2e { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

constexpr std::size_t CODE_SIZE = 8; // Crockford base32, shown XXXX-XXXX
constexpr std::size_t SESSION_SIZE = 16; // bytes of the session id chosen by the device
constexpr std::size_t DEVICE_MAX = 8;
constexpr std::size_t ATTEMPT_MAX = 5; // starts on one code: each one is a guess
constexpr std::string_view PAIR_CI = "xnote-pair-v1";
constexpr std::string_view PAIR_SERVER = "xnote"; // ADb

//----------------------------------------------------------------//
/* STRUCT */

struct Device {
    std::string id;
    std::string name; // given by the device, shown as text only
    std::int64_t since = 0; // unix seconds
    std::int64_t seen = 0;
    xnote::server::Rights rights; // given on this computer only
};

// The server side of CPace, sent back to pair/start
struct Offer {
    std::string id; // of the future device
    xnote::server::e2e::Point share; // Yb
    std::string tag; // Tb: proves the server knows the code
};

// A paired device and its keys; `lock` guards replay, seen and rights
struct Link {
    xnote::server::e2e::Device device;
    xnote::server::e2e::LinkKeys keys;
    xnote::server::e2e::Replay replay;
    std::mutex lock;
};

//----------------------------------------------------------------//
/* CLASS */

class Pairing {
    private:
        struct Pending {
            std::string id;
            std::string expected; // Ta
            std::shared_ptr<xnote::server::e2e::Link> link;
            std::chrono::steady_clock::time_point expiry;
        };

        xnote::crypto::SecureBuffer _code; // normalized, without the dash
        std::size_t _attempts = 0;
        std::vector<Pending> _pending;
        std::vector<std::shared_ptr<xnote::server::e2e::Link>> _links;
        xnote::server::Rights _next; // of the next paired device, chosen on the pairing screen
        std::function<void(const std::string_view code)> _announce; // the terminal of xnote
        mutable std::mutex _lock;

        // ---------- Pre-Function -------- //
        _cold void renew_(void); // under _lock

    public:
        // ---------- Pre-Function -------- //
        /* code */
        _cold void renew(void); // a new code, announced
        _cold _nodiscard std::string getCode(void) const; // XXXX-XXXX, for the local interface only

        /* pairing */
        _cold _nodiscard xnote::server::e2e::Offer start(const std::string_view sid, const xnote::server::e2e::Point& share, const std::string_view name); // ServerDeviceLimit, ServerPairingFailed
        _cold void finish(const std::string_view id, const std::string_view tag); // ServerPairingFailed; a new code after a success

        /* rights */
        _cold _nodiscard bool setRights(const std::string_view id, const xnote::server::Rights& rights); // false: unknown device
        _cold void setNextRights(const xnote::server::Rights& rights); // used once, by the next pairing
        _cold _nodiscard xnote::server::Rights getNextRights(void) const;
        _hot _nodiscard bool allows(const std::shared_ptr<xnote::server::e2e::Link>& link, const xnote::server::Right right) const; // false once revoked

        /* devices */
        _hot _nodiscard std::shared_ptr<xnote::server::e2e::Link> find(const std::string_view id) const; // nullptr: unknown or revoked
        _cold _nodiscard std::vector<xnote::server::e2e::Device> list(void) const;
        _cold _nodiscard bool remove(const std::string_view id); // its keys die with the last request holding them
        _cold void clear(void) noexcept; // every device and pending pairing

        // ------------ Function ---------- //
        /* setter */
        _cold inline void setAnnounce(std::function<void(const std::string_view code)> announce) {this->_announce = std::move(announce);}; // before the first start

        // ------------ Operator ---------- //
        Pairing& operator=(const Pairing& other) = delete;
        Pairing& operator=(Pairing&& other) = delete;

        // ---------- Constructor --------- //
        Pairing(); // with a first code, not announced yet

        Pairing(const Pairing& other) = delete;
        Pairing(Pairing&& other) = delete;

        // ----------- Destructor --------- //
        ~Pairing() = default;
};

} // namespace end
#endif /* PAIRING_H */
