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
##  @file RepositoryRecords.hpp

File Description:
##  IRecords on a storage::Repository
\**************************************************************/

#ifndef REPOSITORYRECORDS_H
    #define REPOSITORYRECORDS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include "xnote/storage/Repository.hpp"   // xnote::storage::Repository
    #include "xnote/notebook/IRecords.hpp"    // xnote::notebook::IRecords
    #include <functional>                     // std::function
    #include <optional>                       // std::optional
    #include <cstdint>                        // std::uint64_t
    #include <string>                         // std::string
    #include <vector>                         // std::vector

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Forwards every call to the repository of the open base (nothing else: the rules live in Notebook)
class RepositoryRecords final: public xnote::notebook::IRecords {
    private:
        xnote::storage::Repository& _repository;

    public:
        // ------------ Function ---------- //
        xnote::storage::Record create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id) override                                                                                    {return this->_repository.create(kind, data, author, id);};
        std::optional<xnote::storage::Record> get(const std::string& kind, const std::string& id) const override                     {return this->_repository.get(kind, id);};
        xnote::storage::Page list(const xnote::storage::Query& query) const override {return this->_repository.list(query);};
        xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op = xnote::storage::Op::Update) override {return this->_repository.update(kind, id, data, rev, author, op);};
        xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author) override                                                                                    {return this->_repository.remove(kind, id, rev, author);};
        std::size_t count(const xnote::storage::Query& query) const override         {return this->_repository.count(query);};
        void batch(const std::function<void(void)>& writes, const std::string& quietKind) override                                   {this->_repository.batch(writes, quietKind);};
        void setEdges(const xnote::storage::Ref& from, const std::string& kind, const std::vector<xnote::storage::Ref>& to) override {this->_repository.setEdges(from, kind, to);};
        std::vector<xnote::storage::Edge> getBacklinks(const xnote::storage::Ref& to) const override                                 {return this->_repository.getBacklinks(to);};
        std::vector<xnote::storage::Edge> getEdges(const xnote::storage::Ref& from) const override                                   {return this->_repository.getEdges(from);};

        // ------------ Operator ---------- //
        RepositoryRecords& operator=(const RepositoryRecords& other) = delete;
        RepositoryRecords& operator=(RepositoryRecords&& other) = delete;

        // ---------- Constructor --------- //
        explicit RepositoryRecords(xnote::storage::Repository& repository): _repository{repository} { /* Nothing */ }; // the repository outlives it
        RepositoryRecords(const RepositoryRecords& other) = delete;
        RepositoryRecords(RepositoryRecords&& other) = delete;

        // ----------- Destructor --------- //
        ~RepositoryRecords() override = default;
};

} // namespace end
#endif /* REPOSITORYRECORDS_H */
