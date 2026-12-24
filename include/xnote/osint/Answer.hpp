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
##  @file Answer.hpp

File Description:
##  A seed, and what a source answered about it (the shape the findings inbox of the web UI takes)
\**************************************************************/

#ifndef ANSWER_H
    #define ANSWER_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::osint { // namespace start
//----------------------------------------------------------------//
/* ENUM, STRUCT */

enum class Seed {
    Username,
    Email,
    Phone,
    Domain,
    Ip,
    Name, // a person or a company
    Place
};

struct Row {
    std::string kind; // of the web UI: account, profile, mx, breach, subdomain...
    std::string value;
    std::string name = ""; // of the entity it could become, the value when empty
    std::string url = "";
    std::string note = "";
};

struct Answer {
    std::string tool;
    std::string seedType;
    std::string seed;
    std::vector<xnote::osint::Row> rows;
    std::string raw; // as received, capped: kept only when the user keeps it as evidence
    std::string fingerprint; // SHA-256 of raw
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard std::optional<xnote::osint::Seed> seedOf(const std::string_view name); // username, email, phone, domain, ip, name, place
_cold _nodiscard bool isValidSeed(const xnote::osint::Seed type, const std::string_view value); // nothing that reads as an option or a command

} // namespace end
#endif /* ANSWER_H */
