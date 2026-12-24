/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file IAssets.hpp

File Description:
##  Files of the web UI as the server answers them: implemented by ui/Assets, given to the core by main
\**************************************************************/

#ifndef IASSETS_H
    #define IASSETS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>   // _cold, _hot, _nodiscard
    #include "ServerType.hpp"    // xnote::server::Request, Response
    #include <filesystem>        // std::filesystem::path

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class IAssets {
    public:
        // ---------- Pre-Function -------- //
        _cold virtual void setWebDir(const std::filesystem::path& folder) = 0; // serve this folder instead of the embedded pack, UiWebDirInvalid without index.html
        _hot _nodiscard virtual xnote::server::Response serve(const xnote::server::Request& request) const = 0; // GET: the file with its cache headers, 304, 404, 405
        _cold virtual void setNoStore(void) noexcept = 0; // a sensitive base: never kept by the browser again

        // ------------ Operator ---------- //
        IAssets& operator=(const IAssets& other) = delete;
        IAssets& operator=(IAssets&& other) = delete;

        // ---------- Constructor --------- //
        IAssets() = default;
        IAssets(const IAssets& other) = delete;
        IAssets(IAssets&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IAssets() = default;
};

} // namespace end
#endif /* IASSETS_H */
