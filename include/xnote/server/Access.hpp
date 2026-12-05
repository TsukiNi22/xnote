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
##  @file Access.hpp

File Description:
##  Who may talk to the server: Host and Origin allowlists, launch ticket (single use), session cookie
\**************************************************************/

#ifndef ACCESS_H
    #define ACCESS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <functional>      // std::function
    #include <optional>        // std::optional
    #include <utility>         // std::move
    #include <cstdint>         // std::uint16_t
    #include <chrono>          // std::chrono::steady_clock, std::chrono::seconds
    #include <string>          // std::string
    #include <vector>          // std::vector
    #include <mutex>           // std::mutex

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// No socket here: the checks are tested on their own. Tokens are 256 random bits in hex.
class Access {
    private:
        std::vector<std::string> _hosts; // exact Host values allowed, lower case
        std::vector<std::string> _origins; // exact Origin values allowed, lower case
        std::string _ticket; // empty = none issued
        std::chrono::steady_clock::time_point _ticketExpiry;
        std::vector<std::string> _sessions; // cookie values (the last 16)
        bool _revoked = false; // after a wipe: no session, no ticket, until the next launch
        std::chrono::seconds _ttl;
        std::function<std::chrono::steady_clock::time_point(void)> _now;
        mutable std::mutex _lock;

        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::string token_(void); // 32 bytes from the OpenSSL generator, in hex

    public:
        // ---------- Pre-Function -------- //
        /* configuration */
        _cold void bind(const std::uint16_t port); // allow 127.0.0.1:<port> and localhost:<port>

        /* ticket and session */
        _cold _nodiscard std::string issueTicket(void); // a new ticket replaces the previous one
        _cold _nodiscard std::optional<std::string> redeem(const std::string_view ticket); // the cookie value, once: the ticket dies on the first try, right or wrong
        _hot _nodiscard bool hasSession(const std::string_view cookieHeader) const; // the Cookie header carries a live session
        _hot _nodiscard std::string cookie(const std::string_view session) const; // Set-Cookie value: HttpOnly, SameSite=Strict, Path=/
        _cold void revoke(void) noexcept; // every session and the ticket dropped for good: later calls are 401, a ticket never redeems again
        _hot _nodiscard bool revoked(void) const;

        /* checks */
        _hot _nodiscard bool hostAllowed(const std::string_view host) const;
        _hot _nodiscard bool originAllowed(const std::string_view origin) const;

        /* tools */
        _hot _nodiscard static bool equals(const std::string_view a, const std::string_view b); // constant time for equal lengths
        _hot _nodiscard static std::string cookieValue(const std::string_view header, const std::string_view name); // empty when absent

        // ------------ Function ---------- //
        /* setter */
        _cold inline void setClock(std::function<std::chrono::steady_clock::time_point(void)> now) {this->_now = std::move(now);}; // tests

        // ------------ Operator ---------- //
        Access& operator=(const Access& other) = delete;
        Access& operator=(Access&& other) = delete;

        // ---------- Constructor --------- //
        Access(const std::chrono::seconds ticketTtl = std::chrono::seconds(30)): _ttl{ticketTtl}, _now{[]() {return std::chrono::steady_clock::now();}} { /* Nothing */ };

        Access(const Access& other) = delete;
        Access(Access&& other) = delete;

        // ----------- Destructor --------- //
        ~Access() = default;
};

} // namespace end
#endif /* ACCESS_H */
