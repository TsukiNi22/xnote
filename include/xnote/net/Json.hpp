/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Json.hpp

File Description:
##  Reading the JSON answers of the services: any root, nothing written
\**************************************************************/

#ifndef JSON_H
    #define JSON_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* attributes */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard

    /* type */
    #include <string_view>     // std::string_view
    #include <yyjson.h>        // yyjson_doc, yyjson_val
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::net { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class Json {
    private:
        yyjson_doc* _doc = nullptr;

    public:
        // ---------- Pre-Function -------- //
        /* members, empty or nullptr when absent or of another type */
        _cold _nodiscard static std::string text(yyjson_val* object, const char* key); // a number is written in digits
        _cold _nodiscard static std::vector<yyjson_val*> items(yyjson_val* array);

        // ----------- Function ----------- //
        _cold _nodiscard inline yyjson_val* root(void) const                                   {return yyjson_doc_get_root(this->_doc);}; // nullptr when the text is not JSON
        _cold _nodiscard static inline yyjson_val* member(yyjson_val* object, const char* key) {return yyjson_obj_get(object, key);};

        // ------------ Operator ---------- //
        Json& operator=(const Json& other) = delete;
        Json& operator=(Json&& other) = delete;

        // ---------- Constructor --------- //
        explicit Json(const std::string_view text);
        Json(const Json& other) = delete;
        Json(Json&& other) = delete;

        // ----------- Destructor --------- //
        ~Json() noexcept;
};

} // namespace end
#endif /* JSON_H */
