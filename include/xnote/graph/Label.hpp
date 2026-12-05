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
##  @file Label.hpp
File Description:
##  Labels of the nodes: the title of a record as a JSON string or a language object
\**************************************************************/
#ifndef LABEL_H
    #define LABEL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <string>          // std::string

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Reads a record document (JSON text) for what a node shows; a document that is not an object gives the fallback
class Label {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::string quote(const std::string_view text); // "text" as JSON, control characters escaped
        _hot _nodiscard static std::string of(const std::string& data, const std::string& fallback); // title or name: a JSON string, or {"<lang>": title} when the record has translated titles (`lang`, `tr.<lang>.title`), or a language object kept as it is
        _hot _nodiscard static std::string text(const std::string& data, const std::string_view key); // a string member, empty when missing

        // ------------ Operator ---------- //
        Label& operator=(const Label& other) = delete;
        Label& operator=(Label&& other) = delete;

        // ---------- Constructor --------- //
        Label() = delete; // static helpers only
};

} // namespace end

#endif /* LABEL_H */
