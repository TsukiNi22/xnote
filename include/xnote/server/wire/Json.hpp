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
##  JSON of the API on yyjson: parse with limits, read fields, edit and write the answers
\**************************************************************/

#ifndef SERVER_JSON_H
    #define SERVER_JSON_H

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
    #include <vector>          // std::vector

//----------------------------------------------------------------//
/* STRUCT */

struct yyjson_doc;

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Read-only document parsed from a request body; the answers are written by the static helpers
class Json {
    private:
        yyjson_doc* _doc = nullptr;

    public:
        // ---------- Pre-Function -------- //
        /* parsing */
        _hot _nodiscard static xnote::server::Json parse(const std::string_view text, const std::size_t maxSize = 8 << 20, const std::size_t maxDepth = 64); // ApiBadRequest (not JSON, too deep, too many values), ServerPayloadTooLarge

        /* getter */
        _hot _nodiscard bool isObject(void) const;                                  // the root is an object
        _hot _nodiscard bool isObject(const std::string_view key) const;            // the member exists and is an object
        _hot _nodiscard bool has(const std::string_view key) const;                 // member of the root object (null included)
        _hot _nodiscard std::optional<std::string> getString(const std::string_view key) const; // only a JSON string
        _hot _nodiscard std::optional<std::int64_t> getInt(const std::string_view key) const;   // only an integer
        _hot _nodiscard std::optional<std::string> getRaw(const std::string_view key) const;    // member written back as JSON text

        /* tools on JSON text (the text is trusted: it comes from the base or from a parsed body) */
        _hot _nodiscard static std::string escape(const std::string_view text); // "text" with the quotes, control characters escaped
        _hot _nodiscard static std::string pick(const std::string_view json, const std::vector<std::string>& keys); // the object reduced to these members
        _hot _nodiscard static std::string mergePatch(const std::string_view target, const std::string_view patch); // RFC 7386

        /* writing */
        _hot _nodiscard static std::string data(const std::string_view json, const std::uint64_t rev); // {"data": <json>, "rev": <rev>}
        _hot _nodiscard static std::string error(const std::string_view code, const std::string_view message, const std::string_view infoJson = {}); // {"error": {"code", "message", "info"}}, info = JSON text, empty = null

        // ------------ Operator ---------- //
        Json& operator=(const Json& other) = delete;
        Json& operator=(Json&& other) noexcept; // take the document of other

        // ---------- Constructor --------- //
        Json() = default;
        Json(const Json& other) = delete;
        Json(Json&& other) noexcept; // take the document of other

        // ----------- Destructor --------- //
        ~Json() noexcept; // free the document
};

} // namespace end
#endif /* SERVER_JSON_H */
