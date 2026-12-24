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
    #include <utils/utils.hpp>              // _cold, _hot, _nodiscard
    #include "xnote/server/ServerType.hpp"  // xnote::server::Request, Response
    #include "xnote/server/IAssets.hpp"     // xnote::server::IAssets
    #include <string_view>                  // std::string_view
    #include <filesystem>                   // std::filesystem::path
    #include <optional>                     // std::optional
    #include <atomic>                       // std::atomic
    #include <string>                       // std::string
    #include <vector>                       // std::vector

//----------------------------------------------------------------//
/* PROTOTYPE */

namespace xnote::server { // namespace start
class Router;
} // namespace end

namespace xnote::ui { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Asset {
    std::string mime; // Content-Type
    std::string etag; // SHA-256 of the content (hex), for If-None-Match; empty from a folder (--web-dir)
    std::string body;
    bool gzip = false; // body compressed (Content-Encoding: gzip)
};

//----------------------------------------------------------------//
/* CLASS */

class Assets: public xnote::server::IAssets {
    private:
        std::optional<std::filesystem::path> _webDir; // none = the embedded pack
        std::atomic<bool> _noStore = false; // a sensitive base was unlocked: never kept by the browser, until the app ends

    public:
        // ---------- Pre-Function -------- //
        _cold void setWebDir(const std::filesystem::path& folder) override; // serve this folder instead of the embedded pack (Debug builds), UiWebDirInvalid without index.html
        _hot _nodiscard std::optional<xnote::ui::Asset> find(const std::string_view path) const; // "/" = /index.html, none = 404
        _cold _nodiscard std::vector<std::string> paths(void) const; // every served path, ex: /index.html (a folder is read at the call)
        _hot _nodiscard xnote::server::Response serve(const xnote::server::Request& request) const override; // GET: the asset with its ETag and cache headers, 304 on If-None-Match, 404, 405
        _cold void mount(xnote::server::Router& router) const; // GET routes of "/" and of paths(); this object must outlive the router

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline bool fromFolder(void) const {return this->_webDir.has_value();};
        _hot _nodiscard inline bool noStore(void) const     {return this->_noStore.load();};

        /* setter */
        _cold inline void setNoStore(void) noexcept override {this->_noStore.store(true);}; // once a sensitive base is unlocked (or the app was launched for one): no-store, no ETag, no 304 from now on; never undone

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
