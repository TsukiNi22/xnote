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
##  @file Schema.hpp

File Description:
##  Schema of a base: numbered migrations kept in PRAGMA user_version
\**************************************************************/

#ifndef SCHEMA_H
    #define SCHEMA_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <cstddef>         // std::size_t
    #include <cstdint>         // std::int64_t
    #include <string>          // std::string
    #include <vector>          // std::vector

//----------------------------------------------------------------//
/* STRUCT */

struct sqlite3;

namespace xnote::storage { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Migration n brings a base from version n - 1 to n; a migration is never edited once pushed, a new one is added
class Schema {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static const std::vector<std::string_view>& getMigrations(void); // index 0 = migration 1
        _cold _nodiscard static int getVersion(sqlite3* db); // 0 = empty file
        _cold static std::size_t migrate(sqlite3* db); // run the missing migrations, one transaction each; StorageSchemaTooNew
        _cold _nodiscard static std::string searchFill(const std::int64_t after, const std::int64_t upto); // SQL of migration 3 that indexes the records after < seq <= upto not indexed yet (the FTS5 rows queued in search_queue); used by search::Index

        // ------------ Function ---------- //
        _cold _nodiscard static inline int getLatest(void) {return static_cast<int>(xnote::storage::Schema::getMigrations().size());};

        // ------------ Operator ---------- //
        Schema& operator=(const Schema& other) = delete;
        Schema& operator=(Schema&& other) = delete;

        // ---------- Constructor --------- //
        Schema() = delete;

        Schema(const Schema& other) = delete;
        Schema(Schema&& other) = delete;

        // ----------- Destructor --------- //
        ~Schema() = delete;
};

} // namespace end
#endif /* SCHEMA_H */
