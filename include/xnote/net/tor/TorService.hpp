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
##  @file TorService.hpp

File Description:
##  The Tor of xnote: a child process (embedded, else the tor of the system) watched through its control port
\**************************************************************/

#ifndef TORSERVICE_H
    #define TORSERVICE_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include "xnote/net/IProxySource.hpp" // xnote::net::IProxySource, TorStatus
    #include <x/app/process/Command.hpp>  // x::app::Command
    #include <x/net/socket/Socket.hpp>    // x::net::Socket
    #include <filesystem>                 // std::filesystem::path
    #include <optional>                   // std::optional
    #include <cstdint>                    // std::uint16_t
    #include <atomic>                     // std::atomic
    #include <string>                     // std::string
    #include <mutex>                      // std::mutex

namespace xnote::net::tor { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class TorService final: public xnote::net::IProxySource {
    private:
        const std::filesystem::path _folder; // Tor state (its guards), no data of a base
        std::mutex _mutex; // one start at a time
        std::optional<x::app::Command> _child;
        std::optional<x::net::Socket> _control; // owns the Tor: closing it stops the child
        std::atomic<int> _progress{0};
        std::atomic<bool> _running{false};
        std::uint16_t _socks = 0;

        // ---------- Pre-Function -------- //
        _cold void start_(void);
        _cold _nodiscard std::string ask_(const std::string& command); // the whole reply, NetTorUnavailable
        _cold void stop_(void);

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard std::string tor(void) override;
        _cold _nodiscard xnote::net::TorStatus status(void) override;

        // ------------ Operator ---------- //
        TorService& operator=(const TorService& other) = delete;
        TorService& operator=(TorService&& other) = delete;

        // ---------- Constructor --------- //
        TorService(std::filesystem::path folder): _folder{std::move(folder)} { /* Nothing */ };

        TorService(const TorService& other) = delete;
        TorService(TorService&& other) = delete;

        // ----------- Destructor --------- //
        ~TorService() override;
};

} // namespace end
#endif /* TORSERVICE_H */
