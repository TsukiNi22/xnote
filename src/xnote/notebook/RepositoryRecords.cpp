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
##  @file RepositoryRecords.cpp

File Description:
##  IRecords on a storage::Repository
\**************************************************************/

#include "xnote/notebook/RepositoryRecords.hpp"
#include <functional>
#include <optional>
#include <cstdint>
#include <string>
#include <vector>

xnote::storage::Record xnote::notebook::RepositoryRecords::create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id)
{
    return this->_repository.create(kind, data, author, id);
}

std::optional<xnote::storage::Record> xnote::notebook::RepositoryRecords::get(const std::string& kind, const std::string& id) const
{
    return this->_repository.get(kind, id);
}

xnote::storage::Page xnote::notebook::RepositoryRecords::list(const xnote::storage::Query& query) const
{
    return this->_repository.list(query);
}

xnote::storage::Record xnote::notebook::RepositoryRecords::update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op)
{
    return this->_repository.update(kind, id, data, rev, author, op);
}

xnote::storage::Record xnote::notebook::RepositoryRecords::remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author)
{
    return this->_repository.remove(kind, id, rev, author);
}

std::size_t xnote::notebook::RepositoryRecords::count(const xnote::storage::Query& query) const
{
    return this->_repository.count(query);
}

void xnote::notebook::RepositoryRecords::batch(const std::function<void(void)>& writes, const std::string& quietKind)
{
    this->_repository.batch(writes, quietKind);
}

void xnote::notebook::RepositoryRecords::setEdges(const xnote::storage::Ref& from, const std::string& kind, const std::vector<xnote::storage::Ref>& to)
{
    this->_repository.setEdges(from, kind, to);
}

std::vector<xnote::storage::Edge> xnote::notebook::RepositoryRecords::getBacklinks(const xnote::storage::Ref& to) const
{
    return this->_repository.getBacklinks(to);
}

std::vector<xnote::storage::Edge> xnote::notebook::RepositoryRecords::getEdges(const xnote::storage::Ref& from) const
{
    return this->_repository.getEdges(from);
}
