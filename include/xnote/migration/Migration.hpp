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
##  @file Migration.hpp

File Description:
##  Change of the mode of a base
\**************************************************************/

#ifndef MIGRATION_H
    #define MIGRATION_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/Import.hpp" // xnote::transfer::Base, Dataset, Report
    #include <filesystem>                // std::filesystem::path
    #include <string>                    // std::string
    #include <vector>                    // std::vector

namespace xnote::migration { // namespace start
//----------------------------------------------------------------//
/* ENUM, STRUCT */

enum class Change {
    Same, // not a change of mode
    Possible,
    Impossible
};

// What a change of mode does; the keys are the ones of the strings of the web UI (app.mig.w.*, app.mig.no.*)
struct Plan {
    xnote::migration::Change change = xnote::migration::Change::Same;
    std::string reason; // why it is impossible
    std::vector<std::string> warnings;
    int confirmations = 1;
    bool decrypt = false; // encrypted content ends in clear: passphrase and two confirmations
    bool lossy = false;
};

struct Request {
    const xnote::crypto::SecureBuffer* password = nullptr; // seals the backup taken first
    std::filesystem::path backups; // the folder of the backups
    bool confirm = false;
    bool confirmAgain = false;
};

struct Result {
    std::filesystem::path backup;
    xnote::transfer::Report report;
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard xnote::migration::Plan planOf(const std::string_view from, const std::string_view to);
_cold _nodiscard xnote::transfer::Dataset convert(const xnote::transfer::Dataset& source, const std::string_view to); // MigrationImpossible
// Encrypted backup of the source, then the converted records in the target base; the source base is not modified
_cold _nodiscard xnote::migration::Result run(const xnote::transfer::Base& source, const xnote::transfer::Base& target, const xnote::migration::Request& request, const xnote::storage::Author& author); // MigrationImpossible, TransferPasswordRequired, TransferConfirmationRequired, TransferFailure

} // namespace end
#endif /* MIGRATION_H */
