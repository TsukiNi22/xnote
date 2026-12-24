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
##  @file Item.hpp

File Description:
##  One vault entry between xnote and the other managers
\**************************************************************/

#ifndef ITEM_H
    #define ITEM_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include "xnote/transfer/TransferType.hpp" // xnote::transfer::Dataset
    #include "xnote/core/json/Doc.hpp"         // xnote::json::Doc
    #include <string_view>                     // std::string_view
    #include <string>                          // std::string
    #include <vector>                          // std::vector

namespace xnote::transfer::vault { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Field {
    std::string label;
    std::string value;
    bool secret = false;
};

// One Vault entry between the xnote record and the foreign formats
struct Item {
    std::string type = "account"; // the xnote entry types
    std::string title;
    std::string folder;
    std::string user;
    std::string password;
    std::string url;
    std::string totp; // base32 seed
    std::string notes;
    std::vector<std::string> tags;
    std::vector<xnote::transfer::vault::Field> fields; // everything else
};

//----------------------------------------------------------------//
/* FUNCTION */

_cold _nodiscard std::vector<xnote::transfer::vault::Item> itemsOf(const xnote::transfer::Dataset& dataset);
_cold void append(xnote::transfer::Dataset& dataset, const std::vector<xnote::transfer::vault::Item>& items); // records without id: the base picks it
_cold _nodiscard std::string totpSeed(const std::string_view value); // the seed of an otpauth:// link, else the text without spaces

/* JSON helpers of the formats */
_cold _nodiscard xnote::json::Doc parseJson(const std::string_view text, const char* format); // TransferInvalidFile
_cold _nodiscard std::string jsonText(yyjson_mut_val* object, const std::string_view key); // a string or a number, empty when absent
_cold _nodiscard std::vector<yyjson_mut_val*> jsonList(yyjson_mut_val* object, const std::string_view key); // the items of an array or the values of an object
// ----------- Function ----------- //
_hot inline void jsonPut(yyjson_mut_doc* doc, yyjson_mut_val* object, const char* key, const std::string_view value) {yyjson_mut_obj_add_val(doc, object, key, yyjson_mut_strncpy(doc, value.data(), value.size()));}; // copied

} // namespace end
#endif /* ITEM_H */
