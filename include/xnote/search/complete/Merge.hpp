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
##  @file Merge.hpp

File Description:
##  Merge of the answers of several bases: tier, then score, then the order of the bases
\**************************************************************/

#ifndef MERGE_H
    #define MERGE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _hot, _nodiscard
    #include "CompleteType.hpp" // xnote::search::complete::BaseAnswer, Merged
    #include <cstddef>          // std::size_t
    #include <vector>           // std::vector

namespace xnote::search::complete { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// Docs: docs/dev/api/M5-5B.md section 5. The BM25 of two bases are not comparable: never used across bases
class Merge {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::vector<xnote::search::complete::Merged> results(const std::vector<xnote::search::complete::BaseAnswer>& answers, const std::size_t limit); // answers in the order of the bases

        // ------------ Operator ---------- //
        Merge& operator=(const Merge& other) = delete;
        Merge& operator=(Merge&& other) = delete;

        // ---------- Constructor --------- //
        Merge() = delete;
        Merge(const Merge& other) = delete;
        Merge(Merge&& other) = delete;

        // ----------- Destructor --------- //
        ~Merge() = delete;
};

} // namespace end

#endif /* MERGE_H */
