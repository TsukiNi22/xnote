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
##  @file BaseStore.cpp

File Description:
##  Writes of an open base: the Notebook service for the kinds of the mode
\**************************************************************/

#include "xnote/notebook/RepositoryRecords.hpp"
#include "xnote/storage/StorageType.hpp"
#include "xnote/notebook/Notebook.hpp"
#include "xnote/core/base/BaseStore.hpp"
#include <cstdint>
#include <string>

xnote::storage::Record xnote::core::BaseStore::create(const std::string& kind, const std::string& id, const std::string& data, const xnote::storage::Author& author)
{
    if (!this->routed_(kind)) return this->_plain.create(kind, id, data, author);
    return this->run_([kind, id, data, author](xnote::storage::Repository& repository) {
        xnote::notebook::RepositoryRecords records(repository);
        xnote::notebook::Notebook notebook(records);

        return notebook.create(kind, data, author, id);
    });
}

xnote::storage::Record xnote::core::BaseStore::update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op)
{
    if (!this->routed_(kind)) return this->_plain.update(kind, id, data, rev, author, op);
    return this->run_([kind, id, data, rev, author, op](xnote::storage::Repository& repository) {
        xnote::notebook::RepositoryRecords records(repository);
        xnote::notebook::Notebook notebook(records);

        return notebook.update(kind, id, data, rev, author, op);
    });
}

xnote::storage::Record xnote::core::BaseStore::remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author)
{
    if (!this->routed_(kind)) return this->_plain.remove(kind, id, rev, author);
    return this->run_([kind, id, rev, author](xnote::storage::Repository& repository) {
        xnote::notebook::RepositoryRecords records(repository);
        xnote::notebook::Notebook notebook(records);

        return notebook.remove(kind, id, rev, author);
    });
}
