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
##  @file Assets.hpp

File Description:
##  Files of the web UI: the embedded pack, or a folder (--web-dir)
\**************************************************************/

#ifndef ASSETS_H
    #define ASSETS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <filesystem>      // std::filesystem::path
    #include <optional>        // std::optional
    #include <string>          // std::string

namespace xnote::ui { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Asset {
    std::string mime; // Content-Type
    std::string etag; // SHA-256 of the content (hex), for If-None-Match
    std::string body;
    bool gzip = false; // body compressed (Content-Encoding: gzip)
};

//----------------------------------------------------------------//
/* CLASS */

class Assets {
    private:
        std::optional<std::filesystem::path> _webDir; // none = the embedded pack

    public:
        // ---------- Pre-Function -------- //
        _cold void setWebDir(const std::filesystem::path& folder); // serve this folder instead of the embedded pack (Debug builds)
        _hot _nodiscard std::optional<xnote::ui::Asset> find(const std::string_view path) const; // "/" = /index.html, none = 404

        // ------------ Operator ---------- //
        Assets& operator=(const Assets& other) = delete;
        Assets& operator=(Assets&& other) = delete;

        // ---------- Constructor --------- //
        Assets() = default;
        Assets(const Assets& other) = delete;
        Assets(Assets&& other) = delete;

        // ----------- Destructor --------- //
        ~Assets() = default;
};

} // namespace end
#endif /* ASSETS_H */
