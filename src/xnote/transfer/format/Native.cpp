/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Native.cpp

File Description:
##  Manifest, records and attachments of the native formats
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/format/Native.hpp"
#include "xnote/core/json/Doc.hpp" // xnote::json::Doc
#include <openssl/evp.h>           // EVP_EncodeBlock, EVP_DecodeBlock
#include <algorithm>               // std::find
#include <yyjson.h>                // yyjson_mut_doc
#include <cstdlib>                 // std::free
#include <memory>                  // std::unique_ptr

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::Attachment;
using xnote::transfer::Dataset;
using xnote::transfer::File;
using xnote::storage::Record;
using xnote::json::Doc;

namespace {
using MutDoc = std::unique_ptr<yyjson_mut_doc, void (*)(yyjson_mut_doc*)>;

[[noreturn]] void bad(const char* what) {throw ErrorException(ExternalCode::TransferInvalidFile, std::string("xnote export: ") + what);}

MutDoc make_doc(void)
{
    MutDoc doc(yyjson_mut_doc_new(nullptr), yyjson_mut_doc_free);

    yyjson_mut_doc_set_root(doc.get(), yyjson_mut_obj(doc.get()));
    return doc;
}

std::string written(yyjson_mut_doc* doc)
{
    std::size_t size = 0;
    char* text = yyjson_mut_write(doc, YYJSON_WRITE_NOFLAG, &size);

    if (text == nullptr) throw ErrorException(ExternalCode::TransferFailure, "JSON");
    std::string out(text, size);

    std::free(text);
    return out;
}

// The data of a record is already JSON: it is parsed and copied as a value
yyjson_mut_val* value_of(yyjson_mut_doc* doc, const std::string& json)
{
    yyjson_doc* parsed = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
    yyjson_mut_val* value = parsed == nullptr ? yyjson_mut_obj(doc) : yyjson_val_mut_copy(doc, yyjson_doc_get_root(parsed));

    yyjson_doc_free(parsed);
    return value;
}

void add_records(yyjson_mut_doc* doc, yyjson_mut_val* root, const std::vector<Record>& records)
{
    yyjson_mut_val* list = yyjson_mut_obj_add_arr(doc, root, "records");

    for (const Record& record: records) {
        yyjson_mut_val* item = yyjson_mut_arr_add_obj(doc, list);

        yyjson_mut_obj_add_strncpy(doc, item, "kind", record.kind.data(), record.kind.size());
        yyjson_mut_obj_add_strncpy(doc, item, "id", record.id.data(), record.id.size());
        yyjson_mut_obj_add_uint(doc, item, "rev", record.rev);
        yyjson_mut_obj_add_int(doc, item, "created", record.created);
        yyjson_mut_obj_add_int(doc, item, "updated", record.updated);
        if (record.deleted) yyjson_mut_obj_add_bool(doc, item, "deleted", true);
        yyjson_mut_obj_add_val(doc, item, "data", value_of(doc, record.data));
    }
}

void add_header(yyjson_mut_doc* doc, yyjson_mut_val* root, const Dataset& dataset)
{
    yyjson_mut_obj_add_str(doc, root, "format", "xnote");
    yyjson_mut_obj_add_uint(doc, root, "version", 1);
    yyjson_mut_obj_add_strncpy(doc, root, "mode", dataset.mode.data(), dataset.mode.size());
    yyjson_mut_obj_add_strncpy(doc, root, "name", dataset.name.data(), dataset.name.size());
}

void read_header(const Doc& doc, Dataset& dataset)
{
    yyjson_mut_val* root = doc.root();

    if (Doc::text(root, "format").value_or("") != "xnote") bad("not an xnote export");
    if (yyjson_mut_get_uint(Doc::member(root, "version")) != 1) throw ErrorException(ExternalCode::TransferUnsupported, "xnote export: newer version");
    dataset.mode = std::string(Doc::text(root, "mode").value_or(""));
    dataset.name = std::string(Doc::text(root, "name").value_or(""));
    if (xnote::transfer::kindsOf(dataset.mode).empty()) bad("mode");
}

void read_records(const Doc& doc, Dataset& dataset)
{
    const std::vector<std::string>& kinds = xnote::transfer::kindsOf(dataset.mode);
    yyjson_mut_val* list = Doc::member(doc.root(), "records");
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    if (!yyjson_mut_is_arr(list)) bad("records");
    yyjson_mut_arr_foreach(list, index, count, item) {
        Record record;

        record.kind = std::string(Doc::text(item, "kind").value_or(""));
        record.id = std::string(Doc::text(item, "id").value_or(""));
        record.rev = yyjson_mut_get_uint(Doc::member(item, "rev"));
        record.created = yyjson_mut_get_sint(Doc::member(item, "created"));
        record.updated = yyjson_mut_get_sint(Doc::member(item, "updated"));
        record.deleted = Doc::flag(item, "deleted");
        yyjson_mut_val* data = Doc::member(item, "data");

        if (std::find(kinds.begin(), kinds.end(), record.kind) == kinds.end() || !yyjson_mut_is_obj(data)) {
            dataset.warnings.push_back("a record of an unknown kind is skipped");
            continue;
        }
        record.data = Doc::write(data);
        dataset.records.push_back(std::move(record));
    }
}

// A blob id names a file of the archive: letters, digits, - and _ only
bool safe_id(const std::string_view id)
{
    return !id.empty() && id.size() <= 128 && id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::string_view::npos;
}

yyjson_mut_val* put_attachment(yyjson_mut_doc* doc, yyjson_mut_val* list, const Attachment& attachment)
{
    yyjson_mut_val* item = yyjson_mut_arr_add_obj(doc, list);

    yyjson_mut_obj_add_strncpy(doc, item, "id", attachment.id.data(), attachment.id.size());
    yyjson_mut_obj_add_strncpy(doc, item, "mime", attachment.mime.data(), attachment.mime.size());
    yyjson_mut_obj_add_uint(doc, item, "size", attachment.bytes.size());
    return item;
}
} // namespace

std::vector<File> xnote::transfer::format::native::write(const Dataset& dataset)
{
    const MutDoc manifest = make_doc();
    const MutDoc records = make_doc();
    yyjson_mut_val* root = yyjson_mut_doc_get_root(manifest.get());
    std::vector<File> files;

    add_header(manifest.get(), root, dataset);
    yyjson_mut_obj_add_uint(manifest.get(), root, "records", dataset.records.size());
    yyjson_mut_val* list = yyjson_mut_obj_add_arr(manifest.get(), root, "attachments");

    for (const Attachment& attachment: dataset.attachments)
        (void)put_attachment(manifest.get(), list, attachment);
    add_records(records.get(), yyjson_mut_doc_get_root(records.get()), dataset.records);
    files.push_back(xnote::transfer::makeFile("manifest.json", written(manifest.get())));
    files.push_back(xnote::transfer::makeFile("records.json", written(records.get())));
    for (const Attachment& attachment: dataset.attachments) {
        File file;

        file.name = "blobs/" + attachment.id;
        file.bytes.append(attachment.bytes.span());
        files.push_back(std::move(file));
    }
    return files;
}

Dataset xnote::transfer::format::native::read(const std::vector<File>& files)
{
    const File* manifest = nullptr;
    const File* records = nullptr;
    Dataset dataset;

    for (const File& file: files) {
        if (file.name == "manifest.json") manifest = &file;
        else if (file.name == "records.json") records = &file;
    }
    if (manifest == nullptr || records == nullptr) bad("manifest.json or records.json is missing");
    const std::optional<Doc> head = Doc::parse(xnote::transfer::textOf(manifest->bytes));
    const std::optional<Doc> body = Doc::parse(xnote::transfer::textOf(records->bytes));

    if (!head || !body) bad("JSON");
    read_header(*head, dataset);
    read_records(*body, dataset);
    yyjson_mut_val* list = Doc::member(head->root(), "attachments");
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    yyjson_mut_arr_foreach(list, index, count, item) {
        const std::string id(Doc::text(item, "id").value_or(""));

        if (!safe_id(id)) bad("attachment id");
        for (const File& file: files) {
            if (file.name != "blobs/" + id) continue;
            Attachment attachment;

            attachment.id = id;
            attachment.mime = std::string(Doc::text(item, "mime").value_or("application/octet-stream"));
            attachment.bytes.append(file.bytes.span());
            dataset.attachments.push_back(std::move(attachment));
            break;
        }
    }
    return dataset;
}

File xnote::transfer::format::native::writeJson(const Dataset& dataset)
{
    const MutDoc doc = make_doc();
    yyjson_mut_val* root = yyjson_mut_doc_get_root(doc.get());

    add_header(doc.get(), root, dataset);
    add_records(doc.get(), root, dataset.records);
    yyjson_mut_val* list = yyjson_mut_obj_add_arr(doc.get(), root, "attachments");

    for (const Attachment& attachment: dataset.attachments) {
        yyjson_mut_val* item = put_attachment(doc.get(), list, attachment);
        std::string encoded(((attachment.bytes.size() + 2) / 3) * 4 + 1, '\0');

        encoded.resize(static_cast<std::size_t>(EVP_EncodeBlock(reinterpret_cast<unsigned char*>(encoded.data()), attachment.bytes.data(), static_cast<int>(attachment.bytes.size()))));
        yyjson_mut_obj_add_strncpy(doc.get(), item, "data", encoded.data(), encoded.size());
    }
    return xnote::transfer::makeFile((dataset.name.empty() ? "xnote" : dataset.name) + ".json", written(doc.get()));
}

Dataset xnote::transfer::format::native::readJson(const std::string_view text)
{
    const std::optional<Doc> doc = Doc::parse(text);
    Dataset dataset;

    if (!doc) bad("JSON");
    read_header(*doc, dataset);
    read_records(*doc, dataset);
    yyjson_mut_val* list = Doc::member(doc->root(), "attachments");
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    yyjson_mut_arr_foreach(list, index, count, item) {
        const std::string_view encoded = Doc::text(item, "data").value_or("");
        Attachment attachment;
        int got = 0;

        attachment.id = std::string(Doc::text(item, "id").value_or(""));
        attachment.mime = std::string(Doc::text(item, "mime").value_or("application/octet-stream"));
        if (!safe_id(attachment.id) || encoded.size() % 4 != 0 || encoded.size() > 0x7FFFFFF0) bad("attachment");
        attachment.bytes.resize((encoded.size() / 4) * 3);
        if (!encoded.empty()) got = EVP_DecodeBlock(attachment.bytes.data(), reinterpret_cast<const unsigned char*>(encoded.data()), static_cast<int>(encoded.size()));
        if (got < 0) bad("base64");
        attachment.bytes.resize(encoded.empty() ? 0 : static_cast<std::size_t>(got) - (encoded.ends_with("==") ? 2 : encoded.ends_with('=') ? 1 : 0));
        dataset.attachments.push_back(std::move(attachment));
    }
    return dataset;
}

bool xnote::transfer::format::native::isJson(const std::string_view text)
{
    const std::optional<Doc> doc = Doc::parse(text);

    return doc && Doc::text(doc->root(), "format").value_or("") == "xnote";
}
