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
##  @file WorkerStore.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include "xnote/storage/StorageType.hpp"
#include "xnote/api/WorkerStore.hpp"
#include <functional>
#include <optional>
#include <utility>
#include <cstdint>
#include <string>

std::optional<xnote::storage::Record> xnote::api::WorkerStore::get(const std::string& kind, const std::string& id) const
{
    return this->run_([kind, id](xnote::storage::Repository& repository) {return repository.get(kind, id);});
}

xnote::storage::Page xnote::api::WorkerStore::list(const xnote::storage::Query& query) const
{
    return this->run_([query](xnote::storage::Repository& repository) {return repository.list(query);});
}

std::vector<xnote::storage::Edge> xnote::api::WorkerStore::getBacklinks(const xnote::storage::Ref& to) const
{
    return this->run_([to](xnote::storage::Repository& repository) {return repository.getBacklinks(to);});
}

xnote::storage::Record xnote::api::WorkerStore::create(const std::string& kind, const std::string& id, const std::string& data, const xnote::storage::Author& author)
{
    return this->run_([kind, id, data, author](xnote::storage::Repository& repository) {return repository.create(kind, data, author, id);});
}

xnote::storage::Record xnote::api::WorkerStore::update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op)
{
    return this->run_([kind, id, data, rev, author, op](xnote::storage::Repository& repository) {return repository.update(kind, id, data, rev, author, op);});
}

xnote::storage::Record xnote::api::WorkerStore::remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author)
{
    return this->run_([kind, id, rev, author](xnote::storage::Repository& repository) {return repository.remove(kind, id, rev, author);});
}

