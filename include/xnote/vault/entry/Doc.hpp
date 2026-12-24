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
##  @file Doc.hpp

File Description:
##  JSON document whose memory is wiped
\**************************************************************/

#ifndef DOC_H
    #define DOC_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <yyjson.h>        // yyjson_mut_*
    #include <cstddef>         // std::size_t
    #include <string>          // std::string

namespace xnote::vault { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Mutable JSON document whose memory is zeroed on free: every text that holds a secret goes through it
class Doc {
    private:
        yyjson_mut_doc* _doc = nullptr;

    public:
        // ---------- Pre-Function -------- //
        /* parsing: empty when the text is not a JSON object */
        _hot _nodiscard static std::optional<xnote::vault::Doc> parse(const std::string_view text);

        /* writing */
        _hot _nodiscard std::string write(void) const; // the whole document
        _hot _nodiscard static std::string write(const yyjson_mut_val* value); // one value

        /* getter */
        _hot _nodiscard yyjson_mut_val* root(void) const;

        /* members of an object (nullptr / empty when absent or of another type) */
        _hot _nodiscard static std::optional<std::string_view> text(yyjson_mut_val* object, const std::string_view key);
        _hot static void set(yyjson_mut_doc* doc, yyjson_mut_val* object, const std::string_view key, yyjson_mut_val* value); // replaces every member of this name

        // ----------- Function ----------- //
        _hot _nodiscard inline yyjson_mut_doc* get(void) const                                                   {return this->_doc;};
        _hot _nodiscard static inline yyjson_mut_val* member(yyjson_mut_val* object, const std::string_view key) {return yyjson_mut_obj_getn(object, key.data(), key.size());};
        _hot _nodiscard static inline bool flag(yyjson_mut_val* object, const std::string_view key)              {return yyjson_mut_is_true(yyjson_mut_obj_getn(object, key.data(), key.size()));}; // true only for a JSON true

        // ------------ Operator ---------- //
        Doc& operator=(const Doc& other) = delete;
        Doc& operator=(Doc&& other) noexcept; // take the document of other

        // ---------- Constructor --------- //
        Doc() = default;
        Doc(const Doc& other) = delete;
        Doc(Doc&& other) noexcept; // take the document of other

        // ----------- Destructor --------- //
        ~Doc() noexcept; // zero and free the document
};

} // namespace end
#endif /* DOC_H */
