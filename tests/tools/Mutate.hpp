/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Mutate.hpp

File Description:
##  Deterministic mutations of an input, to fuzz a parser inside the unit tests
\**************************************************************/

#ifndef MUTATE_H
    #define MUTATE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp> // IException
    #include <string_view>     // std::string_view
    #include <string>          // std::string
    #include <random>          // std::mt19937

namespace tests::tools { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// A copy of the seed with a few changes: bytes flipped, cut, repeated or replaced by the separators parsers look for.
// The same generator state gives the same input, so a failure can be run again
inline std::string mutate(const std::string_view seed, std::mt19937& random)
{
    static constexpr std::string_view TOKENS = "{}[]\",:<>/\\\n\r\t#%&=?;-.0123456789";
    std::string out(seed);
    const std::size_t changes = 1 + random() % 8;

    for (std::size_t change = 0; change < changes; change++) {
        const std::size_t at = out.empty() ? 0 : random() % out.size();

        switch (random() % 6) {
            case 0: if (!out.empty()) out[at] = static_cast<char>(random()); break;
            case 1: out.resize(at); break;
            case 2: out.insert(at, 1, TOKENS[random() % TOKENS.size()]); break;
            case 3: if (!out.empty()) out.erase(at, 1 + random() % 16); break;
            case 4: out.insert(at, out.substr(random() % (out.size() + 1), random() % 256)); break;
            default: out.insert(at, std::string(1 + random() % 64, TOKENS[random() % TOKENS.size()])); break;
        }
    }
    return out;
}

// The parser answers or refuses with its own exception: anything else (std::exception, crash, sanitizer) fails the test
template <typename Function>
void survives(Function function)
{
    try {
        function();
    } catch (const utils::exception::IException&) {
        return;
    }
}

} // namespace end
#endif /* MUTATE_H */
