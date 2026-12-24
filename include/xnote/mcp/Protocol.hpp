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
##  @file Protocol.hpp

File Description:
##  JSON-RPC 2.0 messages of the Model Context Protocol
\**************************************************************/

#ifndef PROTOCOL_H
    #define PROTOCOL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <string>          // std::string

namespace xnote::mcp { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// The answer of a tool: a short text for the AI
struct Reply {
    std::string text;
    bool error = false;
};

//----------------------------------------------------------------//
/* CLASS */

// The tools the protocol serves
class IToolHost {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard virtual std::string instructions(void) const = 0;
        _cold _nodiscard virtual std::string list(void) const = 0; // JSON array of the tools of the mode
        _cold _nodiscard virtual std::optional<xnote::mcp::Reply> call(const std::string_view name, const std::string_view arguments) = 0; // empty: no such tool

        // ------------ Operator ---------- //
        IToolHost& operator=(const IToolHost& other) = delete;
        IToolHost& operator=(IToolHost&& other) = delete;

        // ---------- Constructor --------- //
        IToolHost() = default;

        IToolHost(const IToolHost& other) = delete;
        IToolHost(IToolHost&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IToolHost() = default;
};

// JSON-RPC 2.0 messages of MCP: initialize, ping, tools/list, tools/call
class Protocol {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static std::optional<std::string> handle(const std::string_view message, xnote::mcp::IToolHost& host); // empty: a notification, nothing to answer

        // ------------ Operator ---------- //
        Protocol& operator=(const Protocol& other) = delete;
        Protocol& operator=(Protocol&& other) = delete;

        // ---------- Constructor --------- //
        Protocol() = delete;

        Protocol(const Protocol& other) = delete;
        Protocol(Protocol&& other) = delete;

        // ----------- Destructor --------- //
        ~Protocol() = delete;
};

} // namespace end
#endif /* PROTOCOL_H */
