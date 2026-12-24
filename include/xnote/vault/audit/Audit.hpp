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
##  @file Audit.hpp

File Description:
##  Health of the entries: weak, reused, old, expired
\**************************************************************/

#ifndef AUDIT_H
    #define AUDIT_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <cstdint>         // std::int64_t
    #include <string>          // std::string
    #include <vector>          // std::vector

    #define XNOTE_VAULT_SOON_DAYS 60 // an expiry this close is announced
    #define XNOTE_VAULT_OLD_DAYS 365 // age of a password that should change

namespace xnote::vault { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct AuditItem {
    std::string id;
    std::string_view data; // the stored entry, secrets included (nothing of them goes in the report)
    std::int64_t updated = 0; // unix time (ms) of the record
};

//----------------------------------------------------------------//
/* FUNCTION */

// {weak, reused, old, expired, soon, rotation, groups, score, checked, atRisk}: ids, days and verdicts only.
// today: days since 1970-01-01. VaultCryptoFailure
_cold _nodiscard std::string audit(const std::vector<xnote::vault::AuditItem>& items, const std::int64_t today);

} // namespace end
#endif /* AUDIT_H */
