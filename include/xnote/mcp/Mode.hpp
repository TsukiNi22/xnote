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
##  @file Mode.hpp

File Description:
##  The 5 modes of the MCP server and what each one allows
\**************************************************************/

#ifndef MODE_H
    #define MODE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <cstdint>         // std::uint8_t

namespace xnote::mcp { // namespace start
//----------------------------------------------------------------//
/* ENUM */

// The 5 modes of SPEC ("MCP server")
enum class Mode: std::uint8_t {
    Read,        // reads yes, writes no
    Append,      // reads no, writes directly (duplicates, no merge)
    Propose,     // reads no, writes to the inbox
    FullPropose, // reads yes, writes to the inbox
    Full,        // reads yes, writes directly
};

//----------------------------------------------------------------//
/* FUNCTION */

_hot _nodiscard inline std::string_view modeName(const xnote::mcp::Mode mode)
{
    constexpr std::string_view names[] = {"read", "append", "propose", "full-propose", "full"};

    return names[static_cast<std::uint8_t>(mode)];
}

_hot _nodiscard inline std::optional<xnote::mcp::Mode> modeOf(const std::string_view name)
{
    for (std::uint8_t i = 0; i < 5; ++i) {
        if (xnote::mcp::modeName(static_cast<xnote::mcp::Mode>(i)) == name) return static_cast<xnote::mcp::Mode>(i);
    }
    return std::nullopt;
}

_hot _nodiscard inline bool canRead(const xnote::mcp::Mode mode)    {return mode == xnote::mcp::Mode::Read || mode == xnote::mcp::Mode::FullPropose || mode == xnote::mcp::Mode::Full;};
_hot _nodiscard inline bool canAppend(const xnote::mcp::Mode mode)  {return mode == xnote::mcp::Mode::Append || mode == xnote::mcp::Mode::Full;};
_hot _nodiscard inline bool canPropose(const xnote::mcp::Mode mode) {return mode == xnote::mcp::Mode::Propose || mode == xnote::mcp::Mode::FullPropose;};
_hot _nodiscard inline bool canWrite(const xnote::mcp::Mode mode)   {return mode == xnote::mcp::Mode::Full;};

} // namespace end
#endif /* MODE_H */
