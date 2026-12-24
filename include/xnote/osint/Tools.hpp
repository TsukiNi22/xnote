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
##  @file Tools.hpp

File Description:
##  The external OSINT tools: found on PATH, run as a child, their output only read
\**************************************************************/

#ifndef TOOLS_H
    #define TOOLS_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/osint/Lookups.hpp" // xnote::osint::LookupRequest
    #include "xnote/osint/Answer.hpp"  // xnote::osint::Answer, Row
    #include <string_view>             // std::string_view
    #include <filesystem>              // std::filesystem::path
    #include <string>                  // std::string
    #include <vector>                  // std::vector

namespace xnote::osint { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// Gives the program to start its folder and its TMPDIR (Linux: through env). Windows: command and args stay as they are
_cold void run_in_folder(std::string& command, std::vector<std::string>& args, const std::filesystem::path& folder);

//----------------------------------------------------------------//
/* STRUCT */

struct ToolStatus {
    std::string id;
    std::string path; // empty when not installed
    bool proxy = false; // can follow Tor or a SOCKS proxy; the others run on the direct route only
};

//----------------------------------------------------------------//
/* CLASS */

class IToolRunner {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard virtual std::vector<xnote::osint::ToolStatus> detect(void) const = 0;
        _cold _nodiscard virtual xnote::osint::Answer run(const xnote::osint::LookupRequest& request) const = 0; // OsintInvalidSeed, OsintToolMissing, NetRequestFailed

        // ------------ Operator ---------- //
        IToolRunner& operator=(const IToolRunner& other) = delete;
        IToolRunner& operator=(IToolRunner&& other) = delete;

        // ---------- Constructor --------- //
        IToolRunner() = default;
        IToolRunner(const IToolRunner& other) = delete;
        IToolRunner(IToolRunner&& other) = delete;

        // ----------- Destructor --------- //
        virtual ~IToolRunner() = default;
};

class ToolRunner final: public xnote::osint::IToolRunner {
    private:
        std::filesystem::path _folder; // of the temporary folders, in memory when the system gives one

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard std::vector<xnote::osint::ToolStatus> detect(void) const override;
        _cold _nodiscard xnote::osint::Answer run(const xnote::osint::LookupRequest& request) const override;

        // ------------ Operator ---------- //
        ToolRunner& operator=(const ToolRunner& other) = delete;
        ToolRunner& operator=(ToolRunner&& other) = delete;

        // ---------- Constructor --------- //
        explicit ToolRunner(std::filesystem::path folder): _folder(std::move(folder)) {};
        ToolRunner(const ToolRunner& other) = delete;
        ToolRunner(ToolRunner&& other) = delete;

        // ----------- Destructor --------- //
        ~ToolRunner() override = default;
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard std::vector<std::string> toolArguments(const xnote::osint::LookupRequest& request); // no shell: one argument each; OsintInvalidSeed, OsintToolMissing
_cold _nodiscard std::vector<xnote::osint::Row> toolRows(const std::string_view id, const std::string_view output, const std::string_view seed);

} // namespace end
#endif /* TOOLS_H */
