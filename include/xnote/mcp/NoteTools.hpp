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
##  @file NoteTools.hpp

File Description:
##  Tools of the MCP server, thin wrappers of the page routes, filtered by the mode
\**************************************************************/

#ifndef NOTETOOLS_H
    #define NOTETOOLS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>             // _cold, _nodiscard
    #include "../server/ServerType.hpp"    // xnote::server::Request, Response
    #include "Protocol.hpp"                // xnote::mcp::IToolHost, Reply
    #include "Journal.hpp"                 // xnote::mcp::Call, Proposal
    #include "Mode.hpp"                    // xnote::mcp::Mode
    #include <functional>                  // std::function
    #include <string>                      // std::string

namespace xnote::mcp { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// What the tools work on: one base, one mode
struct Scope {
    std::string base; // id of the unlocked Notebook base
    xnote::mcp::Mode mode = xnote::mcp::Mode::Read;
    std::string author; // used when a call gives none
    bool sensitive = false; // the notice goes with every answer
};

// The services behind the tools: the routes of the app, and the journal of the base
struct Services {
    std::function<xnote::server::Response(xnote::server::Request&)> dispatch;
    std::function<void(const xnote::mcp::Call&)> log;
    std::function<std::int64_t(const xnote::mcp::Proposal&)> propose;
};

//----------------------------------------------------------------//
/* CLASS */

// Thin wrappers of the page routes, filtered by the mode: a tool outside of it does not exist (in read mode a write says
// "read-only active"). Stateless between calls: one object per request
class NoteTools: public xnote::mcp::IToolHost {
    private:
        const xnote::mcp::Scope& _scope;
        const xnote::mcp::Services& _services;

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard std::string instructions(void) const override;
        _cold _nodiscard std::string list(void) const override;
        _cold _nodiscard std::optional<xnote::mcp::Reply> call(const std::string_view name, const std::string_view arguments) override;

        // ------------ Operator ---------- //
        NoteTools& operator=(const NoteTools& other) = delete;
        NoteTools& operator=(NoteTools&& other) = delete;

        // ---------- Constructor --------- //
        NoteTools(const xnote::mcp::Scope& scope, const xnote::mcp::Services& services): _scope{scope}, _services{services} { /* Nothing */ };

        NoteTools(const NoteTools& other) = delete;
        NoteTools(NoteTools&& other) = delete;

        // ----------- Destructor --------- //
        ~NoteTools() override = default;
};

} // namespace end
#endif /* NOTETOOLS_H */
