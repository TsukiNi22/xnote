/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Index.hpp

File Description:
##  The search index of one base: queue flush, rebuild in steps, status, integrity check, optimize
\**************************************************************/

#ifndef INDEX_H
    #define INDEX_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include "SearchType.hpp"  // xnote::search::Status
    #include <cstddef>         // std::size_t
    #include <chrono>          // std::chrono::milliseconds

//----------------------------------------------------------------//
/* STRUCT */

struct sqlite3;

namespace xnote::search { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M5-5A.md section 2.4. Every call runs on the worker of the base, with its connection
class Index {
    public:
        // ---------- Pre-Function -------- //
        _hot static std::size_t flush(sqlite3* db); // moves search_queue into the FTS5 tables (in order); returns the moves; none on a read-only base
        _hot _nodiscard static std::size_t queued(sqlite3* db); // FTS5 writes waiting in search_queue
        _cold _nodiscard static int rebuild(sqlite3* db, const std::chrono::milliseconds budget); // one step of a rebuild (the first one empties the index); 0..99 = progress, 100 = done
        _cold _nodiscard static bool building(sqlite3* db); // a rebuild has started and not ended
        _cold _nodiscard static xnote::search::Status status(sqlite3* db, const bool read_only);
        _cold _nodiscard static bool check(sqlite3* db); // FTS5 integrity-check of both tables
        _cold static void optimize(sqlite3* db); // merge the FTS5 segments (before a VACUUM)

        // ------------ Operator ---------- //
        Index& operator=(const Index& other) = delete;
        Index& operator=(Index&& other) = delete;

        // ---------- Constructor --------- //
        Index() = delete;

        Index(const Index& other) = delete;
        Index(Index&& other) = delete;

        // ----------- Destructor --------- //
        ~Index() = delete;
};

} // namespace end
#endif /* INDEX_H */
