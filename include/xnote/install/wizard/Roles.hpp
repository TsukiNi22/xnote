/**************************************************************\
 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝
Edition:
##  @date 05/12/2026 by @author Tsukini
File Name:
##  @file Roles.hpp
File Description:
##  Role of the launch: main app, base launcher or serve (ARCHITECTURE section 6, "Install, roles and settings")
\**************************************************************/
#ifndef ROLES_H
    #define ROLES_H
    //----------------------------------------------------------------//
    /* INCLUDE */
    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include "../IBaseOpener.hpp"           // xnote::install::IBaseOpener
    #include <string_view>                  // std::string_view
    #include <filesystem>                   // std::filesystem::path
    #include <optional>                     // std::optional
    #include <cstdint>                      // std::uint8_t
namespace xnote::install { // namespace start
//----------------------------------------------------------------//
/* ENUM */
enum class AppRole: std::uint8_t {
    Main,     // no base next to the binary: wizard, discovery of Open bases, migration
    Launcher, // the install folder holds a base (or one is given): picker, then the app
    Serve,    // xnote serve
};
//----------------------------------------------------------------//
/* STRUCT */
// What the launch says (the core fills it from its options)
struct RoleFacts {
    bool serve = false;                                // xnote serve
    bool baseGiven = false;                            // a base folder on the command line
    bool demo = false;                                 // --demo
    std::optional<std::filesystem::path> basesDir;     // --bases-dir
    std::filesystem::path program;                     // the real folder of the binary (empty = unknown)
};
//----------------------------------------------------------------//
/* CLASS */
// The rule of the role, in one place: the web (GET /session) and the terminal UI ask it
class Roles {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static xnote::install::AppRole detect(const xnote::install::RoleFacts& facts, const xnote::install::IBaseOpener& opener); // serve; else launcher when a base is given, --demo, --bases-dir, or the bases folder next to the binary holds a base; else main
        _cold _nodiscard static std::optional<std::filesystem::path> portableFolder(const xnote::install::RoleFacts& facts); // --bases-dir, else <program>/bases when it exists; none: the user data folder is the only one
        _cold _nodiscard static std::string_view name(const xnote::install::AppRole role); // main, launcher, serve (GET /session appRole)
        // ------------ Operator ---------- //
        Roles& operator=(const Roles& other) = delete;
        Roles& operator=(Roles&& other) = delete;
        // ---------- Constructor --------- //
        Roles() = delete; // static helpers only
        Roles(const Roles& other) = delete;
        Roles(Roles&& other) = delete;
        // ----------- Destructor --------- //
        ~Roles() = default;
};
} // namespace end
#endif /* ROLES_H */
