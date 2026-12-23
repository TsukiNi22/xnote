/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Functions.cpp

File Description:
##  xn_search_doc and xn_search_diff: the rows and the vocabulary delta of a record for the triggers of migration 3
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/Allocator.hpp"
#include "xnote/search/Functions.hpp"
#include "xnote/search/Extract.hpp"
#include "xnote/search/Text.hpp"
#include <string_view>
#include <functional>
#include <sqlite3.h>
#include <cstddef>
#include <string>
#include <vector>
#include <mutex>
#include <map>
#include <set>

/* ------------------------------- helpers ------------------------------- */

namespace {

std::string_view text_arg(sqlite3_value* value)
{
    const unsigned char* text = sqlite3_value_text(value);

    return text == nullptr ? std::string_view() : std::string_view(reinterpret_cast<const char*>(text), static_cast<std::size_t>(sqlite3_value_bytes(value)));
}

// The language of a row, as JSON text (only [a-z] kept: it is checked by the validators anyway)
std::string lang_json(const std::string& lang)
{
    std::string out = "\"";

    for (const char c: lang)
        if (c >= 'a' && c <= 'z') out += c;
    return out + "\"";
}

// A folded text holds letters, digits and spaces only, but the JSON stays valid whatever it holds
std::string string_json(const std::string& text)
{
    std::string out = "\"";

    for (const char c: text) {
        if (c == '"' || c == '\\') out += '\\';
        if (static_cast<unsigned char>(c) < 0x20) continue;
        out += c;
    }
    return out + "\"";
}

std::vector<xnote::search::Doc> docs_of(sqlite3_value** argv)
{
    if (sqlite3_value_type(argv[0]) == SQLITE_NULL || sqlite3_value_int(argv[3]) != 0) return {}; // xstyle: ignore LU-ARGS (SQL function arguments, not the command line)
    return xnote::search::Extract::rows(text_arg(argv[0]), text_arg(argv[1]), text_arg(argv[2]), text_arg(argv[4]));
}

void search_doc(sqlite3_context* context, int argc, sqlite3_value** argv)
{
    std::string json;

    if (argc != 5) _unlikely {
        sqlite3_result_error(context, "xn_search_doc: 5 arguments", -1);
        return;
    }
    try {
        json = xnote::search::Functions::doc(text_arg(argv[0]), text_arg(argv[1]), text_arg(argv[2]), sqlite3_value_type(argv[0]) == SQLITE_NULL || sqlite3_value_int(argv[3]) != 0, text_arg(argv[4]));
    } catch (...) {
        sqlite3_result_error_nomem(context);
        return;
    }
    sqlite3_result_text(context, json.data(), static_cast<int>(json.size()), SQLITE_TRANSIENT);
}

void search_diff(sqlite3_context* context, int argc, sqlite3_value** argv)
{
    std::string json;

    if (argc != 10) _unlikely {
        sqlite3_result_error(context, "xn_search_diff: 10 arguments", -1);
        return;
    }
    try {
        json = xnote::search::Functions::diff(docs_of(argv), docs_of(argv + 5));
    } catch (...) {
        sqlite3_result_error_nomem(context);
        return;
    }
    sqlite3_result_text(context, json.data(), static_cast<int>(json.size()), SQLITE_TRANSIENT);
}

int entry(sqlite3* db, char**, const void*)
{
    const int flags = SQLITE_UTF8 | SQLITE_DETERMINISTIC | SQLITE_INNOCUOUS;

    if (sqlite3_create_function_v2(db, "xn_search_doc", 5, flags, nullptr, search_doc, nullptr, nullptr, nullptr) != SQLITE_OK) return SQLITE_ERROR;
    return sqlite3_create_function_v2(db, "xn_search_diff", 10, flags, nullptr, search_diff, nullptr, nullptr, nullptr);
}

// Before main: every connection of the process gets the functions, the migrations of storage included
struct EarlyInstall {
    EarlyInstall(void) noexcept
    {
        try {
            xnote::search::Functions::install();
        } catch (...) {} // install() throws again where it is called on purpose
    }
};

const EarlyInstall early;

}

/* ------------------------------- Functions ------------------------------- */

void xnote::search::Functions::install(void)
{
    static std::mutex lock;
    static bool installed = false;
    std::lock_guard guard(lock);

    if (installed) return;
    xnote::storage::sealed::allocator::install(); // sqlite3_auto_extension initializes SQLite: the allocator comes first
    if (sqlite3_auto_extension(reinterpret_cast<void (*)(void)>(entry)) != SQLITE_OK) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, "cannot register the search functions");
    installed = true;
}

std::string xnote::search::Functions::doc(const std::string_view kind, const std::string_view id, const std::string_view data, const bool deleted, const std::string_view parent)
{
    std::string out = "[";

    if (deleted) return "[]";
    for (const xnote::search::Doc& doc: xnote::search::Extract::rows(kind, id, data, parent)) {
        if (out.size() > 1) out += ',';
        out += "{\"slot\":" + std::to_string(doc.slot) + ",\"lang\":" + lang_json(doc.lang);
        for (std::size_t field = 0; field < XNOTE_SEARCH_FIELDS; ++field)
            out += ",\"" + xnote::search::Extract::fieldName(field) + "\":" + string_json(xnote::search::Text::fold(doc.fields[field]));
        out += '}';
    }
    return out + "]";
}

std::string xnote::search::Functions::diff(const std::vector<xnote::search::Doc>& before, const std::vector<xnote::search::Doc>& after)
{
    std::map<std::string, long> counts; // term -> rows after - rows before
    std::string out = "[";
    const std::function<void(const std::vector<xnote::search::Doc>&, const long)> count = [&](const std::vector<xnote::search::Doc>& docs, const long sign) {
        for (const xnote::search::Doc& doc: docs) {
            std::set<std::string> terms;

            for (const std::string& field: doc.fields)
                for (std::string& token: xnote::search::Text::tokens(field))
                    terms.insert(std::move(token));
            for (const std::string& term: terms)
                counts[term] += sign;
        }
    };

    count(before, -1);
    count(after, 1);
    for (const auto &[term, delta]: counts) {
        if (delta == 0) continue;
        if (out.size() > 1) out += ',';
        out += "[" + string_json(term) + "," + std::to_string(delta) + "," + string_json(xnote::search::Text::phonetic(term)) + "]";
    }
    return out + "]";
}
