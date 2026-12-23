/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file ContentSettings.hpp

File Description:
##  Content languages and default author of a base: one record, defaults, partial update, rules
\**************************************************************/
#ifndef CONTENTSETTINGS_H
    #define CONTENTSETTINGS_H
    //----------------------------------------------------------------//
    /* INCLUDE */
    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                 // _cold, _hot, _nodiscard
    #include "xnote/notebook/IRecords.hpp"     // xnote::notebook::IRecords
    #include <string_view>                     // std::string_view
    #include <string>                          // std::string
namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */
// The record `settings` / `content` (ARCHITECTURE section 6, contract M4-4A section 4). The stored JSON is
// {"content": {langs, defaultLang, fallback, untranslatedTags}, "author": {name, lang}}; every function takes it as stored (empty = none yet)
class ContentSettings {
    public:
        static constexpr const char* kind = "settings";
        static constexpr const char* id = "content";

        // ---------- Pre-Function -------- //
        _cold _nodiscard static std::string view(const std::string_view stored, const std::string_view known); // the stored settings over the defaults, "known" (JSON list of names) added
        _hot _nodiscard static std::string merge(const std::string_view stored, const std::string_view patch); // the new value to store; NotebookInvalid (message = member and rule)
        _hot _nodiscard static std::string authorLang(const std::string_view stored); // author.lang, "en" by default
        _hot _nodiscard static std::string knownNames(const xnote::notebook::IRecords& records, const std::string_view stored); // JSON list: the default author and the authors of the pages, 64 at most, sorted

        // ------------ Operator ---------- //
        ContentSettings& operator=(const ContentSettings& other) = delete;
        ContentSettings& operator=(ContentSettings&& other) = delete;

        // ---------- Constructor --------- //
        ContentSettings() = delete;
        ContentSettings(const ContentSettings& other) = delete;
        ContentSettings(ContentSettings&& other) = delete;

        // ----------- Destructor --------- //
        ~ContentSettings() = default;
};
} // namespace end
#endif /* CONTENTSETTINGS_H */
