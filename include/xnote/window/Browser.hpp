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
##  @file Browser.hpp

File Description:
##  Window backend on the default browser of the system
\**************************************************************/

#ifndef BROWSER_H
    #define BROWSER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include "xnote/window/IWindow.hpp"     // xnote::window::IWindow
    #include <functional>                   // std::function
    #include <string>                       // std::string

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class Browser final: public xnote::window::IWindow {
    private:
        std::function<void(const std::string&)> _opener; // open_url, or a fake one in the tests

    public:
        // ---------- Pre-Function -------- //
        _cold void open(const std::string& url) override; // checks the address (valid_url), then asks the system

        // ------------ Function ---------- //
        _cold void wait(void) override           {}; // the browser is not followed
        _cold void close(void) noexcept override {}; // not ours to close
        _cold bool focus(void) noexcept override {return false;}; // the browser is not ours
        /* getter */
        _cold _nodiscard bool tracksClose(void) const noexcept override  {return false;};
        _cold _nodiscard bool leavesTraces(void) const noexcept override {return true;};
        _cold _nodiscard std::string name(void) const override           {return "browser";};

        // ------------ Operator ---------- //
        Browser& operator=(const Browser& other) = delete;
        Browser& operator=(Browser&& other) = delete;

        // ---------- Constructor --------- //
        Browser(); // the system browser
        explicit Browser(std::function<void(const std::string&)> opener);
        Browser(const Browser& other) = delete;
        Browser(Browser&& other) = delete;

        // ----------- Destructor --------- //
        ~Browser() override = default;
};

} // namespace end
#endif /* BROWSER_H */
