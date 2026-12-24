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
##  @file IndexFill.hpp

File Description:
##  The rebuild of the search index the base worker drives
\**************************************************************/

#ifndef INDEXFILL_H
    #define INDEXFILL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <chrono>          // std::chrono::milliseconds

//----------------------------------------------------------------//
/* STRUCT */

struct sqlite3;

namespace xnote::storage { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The part of search::Index the base worker needs, declared here so that storage includes nothing of search;
// defined in search/Index.cpp. Every call runs on the worker of the base, with its connection
class IndexFill {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static int rebuild(sqlite3* db, const std::chrono::milliseconds budget); // one step of a rebuild (the first one empties the index); 0..99 = progress, 100 = done
        _cold _nodiscard static bool building(sqlite3* db); // a rebuild has started and not ended

        // ------------ Operator ---------- //
        IndexFill& operator=(const IndexFill& other) = delete;
        IndexFill& operator=(IndexFill&& other) = delete;

        // ---------- Constructor --------- //
        IndexFill() = delete;

        IndexFill(const IndexFill& other) = delete;
        IndexFill(IndexFill&& other) = delete;

        // ----------- Destructor --------- //
        ~IndexFill() = delete;
};

} // namespace end
#endif /* INDEXFILL_H */
