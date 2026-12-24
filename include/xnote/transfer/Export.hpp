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
##  @file Export.hpp

File Description:
##  Export of one base
\**************************************************************/

#ifndef EXPORT_H
    #define EXPORT_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/container/Container.hpp" // xnote::transfer::container::Type
    #include "xnote/storage/blobs/BlobService.hpp"    // xnote::storage::blobs::BlobService
    #include "xnote/transfer/TransferType.hpp"        // xnote::transfer::Dataset, File
    #include "xnote/storage/IRecordStore.hpp"         // xnote::api::IRecordStore
    #include <string>                                 // std::string
    #include <vector>                                 // std::vector

namespace xnote::transfer { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// An unlocked base an export reads or an import writes
struct Base {
    std::string mode;
    std::string name;
    xnote::api::IRecordStore* store = nullptr;
    xnote::storage::blobs::BlobService* blobs = nullptr; // none: no attachment
    bool sensitive = false;
    int level = 0; // protection level (XNOTE_LEVEL_* bits), 0 = open
};

struct Selection {
    std::vector<std::string> kinds; // empty = every kind of the mode
    bool attachments = true;
};

struct ExportRequest {
    std::string format; // xnote, json, xnbak, markdown, html, pdf, obsidian, kdbx, bitwarden, bitwarden-enc, 1pux, proton, csv, graphml, gexf, compact
    xnote::transfer::container::Type container = xnote::transfer::container::Type::Plain;
    int level = 6;
    const xnote::crypto::SecureBuffer* password = nullptr; // never kept
    bool confirmClear = false; // a clear (readable) export needs the two confirmations
    bool confirmClearAgain = false;
};

struct Exported {
    xnote::transfer::File file;
    std::vector<std::string> warnings;
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard bool hasFormat(const std::string_view mode, const std::string_view format);
_cold _nodiscard xnote::transfer::Dataset collect(const xnote::transfer::Base& base, const xnote::transfer::Selection& selection);
// TransferUnsupported (format of another mode), TransferPasswordRequired, TransferConfirmationRequired
_cold _nodiscard xnote::transfer::Exported exportBase(const xnote::transfer::Base& base, const xnote::transfer::Selection& selection, const xnote::transfer::ExportRequest& request);

} // namespace end
#endif /* EXPORT_H */
