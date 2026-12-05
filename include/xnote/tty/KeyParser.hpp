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
##  @file KeyParser.hpp

File Description:
##  Keys from the bytes of a terminal: UTF-8 characters, escape sequences (arrows, F1, mouse), Ctrl keys
\**************************************************************/

#ifndef KEYPARSER_H
    #define KEYPARSER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>     // _cold, _hot, _nodiscard
    #include "TtyType.hpp"         // Key
    #include <cstdint>             // std::uint8_t
    #include <cstddef>             // std::size_t
    #include <vector>              // std::vector
    #include <array>               // std::array
    #include <span>                // std::span

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Bytes in, keys out. A lone ESC stays pending (it may start a sequence) until flush(): the loop calls it when no byte came
// for a short while. The bytes wait in a fixed buffer wiped after each use (a typed passphrase passes through here)
class KeyParser {
    private:
        static constexpr std::size_t LIMIT = 64; // a longer unfinished sequence is dropped

        std::array<std::uint8_t, KeyParser::LIMIT> _pending{};
        std::size_t _size = 0;

        // ---------- Pre-Function -------- //
        _hot _nodiscard std::size_t parse_(const std::span<const std::uint8_t> bytes, xnote::tty::Key& key, bool& complete) const; // bytes used by the first key, 0 when more are needed

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard std::vector<xnote::tty::Key> feed(const std::span<const std::uint8_t> bytes);
        _cold _nodiscard std::vector<xnote::tty::Key> flush(void); // the pending ESC is the Escape key; an unfinished sequence is dropped

        // ------------ Function ---------- //
        /* getter */
        _hot _nodiscard inline bool pending(void) const {return this->_size > 0;};

        // ----------- Destructor --------- //
        ~KeyParser();
};

} // namespace end
#endif /* KEYPARSER_H */
