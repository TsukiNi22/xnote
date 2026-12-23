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
##  @file RepositorySource.hpp
File Description:
##  IGraphSource on a storage::Repository (use it on the base worker thread)
\**************************************************************/
#ifndef REPOSITORYSOURCE_H
    #define REPOSITORYSOURCE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>           // _hot, _nodiscard
    #include "../storage/Repository.hpp" // xnote::storage::Repository
    #include "../storage/History.hpp"    // xnote::storage::History
    #include "IGraphSource.hpp"          // xnote::graph::IGraphSource
    #include <string>                    // std::string
    #include <vector>                    // std::vector

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* CLASS */

class RepositorySource final: public xnote::graph::IGraphSource {
    private:
        const xnote::storage::Repository& _repository;
        xnote::storage::History _history; // the edges table

    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard std::vector<xnote::storage::Record> records(const std::string& kind) const override;

        // ------------ Function ---------- //
        _hot _nodiscard std::vector<xnote::storage::Edge> edges(void) const override {return this->_history.listEdges();};

        // ------------ Operator ---------- //
        RepositorySource& operator=(const RepositorySource& other) = delete;
        RepositorySource& operator=(RepositorySource&& other) = delete;

        // ---------- Constructor --------- //
        RepositorySource(const xnote::storage::Repository& repository, const xnote::storage::Base& base): _repository{repository}, _history{base} { /* Nothing */ }; // both outlive the source: the base worker gives them

        RepositorySource(const RepositorySource& other) = delete;
        RepositorySource(RepositorySource&& other) = delete;

        // ----------- Destructor --------- //
        ~RepositorySource() override = default;
};

} // namespace end

#endif /* REPOSITORYSOURCE_H */
