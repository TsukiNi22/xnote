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
##  @file Demo.cpp

File Description:
##  Fake data of the --demo mode: the Harbour Notes notebook
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/demo/DemoData.hpp"
#include "xnote/notebook/content/Check.hpp"
#include "xnote/notebook/demo/Demo.hpp"
#include <string_view>
#include <yyjson.h>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
#include <utility>

namespace {

// The demo media have no file: a stable fake blob id (32 hex characters, FNV-1a of the id) keeps the records valid, their files answer 404
std::string fake_blob(const std::string& id)
{
    static const char digits[] = "0123456789abcdef";
    std::string out;

    for (std::uint64_t round = 0; round < 2; round++) {
        std::uint64_t hash = 14695981039346656037ULL + round;

        for (const char c: id) hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
        for (int shift = 60; shift >= 0; shift -= 4) out.push_back(digits[(hash >> shift) & 0xF]);
    }
    return out;
}

} // namespace

std::string_view xnote::notebook::Demo::data(const std::string_view kind)
{
    for (const xnote::notebook::DemoRows& row: xnote::notebook::demoRows())
        if (row.kind == kind) return row.json;
    return {};
}

std::size_t xnote::notebook::Demo::seed(xnote::notebook::Notebook& notebook)
{
    const xnote::storage::Author author = Check::author("demo", false);
    std::size_t count = 0;

    for (const xnote::notebook::DemoRows& row: xnote::notebook::demoRows()) {
        yyjson_doc* doc = yyjson_read(row.json.data(), row.json.size(), YYJSON_READ_NOFLAG);
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* item = nullptr;

        if (doc == nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, std::string("demo ") + std::string(row.kind));
        yyjson_arr_foreach(yyjson_doc_get_root(doc), index, max, item) {
            yyjson_mut_doc* out = yyjson_mut_doc_new(nullptr);
            yyjson_mut_val* copy = yyjson_val_mut_copy(out, item);
            std::size_t length = 0;
            char* json = nullptr;
            const std::string id(yyjson_get_str(yyjson_obj_get(item, "id")));

            yyjson_mut_doc_set_root(out, copy);
            std::vector<std::pair<std::string, std::string>> rows; // the rows of a demo table: records of their own (id, data)

            yyjson_mut_obj_remove_str(copy, "id"); // the id is the key of the record, not a field of its data
            if (row.kind == "media") (void)yyjson_mut_obj_add_strncpy(out, copy, "blob", fake_blob(id).c_str(), 32);
            if (row.kind == "tables") {
                yyjson_mut_val* inline_ = yyjson_mut_obj_remove_str(copy, "rows");
                std::size_t at = 0;
                std::size_t total = 0;
                yyjson_mut_val* one = nullptr;

                if (inline_ != nullptr && yyjson_mut_is_arr(inline_))
                    yyjson_mut_arr_foreach(inline_, at, total, one) {
                        std::size_t size = 0;
                        char* cells = yyjson_mut_val_write(yyjson_mut_obj_get(one, "cells"), YYJSON_WRITE_NOFLAG, &size);

                        if (cells == nullptr) continue;
                        rows.emplace_back(id + "." + std::string(yyjson_mut_get_str(yyjson_mut_obj_get(one, "id"))), "{\"table\":\"" + id + "\",\"cells\":" + std::string(cells, size) + "}");
                        std::free(cells);
                    }
            }
            json = yyjson_mut_write(out, YYJSON_WRITE_NOFLAG, &length);
            yyjson_mut_doc_free(out);
            try {
                notebook.create(std::string(row.kind), std::string(json, length), author, id);
                for (const std::pair<std::string, std::string>& one: rows) {
                    notebook.create("rows", one.second, author, one.first);
                    count++;
                }
            } catch (...) {
                std::free(json);
                yyjson_doc_free(doc);
                throw;
            }
            std::free(json);
            count++;
        }
        yyjson_doc_free(doc);
    }
    return count;
}
