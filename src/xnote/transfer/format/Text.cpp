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
##  @file Text.cpp

File Description:
##  Readable exports and Markdown import
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/vault/Formats.hpp" // xnote::transfer::vault::csv::line
#include "xnote/notebook/content/Page.hpp"  // xnote::notebook::Page
#include "xnote/transfer/format/Text.hpp"
#include "xnote/core/json/Doc.hpp"          // xnote::json::Doc
#include <md4c-html.h>                      // md_html
#include <functional>                       // std::function
#include <algorithm>                        // std::find
#include <yyjson.h>                         // yyjson_mut_obj_foreach
#include <set>                              // std::set
#include <map>                              // std::map

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::Dataset;
using xnote::transfer::File;
using xnote::storage::Record;
using xnote::notebook::Page;
using xnote::json::Doc;
namespace format = xnote::transfer::format;

namespace {
constexpr std::string_view TITLE_KEYS[] = {"title", "name", "label"};
constexpr std::string_view BODY_KEYS[] = {"body", "note", "notes", "desc"};

// The members of the data, in their order: a text as it is, anything else as compact JSON
std::vector<std::pair<std::string, std::string>> members(const std::string& data)
{
    std::vector<std::pair<std::string, std::string>> out;
    const std::optional<Doc> doc = Doc::parse(data);
    yyjson_mut_val* key = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_mut_val* value = nullptr;

    if (!doc) return out;
    yyjson_mut_obj_foreach(doc->root(), index, count, key, value) {
        out.emplace_back(yyjson_mut_get_str(key), yyjson_mut_is_str(value) ? std::string(yyjson_mut_get_str(value), yyjson_mut_get_len(value)) : Doc::write(value));
    }
    return out;
}

std::string member(const Record& record, const std::string_view name)
{
    return Page::string(record.data, name);
}

std::string one_line(std::string text)
{
    for (char& c: text)
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    return text;
}

// A file name from a title: no separator, no control or reserved character, bounded
std::string file_name(const std::string& title)
{
    std::string out;

    for (const char c: title) {
        if (static_cast<unsigned char>(c) < 32 || std::string_view("/\\:*?\"<>|#^[]").find(c) != std::string_view::npos) out.push_back('-');
        else out.push_back(c);
    }
    while (out.size() > 120 || (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80 && out.size() > 116)) out.pop_back();
    while (!out.empty() && (static_cast<unsigned char>(out.back()) >= 0xC0 || out.back() == ' ' || out.back() == '.')) out.pop_back();
    if (out.empty() || out.front() == '.') out.insert(out.begin(), '_');
    return out;
}

std::string escaped(const std::string_view text)
{
    std::string out;

    for (const char c: text) {
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else if (c == '"') out += "&quot;";
        else out.push_back(c);
    }
    return out;
}

// The name of each record in an export of files: unique without regard to case
std::map<std::string, std::string> names(const Dataset& dataset)
{
    std::map<std::string, std::string> out;
    std::set<std::string> used;

    for (const Record& record: dataset.records) {
        const std::string base = file_name(format::text::title(record));
        std::string name = base;
        std::string key = record.kind + "/" + name;

        std::transform(key.begin(), key.end(), key.begin(), [](const unsigned char c) -> char {return static_cast<char>(std::tolower(c));});
        if (!used.insert(key).second) name = base + " (" + file_name(record.id) + ")";
        out[record.kind + "/" + record.id] = name;
    }
    return out;
}

std::string details_list(const Record& record)
{
    std::string out;

    for (const auto &[key, value]: format::text::details(record))
        out += "- " + key + ": " + one_line(value) + "\n";
    return out;
}

void append_html(const MD_CHAR* text, MD_SIZE size, void* out)
{
    static_cast<std::string*>(out)->append(text, size);
}

// A cell which a spreadsheet would run as a formula is prefixed
std::string cell(const std::string& value)
{
    if (!value.empty() && std::string_view("=+-@\t\r").find(value.front()) != std::string_view::npos) return "'" + value;
    return value;
}
} // namespace

std::string format::text::title(const Record& record)
{
    std::string out = Page::text(record.data, Page::lang(record.data), true);

    for (const std::string_view key: TITLE_KEYS)
        if (out.empty()) out = member(record, key);
    if (out.empty() && record.kind == "events") out = member(record, "date");
    return out.empty() ? record.id : one_line(out);
}

std::string format::text::body(const Record& record)
{
    std::string out = Page::text(record.data, Page::lang(record.data), false);

    for (const std::string_view key: BODY_KEYS)
        if (out.empty()) out = member(record, key);
    return out;
}

std::vector<std::pair<std::string, std::string>> format::text::details(const Record& record)
{
    std::vector<std::pair<std::string, std::string>> out;

    for (auto &[key, value]: members(record.data)) {
        if (std::find(std::begin(TITLE_KEYS), std::end(TITLE_KEYS), key) != std::end(TITLE_KEYS)) continue;
        if (std::find(std::begin(BODY_KEYS), std::end(BODY_KEYS), key) != std::end(BODY_KEYS)) continue;
        if (value.empty() || value == "[]" || value == "{}" || value == "null") continue;
        out.emplace_back(key, std::move(value));
    }
    return out;
}

std::string format::text::document(const Record& record)
{
    const std::string content = format::text::body(record);
    const std::string list = details_list(record);
    std::string out = "# " + format::text::title(record) + "\n";

    if (!content.empty()) out += "\n" + content + (content.ends_with('\n') ? "" : "\n");
    if (!list.empty()) out += "\n" + list;
    return out;
}

std::vector<File> format::text::markdown(const Dataset& dataset)
{
    const std::map<std::string, std::string> unique = names(dataset);
    std::vector<File> files;

    for (const Record& record: dataset.records)
        files.push_back(xnote::transfer::makeFile(record.kind + "/" + unique.at(record.kind + "/" + record.id) + ".md", format::text::document(record)));
    return files;
}

std::vector<File> format::text::obsidian(const Dataset& dataset)
{
    const std::map<std::string, std::string> unique = names(dataset);
    std::map<std::string, std::string> entities; // id -> note name
    std::map<std::string, std::string> links; // entity id -> lines
    std::vector<File> files;

    for (const Record& record: dataset.records)
        if (record.kind == "entities") entities[record.id] = unique.at(record.kind + "/" + record.id);
    for (const Record& record: dataset.records) {
        const std::string from = member(record, "from");
        const std::string to = member(record, "to");

        if (record.kind != "relations" || !entities.contains(from) || !entities.contains(to)) continue;
        links[from] += "- " + one_line(member(record, "type")) + " → [[" + entities.at(to) + "]]\n";
        links[to] += "- " + one_line(member(record, "type")) + " ← [[" + entities.at(from) + "]]\n";
    }
    for (const Record& record: dataset.records) {
        std::string note = "---\nid: \"" + record.id + "\"\nkind: " + record.kind + "\n";
        const std::vector<std::string> tags = Page::list(record.data, "tags");

        if (!tags.empty()) note += "tags:\n";
        for (const std::string& tag: tags)
            note += "  - \"" + one_line(tag) + "\"\n";
        note += "---\n\n" + format::text::document(record);
        if (record.kind == "entities" && links.contains(record.id)) note += "\n## Links\n\n" + links.at(record.id);
        files.push_back(xnote::transfer::makeFile(record.kind + "/" + unique.at(record.kind + "/" + record.id) + ".md", note));
    }
    return files;
}

File format::text::html(const Dataset& dataset)
{
    std::string out = "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
        "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; style-src 'unsafe-inline'; img-src data:\">\n"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n<title>" + escaped(dataset.name) + "</title>\n"
        "<style>body{font:16px/1.5 sans-serif;max-width:52rem;margin:2rem auto;padding:0 1rem}article{border-top:1px solid #ccc;padding:1rem 0}"
        "pre{overflow:auto;background:#f4f4f4;padding:.6rem}table{border-collapse:collapse}td,th{border:1px solid #ccc;padding:.2rem .5rem}</style>\n</head>\n<body>\n";

    for (const Record& record: dataset.records) {
        const std::string source = format::text::document(record);

        out += "<article>\n";
        if (md_html(source.data(), static_cast<MD_SIZE>(source.size()), append_html, &out, MD_DIALECT_GITHUB | MD_FLAG_NOHTML, 0) != 0)
            throw ErrorException(ExternalCode::TransferFailure, "Markdown to HTML");
        out += "</article>\n";
    }
    return xnote::transfer::makeFile((dataset.name.empty() ? "xnote" : dataset.name) + ".html", out + "</body>\n</html>\n");
}

File format::text::compact(const Dataset& dataset)
{
    std::string out = "xnote " + dataset.mode + " \"" + one_line(dataset.name) + "\": kind|title|key=value...|text\n";

    for (const Record& record: dataset.records) {
        out += record.kind + "|" + format::text::title(record);
        for (const auto &[key, value]: format::text::details(record))
            out += "|" + key + "=" + one_line(value);
        const std::string content = format::text::body(record);

        if (!content.empty()) out += "|" + one_line(content);
        out += "\n";
    }
    return xnote::transfer::makeFile((dataset.name.empty() ? "xnote" : dataset.name) + ".txt", out);
}

std::vector<File> format::text::csv(const Dataset& dataset)
{
    std::vector<File> files;

    for (const std::string& kind: xnote::transfer::kindsOf(dataset.mode)) {
        std::vector<std::string> columns = {"id"};
        std::vector<std::map<std::string, std::string>> rows;

        for (const Record& record: dataset.records) {
            if (record.kind != kind) continue;
            std::map<std::string, std::string> row = {{"id", record.id}};

            for (auto &[key, value]: members(record.data)) {
                if (std::find(columns.begin(), columns.end(), key) == columns.end()) columns.push_back(key);
                row[key] = std::move(value);
            }
            rows.push_back(std::move(row));
        }
        if (rows.empty()) continue;
        std::vector<std::string> cells;

        for (const std::string& column: columns)
            cells.push_back(cell(column));
        std::string out = xnote::transfer::vault::csv::line(cells);

        for (std::map<std::string, std::string>& row: rows) {
            cells.clear();
            for (const std::string& column: columns)
                cells.push_back(cell(row[column]));
            out += xnote::transfer::vault::csv::line(cells);
        }
        files.push_back(xnote::transfer::makeFile(kind + ".csv", out));
    }
    return files;
}

Dataset format::text::readMarkdown(const std::vector<File>& files)
{
    Dataset dataset;
    std::size_t skipped = 0;

    dataset.mode = "notebook";
    for (const File& file: files) {
        std::string name = file.name;
        std::string_view content = xnote::transfer::textOf(file.bytes);

        if (!name.ends_with(".md") && !name.ends_with(".markdown")) {
            skipped++;
            continue;
        }
        if (name.starts_with(".obsidian/") || name.find("/.obsidian/") != std::string::npos) continue;
        name = name.substr(name.find_last_of('/') + 1);
        std::string title = name.substr(0, name.find_last_of('.'));

        if (content.starts_with("\xEF\xBB\xBF")) content.remove_prefix(3);
        if (content.starts_with("---\n")) { // front matter
            const std::size_t end = content.find("\n---", 3);
            const std::size_t after = end == std::string_view::npos ? std::string_view::npos : content.find('\n', end + 1);

            if (end != std::string_view::npos) content = after == std::string_view::npos ? std::string_view() : content.substr(after + 1);
        }
        while (content.starts_with('\n') || content.starts_with('\r'))
            content.remove_prefix(1);
        if (content.starts_with("# ")) {
            const std::size_t end = std::min(content.find('\n'), content.size());

            title = std::string(content.substr(2, end - 2));
            content.remove_prefix(std::min(end + 1, content.size()));
            while (content.starts_with('\n'))
                content.remove_prefix(1);
        }
        if (title.ends_with('\r')) title.pop_back();
        const std::optional<Doc> doc = Doc::parse("{}");
        Record record;

        yyjson_mut_obj_add_strncpy(doc->get(), doc->root(), "title", title.data(), title.size());
        yyjson_mut_obj_add_strncpy(doc->get(), doc->root(), "body", content.data(), content.size());
        record.kind = "pages";
        record.data = doc->write();
        if (record.data.empty()) {
            skipped++;
            continue;
        }
        dataset.records.push_back(std::move(record));
    }
    if (skipped != 0) dataset.warnings.push_back(std::to_string(skipped) + " file(s) which are not Markdown text are not imported");
    return dataset;
}
