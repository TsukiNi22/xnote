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
##  @file ApiType.hpp

File Description:
##  Types of the api: base entry of the registry, session information
\**************************************************************/

#ifndef APITYPE_H
    #define APITYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <string> // std::string

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// One base of the install as GET /bases lists it
struct BaseInfo {
    std::string id; // used in the routes: /b/{id}/...
    std::string alias; // listing name in the picker (the id when empty)
    std::string displayName; // custom listing name of a sealed base (clear text), empty = none
    std::string mode; // notebook, profiler, vault
    std::string kind = "open"; // open, sealed
    int level = 0; // protection level: encrypted (1) + sensitive (2)
    std::string name; // real name (null on the wire while the base is locked)
    std::string owner;
    std::string created; // ISO date, ex: 2026-12-04
    bool locked = false; // sealed base not unlocked: its records answer 423
    bool open = true; // the base opened by this window (the store takes the first unlocked base of its mode, this one first)
    bool readOnly = false; // every write answers 403 storage.read_only
    bool refused = false; // the main app role does not open it (level above 0)
};

// GET /session
struct SessionInfo {
    std::string role = "owner"; // owner, or a paired device in server mode
    std::string appRole = "launcher"; // main, launcher, serve (ARCHITECTURE section 6, "Install, roles and settings")
    std::string version; // the xnote version
    std::string lang = "en"; // UI language
    std::string route = "direct"; // network route: direct, tor
    std::string windowKind = "none"; // the front-end the core chose: webview, app, browser, none (the address is printed) or tty (ARCHITECTURE section 6)
    std::string windowName; // the backend, ex: webkitgtk-6.0, chromium, browser; empty when none
    bool readOnly = false;
    std::string launchBase; // id of the locked base given on the command line: the picker selects it and asks its passphrase (empty = none)
};

} // namespace end
#endif /* APITYPE_H */
