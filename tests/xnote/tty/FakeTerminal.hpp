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
##  @file FakeTerminal.hpp

File Description:
##  A terminal made of strings for the unit tests of the terminal UI: no tty, the input is given, the output kept
\**************************************************************/

#ifndef FAKETERMINAL_H
    #define FAKETERMINAL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>             // _cold
    #include "xnote/tty/ITerminal.hpp"     // xnote::tty::ITerminal
    #include <algorithm>                   // std::min
    #include <string>                      // std::string

namespace tests::tty { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class FakeTerminal final: public xnote::tty::ITerminal {
    public:
        xnote::tty::Size sizeNow = {80, 24};
        xnote::tty::Depth depthNow = xnote::tty::Depth::TrueColor;
        std::string input; // bytes to be read
        std::string output; // everything written
        int entered = 0;
        int left = 0;

        void enter(void) override                    {this->entered++;};
        void leave(void) noexcept override           {this->left++;};
        xnote::tty::Size size(void) const override   {return this->sizeNow;};
        xnote::tty::Depth depth(void) const override {return this->depthNow;};

        std::size_t read(const std::span<std::uint8_t> out, const int timeoutMs) override
        {
            (void)timeoutMs;
            if (this->input.empty()) return xnote::tty::ITerminal::END;
            const std::size_t n = std::min(out.size(), this->input.size());

            for (std::size_t i = 0; i < n; i++) out[i] = static_cast<std::uint8_t>(this->input[i]);
            this->input.erase(0, n);
            return n;
        }

        void write(const std::string_view bytes) override {this->output.append(bytes);};
};

} // namespace end
#endif /* FAKETERMINAL_H */
