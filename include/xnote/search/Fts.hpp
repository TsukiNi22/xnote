/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 23/12/2026 by @author Tsukini

File Name:
##  @file Fts.hpp

File Description:
##  Shared SQL pieces of the queries on the full-text index
\**************************************************************/

#ifndef FTS_H
    #define FTS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp> // _nodiscard, IException, ErrorException, InternalCode, ExternalCode
    #include <string_view>     // std::string_view
    #include <type_traits>     // std::invoke_result_t
    #include <string>          // std::string

namespace xnote::search::fts { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

// The table of a row (its columns) as the SQL of the triggers gives it, else NULL
inline constexpr const char* PARENT = "CASE WHEN r.kind = 'rows' THEN (SELECT t.data FROM records t WHERE t.kind = 'tables' AND t.id = json_extract(r.data, '$.table') AND t.deleted = 0) END";

//----------------------------------------------------------------//
/* FUNCTION */

// FTS5 string: the text between double quotes, the quotes doubled
_nodiscard inline std::string quote(const std::string_view text)
{
    std::string out = "\"";

    for (const char c: text)
        out += c == '"' ? std::string("\"\"") : std::string(1, c);
    return out + "\"";
}

// SQLITE_CORRUPT of the index (StorageBaseInvalid from the statements) is SearchIndexDamaged
template<typename Fn, typename R = std::invoke_result_t<Fn>>
R guarded(Fn fn)
{
    try {
        return fn();
    } catch (const utils::exception::IException& e) {
        if (e.getCode() == static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageBaseInvalid))
            throw utils::exception::ErrorException(utils::exception::ExternalCode::SearchIndexDamaged, "rebuild the index");
        throw;
    }
}

} // namespace end
#endif /* FTS_H */
