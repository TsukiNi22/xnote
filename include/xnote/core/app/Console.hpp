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
##  @file Console.hpp

File Description:
##  Console of the user: UTF-8 text while xnote runs (Windows)
\**************************************************************/

#ifndef CONSOLE_H
    #define CONSOLE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold

namespace xnote::core { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Windows: the code page of the console is UTF-8 while the object lives, then given back. Nothing to do on Linux
class ConsoleUtf8 {
    private:
        unsigned _page = 0; // the code page to give back, 0: no console

    public:
        // ------------ Operator ---------- //
        ConsoleUtf8& operator=(const ConsoleUtf8& other) = delete;
        ConsoleUtf8& operator=(ConsoleUtf8&& other) = delete;

        // ---------- Constructor --------- //
        _cold ConsoleUtf8();
        ConsoleUtf8(const ConsoleUtf8& other) = delete;
        ConsoleUtf8(ConsoleUtf8&& other) = delete;

        // ----------- Destructor --------- //
        _cold ~ConsoleUtf8();
};

} // namespace end
#endif /* CONSOLE_H */
