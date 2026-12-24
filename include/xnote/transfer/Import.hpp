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
##  @file Import.hpp

File Description:
##  Import into a base
\**************************************************************/

#ifndef IMPORT_H
    #define IMPORT_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/Export.hpp" // xnote::transfer::Base, Selection, Dataset, File
    #include <cstddef>                   // std::size_t
    #include <string>                    // std::string
    #include <vector>                    // std::vector
    #include <map>                       // std::map

namespace xnote::transfer { // namespace start
//----------------------------------------------------------------//
/* ENUM, STRUCT */

enum class Conflict {
    Keep,    // the record of the base stays, the imported one is skipped
    Replace, // the imported one takes its place (history kept)
    Rename   // both: the imported one under a new id, its title marked
};

struct Parsed {
    std::string format; // the format which was recognised
    xnote::transfer::Dataset dataset;
};

struct Preview {
    std::map<std::string, std::size_t> counts; // by kind
    std::vector<std::string> conflicts; // titles, the first ones
    std::size_t conflictCount = 0;
};

struct Report {
    std::size_t created = 0;
    std::size_t replaced = 0;
    std::size_t skipped = 0;
    std::size_t refused = 0; // rejected by the checks of the base
    std::size_t attachments = 0;
    std::vector<std::string> warnings;
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard xnote::transfer::Conflict conflictOf(const std::string_view name); // keep, replace, rename; TransferUnsupported
// Recognises an archive by its bytes and a data file by its name and content; hint forces a format (empty = guess)
_cold _nodiscard xnote::transfer::Parsed readImport(xnote::transfer::File file, const xnote::crypto::SecureBuffer* password, const std::string_view hint); // TransferUnsupported, TransferInvalidFile, TransferPasswordRequired, TransferWrongPassword
_cold _nodiscard xnote::transfer::Preview preview(const xnote::transfer::Dataset& dataset, const xnote::transfer::Base& target); // TransferUnsupported (another mode)
_cold _nodiscard xnote::transfer::Report apply(const xnote::transfer::Dataset& dataset, const xnote::transfer::Base& target, const xnote::transfer::Selection& selection, const xnote::transfer::Conflict conflict, const xnote::storage::Author& author);

} // namespace end
#endif /* IMPORT_H */
