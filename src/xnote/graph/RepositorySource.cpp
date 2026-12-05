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
##  @file RepositorySource.cpp
File Description:
##  IGraphSource on a Repository: the records are read by pages of 500
\**************************************************************/
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/graph/RepositorySource.hpp"
#include "xnote/storage/StorageType.hpp"
#include <utility>
#include <string>
#include <vector>

#define XNOTE_GRAPH_PAGE 500 // records read at once

std::vector<xnote::storage::Record> xnote::graph::RepositorySource::records(const std::string& kind) const
{
    std::vector<xnote::storage::Record> out;
    xnote::storage::Query query;

    query.kind = kind;
    query.limit = XNOTE_GRAPH_PAGE;
    do {
        xnote::storage::Page page = this->_repository.list(query);

        for (xnote::storage::Record& record: page.records)
            out.push_back(std::move(record));
        query.cursor = page.next;
    } while (!query.cursor.empty());
    return out;
}
