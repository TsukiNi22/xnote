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
##  @file Native.hpp

File Description:
##  Native xnote and JSON formats
\**************************************************************/

#ifndef NATIVE_H
    #define NATIVE_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/TransferType.hpp" // xnote::transfer::Dataset, File
    #include <string_view>                     // std::string_view
    #include <vector>                          // std::vector

namespace xnote::transfer::format::native { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The whole base without loss. Archive members of a .xnote: manifest.json, records.json and blobs/<id>; the JSON form
// is one document with the attachments in base64. A .xnbak is a sealed .xnote (see container::seal)
_cold _nodiscard std::vector<xnote::transfer::File> write(const xnote::transfer::Dataset& dataset);
_cold _nodiscard xnote::transfer::Dataset read(const std::vector<xnote::transfer::File>& files); // TransferInvalidFile
_cold _nodiscard xnote::transfer::File writeJson(const xnote::transfer::Dataset& dataset);
_cold _nodiscard xnote::transfer::Dataset readJson(const std::string_view text); // TransferInvalidFile
_cold _nodiscard bool isJson(const std::string_view text); // a JSON export of xnote

} // namespace end
#endif /* NATIVE_H */
