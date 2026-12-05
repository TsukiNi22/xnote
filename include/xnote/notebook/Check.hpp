/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Check.hpp

File Description:
##  Validation of the records of the Notebook: limits, fields, content languages, author names
\**************************************************************/

#ifndef CHECK_H
    #define CHECK_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                 // _cold, _hot, _nodiscard
    #include "xnote/notebook/NotebookType.hpp" // xnote::notebook::Limits
    #include "xnote/storage/StorageType.hpp"   // xnote::storage::Author
    #include <string_view>                     // std::string_view
    #include <string>                          // std::string

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Every function takes the JSON text sent by the client and gives the normalized JSON text to store.
// A field it does not know stays as it is; one it knows is checked, trimmed and cleaned.
// NotebookInvalid (message = field and rule) or NotebookLimit when the data is refused.
class Check {
    public:
        // ---------- Pre-Function -------- //
        /* kinds */
        _hot _nodiscard static std::string normalize(const std::string_view kind, const std::string_view json, const xnote::storage::Author& author, const std::string_view defaultLang = "en"); // NotebookUnknownKind for a kind outside the mode; defaultLang: the lang of a record that has none
        _hot _nodiscard static std::string page(const std::string_view json, const xnote::storage::Author& author, const std::string_view defaultLang = "en"); // title, folder, tags, body, authors, lang, tr
        _hot _nodiscard static std::string journal(const std::string_view json, const std::string_view defaultLang = "en"); // date, mood, body, tags, tasks, events, lang, tr
        _hot _nodiscard static std::string task(const std::string_view json, const std::string_view defaultLang = "en"); // title, done, doneAt, priority, due, page, note, tags, lang, tr
        _hot _nodiscard static std::string calendar(const std::string_view json, const std::string_view defaultLang = "en"); // title, date, end, time, endTime, kind, note, tags, lang, tr
        _hot _nodiscard static std::string bookmark(const std::string_view json, const std::string_view defaultLang = "en"); // url, title, site, notes, tags, saved, preview, lang, tr
        _hot _nodiscard static std::string snippet(const std::string_view json, const std::string_view defaultLang = "en"); // title, syntax, code, desc, tags, lang, tr
        _hot _nodiscard static std::string templ(const std::string_view json); // name, desc, icon, body (texts or objects by language), kinds
        _hot _nodiscard static std::string other(const std::string_view json); // media, tables: a JSON object within the limits
        /* values */
        _cold _nodiscard static std::string name(const std::string_view raw); // author name: control characters out, spaces collapsed, cut at Limits::name; empty when nothing is left
        _cold _nodiscard static xnote::storage::Author author(const std::string_view name, const bool ai); // the name above, "user" when empty
        _cold _nodiscard static std::string today(void); // the local day of this machine, YYYY-MM-DD
        _cold _nodiscard static bool isDate(const std::string_view text); // YYYY-MM-DD, a real day number
        _cold _nodiscard static bool isLang(const std::string_view text); // 2 or 3 lower case letters (en, fr, fil)

        // ------------ Operator ---------- //
        Check& operator=(const Check& other) = delete;
        Check& operator=(Check&& other) = delete;

        // ---------- Constructor --------- //
        Check() = delete;
        Check(const Check& other) = delete;
        Check(Check&& other) = delete;

        // ----------- Destructor --------- //
        ~Check() = default;
};

} // namespace end
#endif /* CHECK_H */
