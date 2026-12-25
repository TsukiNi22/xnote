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
##  @file CoreType.hpp

File Description:
##  Types of the core: role, command line options, third-party code
\**************************************************************/

#ifndef CORETYPE_H
    #define CORETYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <string_view> // std::string_view
    #include <functional>  // std::function
    #include <filesystem>  // std::filesystem::path
    #include <optional>    // std::optional
    #include <cstdint>     // std::uint8_t, std::uint16_t, std::uint32_t
    #include <string>      // std::string

namespace xnote::core { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class Role: std::uint8_t {
    App, // window (or browser) on the local server
    Serve, // server only, no window (xnote serve)
    Tty, // terminal UI (--tty)
};

//----------------------------------------------------------------//
/* STRUCT */

struct Options {
    xnote::core::Role role = xnote::core::Role::App;
    std::optional<std::filesystem::path> base; // base folder given on the command line (none = the bases next to the binary)
    std::optional<std::filesystem::path> webDir; // serve the UI from this folder instead of the embedded pack
    std::optional<std::filesystem::path> basesDir; // install folder: where the picker looks for bases and creates the new ones (none = see install_roots)
    std::optional<std::uint32_t> heartbeatTtl; // seconds without a heartbeat of the page before a sensitive base is wiped (none = 20)
    std::uint16_t port = 0; // port of the local server, 0 = random free port
    std::string reach; // xnote serve: "lan", "tailscale" or "other" = the server mode too (empty = loopback only)
    std::string bind; // the address of --bind
    std::string windowChoice = "auto"; // --window: auto, webview, app, browser or none (validated at the parsing, read by window::parse_choice)
    bool noWindow = false; // print the address instead of opening a window (the same as --window none)
    bool demo = false; // open a generated base of fake data
    bool licenses = false; // print the third-party code and its licenses, then exit
    bool version = false; // print the version, then exit
    std::string completion; // --completion: the shell asked, replaced by its script once every argument is read; printed then exit
};

// What the run loop drives: the real server (App), or a fake one in the unit tests
struct Service {
    std::function<void(void)> start; // bind and serve on its own threads
    std::function<std::string(void)> launchUrl; // the page to open, with its single use ticket
    std::function<void(void)> stop; // idempotent
};

struct ThirdParty {
    std::string_view name;
    std::string_view version;
    std::string_view license; // SPDX identifier, or "Public domain"
    std::string_view url;
};

} // namespace end
#endif /* CORETYPE_H */
