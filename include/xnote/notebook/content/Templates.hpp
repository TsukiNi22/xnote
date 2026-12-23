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
##  @file Templates.hpp

File Description:
##  Templates of pages and journal entries: variables, and the use of one that writes a new page or an entry
\**************************************************************/
#ifndef TEMPLATES_H
    #define TEMPLATES_H
    //----------------------------------------------------------------//
    /* INCLUDE */
    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                 // _cold, _hot, _nodiscard
    #include "xnote/notebook/NotebookType.hpp" // xnote::notebook::UseRequest, Used
    #include "xnote/notebook/IRecords.hpp"     // xnote::notebook::IRecords
    #include <string_view>                     // std::string_view
    #include <string>                          // std::string
namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */
// Contract M4-4A section 2 ("templates") and section 3 ("Template use"). The writes go through the IRecords given:
// pass the validating path (Notebook, or the store of the API) so that the new record is checked and linked.
class Templates {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::string render(const std::string_view body, const std::string_view title, const std::string_view date, const std::string_view time, const std::string_view author); // {{title}}, {{date}}, {{time}}, {{week}}, {{author}}; an unknown name stays as it is
        _hot static xnote::notebook::Used use(xnote::notebook::IRecords& records, const std::string& id, const xnote::notebook::UseRequest& request); // StorageNotFound, StorageConflict, NotebookInvalid, NotebookLimit

        // ------------ Function ---------- //
        _hot _nodiscard static inline std::string blank(void) {return R"({"name":{"en":"Blank page","fr":"Page vierge"},"icon":"wiki","body":"# {{title}}\n\n","kinds":["pages"]})";}; // the template `blank` when no record has this id (JSON)

        // ------------ Operator ---------- //
        Templates& operator=(const Templates& other) = delete;
        Templates& operator=(Templates&& other) = delete;

        // ---------- Constructor --------- //
        Templates() = delete;
        Templates(const Templates& other) = delete;
        Templates(Templates&& other) = delete;

        // ----------- Destructor --------- //
        ~Templates() = default;
};
} // namespace end
#endif /* TEMPLATES_H */
