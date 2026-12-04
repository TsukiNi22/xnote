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
#include "xnote/notebook/DemoData.hpp"
#include "xnote/notebook/Check.hpp"
#include "xnote/notebook/Demo.hpp"
#include <string_view>
#include <yyjson.h>
#include <cstddef>
#include <cstdlib>
#include <string>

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
            yyjson_mut_obj_remove_str(copy, "id"); // the id is the key of the record, not a field of its data
            json = yyjson_mut_write(out, YYJSON_WRITE_NOFLAG, &length);
            yyjson_mut_doc_free(out);
            try {
                notebook.create(std::string(row.kind), std::string(json, length), author, id);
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
