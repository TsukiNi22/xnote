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
##  @file Json.hpp

File Description:
##  JSON of the API on yyjson: parse with limits, read fields, write the answers
\**************************************************************/

#ifndef JSON_H
    #define JSON_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <cstdint>         // std::int64_t, std::uint64_t
    #include <cstddef>         // std::size_t
    #include <string>          // std::string

//----------------------------------------------------------------//
/* STRUCT */

struct yyjson_doc;

namespace xnote::api { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Read-only document parsed from a request body; the answers are written by the static helpers
class Json {
    private:
        yyjson_doc* _doc = nullptr;

    public:
        // ---------- Pre-Function -------- //
        /* parsing */
        _hot _nodiscard static xnote::api::Json parse(const std::string_view text, const std::size_t maxSize = 8 << 20); // size limit in bytes (8 MiB)

        /* getter */
        _hot _nodiscard bool isObject(void) const;
        _hot _nodiscard std::optional<std::string> getString(const std::string_view key) const; // member of the root object
        _hot _nodiscard std::optional<std::int64_t> getInt(const std::string_view key) const;
        _hot _nodiscard std::optional<std::string> getRaw(const std::string_view key) const; // member written back as JSON text

        /* writing */
        _hot _nodiscard static std::string data(const std::string_view json, const std::uint64_t rev); // {"data": <json>, "rev": <rev>}
        _hot _nodiscard static std::string error(const std::string_view code, const std::string_view message, const std::string_view info); // {"error": {"code", "message", "info"}}

        // ------------ Operator ---------- //
        Json& operator=(const Json& other) = delete;
        Json& operator=(Json&& other) noexcept {return *this;}; // take the document of other

        // ---------- Constructor --------- //
        Json() = default;
        Json(const Json& other) = delete;
        Json(Json&& other) noexcept; // take the document of other

        // ----------- Destructor --------- //
        ~Json() noexcept; // free the document
};

} // namespace end
#endif /* JSON_H */
