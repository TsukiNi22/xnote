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
##  @file Tables.cpp

File Description:
##  Service of the tables of the Notebook (stub: bodies come with the next commits)
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/tables/Tables.hpp"
#include <string_view>
#include <cstdint>
#include <cstddef>
#include <string>

namespace {

[[noreturn]] void todo()
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, "tables: not available yet");
}

}

bool xnote::notebook::tables::Tables::isKind(const std::string_view kind)
{
    return kind == "tables" || kind == "rows";
}

std::string xnote::notebook::tables::Tables::title(const std::string_view, const std::string_view)
{
    todo();
}

xnote::storage::Record xnote::notebook::tables::Tables::create(const std::string&, const std::string&, const xnote::storage::Author&, const std::string&)
{
    todo();
}

xnote::storage::Record xnote::notebook::tables::Tables::update(const std::string&, const std::string&, const std::string&, const std::uint64_t, const xnote::storage::Author&, const xnote::storage::Op)
{
    todo();
}

xnote::storage::Record xnote::notebook::tables::Tables::remove(const std::string&, const std::string&, const std::uint64_t, const xnote::storage::Author&)
{
    todo();
}

xnote::notebook::tables::RowAnswer xnote::notebook::tables::Tables::query(const std::string&, const xnote::notebook::tables::RowQuery&) const
{
    todo();
}

xnote::notebook::tables::BulkResult xnote::notebook::tables::Tables::retype(const std::string&, const std::string&, const std::string&, const std::string&, const std::string&, const bool, const std::string&, const std::uint64_t, const xnote::storage::Author&)
{
    todo();
}

xnote::notebook::tables::BulkResult xnote::notebook::tables::Tables::removeColumn(const std::string&, const std::string&, const std::uint64_t, const xnote::storage::Author&)
{
    todo();
}

xnote::notebook::tables::BulkResult xnote::notebook::tables::Tables::renameOption(const std::string&, const std::string&, const std::string&, const std::string&, const std::uint64_t, const xnote::storage::Author&)
{
    todo();
}

std::size_t xnote::notebook::tables::Tables::split(void)
{
    return 0;
}

xnote::notebook::tables::Tables::Tables(xnote::notebook::IRecords& records): _records{records}
{
    /* Nothing */
}
