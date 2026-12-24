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
##  @file Templates.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/Templates.hpp"
#include "xnote/notebook/content/Check.hpp"
#include "xnote/notebook/content/Links.hpp"
#include "xnote/notebook/content/Days.hpp"
#include "xnote/notebook/content/Page.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <yyjson.h>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using utils::exception::ExternalCode;

[[noreturn]] void invalid(const std::string& path, const std::string& rule)
{
    throw utils::exception::ErrorException(ExternalCode::NotebookInvalid, path + ": " + rule);
}

// A mutable object parsed from a JSON text (the request `data`, or a stored record)
class Doc {
    private:
        yyjson_doc* _in = nullptr;

    public:
        yyjson_mut_doc* out = nullptr;
        yyjson_mut_val* root = nullptr;

        Doc& operator=(const Doc& other) = delete;
        Doc(const Doc& other) = delete;

        explicit Doc(const std::string_view json)
        {
            this->_in = yyjson_read(json.data(), json.size(), YYJSON_READ_NOFLAG);
            if (this->_in == nullptr || !yyjson_is_obj(yyjson_doc_get_root(this->_in))) {
                yyjson_doc_free(this->_in);
                invalid("data", "must be a JSON object");
            }
            this->out = yyjson_doc_mut_copy(this->_in, nullptr);
            this->root = yyjson_mut_doc_get_root(this->out);
        }

        ~Doc()
        {
            yyjson_mut_doc_free(this->out);
            yyjson_doc_free(this->_in);
        }

        void set(const char* key, const std::string& value) const
        {
            yyjson_mut_obj_put(this->root, yyjson_mut_strcpy(this->out, key), yyjson_mut_strncpy(this->out, value.data(), value.size()));
        }

        bool has(const char* key) const {return yyjson_mut_obj_get(this->root, key) != nullptr;};

        std::string write(void) const
        {
            std::size_t length = 0;
            char* text = yyjson_mut_write(this->out, YYJSON_WRITE_NOFLAG, &length);
            std::string result(text == nullptr ? "{}" : std::string(text, length));

            std::free(text);
            return result;
        }
};

// The tags of `extra` that `data` does not have yet are appended
void mergeTags(const Doc& data, const std::vector<std::string>& extra)
{
    std::vector<std::string> tags = xnote::notebook::Page::list(data.write(), "tags");
    yyjson_mut_val* list = yyjson_mut_arr(data.out);

    for (const std::string& tag: extra)
        if (std::find(tags.begin(), tags.end(), tag) == tags.end()) tags.push_back(tag);
    for (const std::string& tag: tags) yyjson_mut_arr_add_strncpy(data.out, list, tag.data(), tag.size());
    yyjson_mut_obj_put(data.root, yyjson_mut_strcpy(data.out, "tags"), list);
}

// The journal entry of the day already exists: the template is appended to it (only when asked)
void appendEntry(xnote::notebook::IRecords& records, const xnote::storage::Record& existing, const std::string& day, const Doc& data, const std::string& body, const xnote::notebook::UseRequest& request, xnote::notebook::Used& out)
{
    if (!request.append) throw utils::exception::ErrorException(ExternalCode::StorageConflict, day);
    const Doc entry(existing.data);
    const std::string old = xnote::notebook::Page::string(existing.data, "body");

    entry.set("body", old.empty() ? body : old + "\n\n" + body);
    mergeTags(entry, xnote::notebook::Page::list(data.write(), "tags"));
    if (data.has("mood") && !entry.has("mood")) yyjson_mut_obj_put(entry.root, yyjson_mut_strcpy(entry.out, "mood"), yyjson_mut_obj_get(data.root, "mood"));
    out.data = xnote::notebook::Check::normalize("journal", entry.write(), request.author, request.defaultLang);
    if (request.dryRun) {
        out.dry = true;
        return;
    }
    out.record = records.update("journal", day, out.data, request.rev, request.author);
}

// The id of a new page: the slug of its title, numbered until no page has it
std::string freeKey(const xnote::notebook::IRecords& records, const std::string& title)
{
    const std::string base = xnote::notebook::Links::slug(title).empty() ? std::string("page") : xnote::notebook::Links::slug(title);
    std::string key = base;
    std::size_t n = 1;

    while (records.get("pages", key).has_value()) key = base + "-" + std::to_string(++n);
    return key;
}

} // namespace

std::string xnote::notebook::Templates::render(const std::string_view body, const std::string_view title, const std::string_view date, const std::string_view time, const std::string_view author)
{
    std::string out;
    std::size_t at = 0;

    while (at < body.size()) {
        const std::size_t open = body.find("{{", at);
        const std::size_t close = open == std::string_view::npos ? open : body.find("}}", open + 2);

        if (close == std::string_view::npos) break;
        std::string name(body.substr(open + 2, close - open - 2));
        std::string value;
        bool known = true;

        name.erase(0, name.find_first_not_of(" \t"));
        name.erase(name.find_last_not_of(" \t") + 1);
        if (name == "title") value = std::string(title);
        else if (name == "date") value = std::string(date);
        else if (name == "time") value = std::string(time);
        else if (name == "week") value = Days::week(date);
        else if (name == "author") value = std::string(author);
        else known = false;
        out.append(body.substr(at, open - at));
        out.append(known ? value : std::string(body.substr(open, close + 2 - open)));
        at = close + 2;
    }
    out.append(body.substr(at));
    return out;
}

xnote::notebook::Used xnote::notebook::Templates::use(xnote::notebook::IRecords& records, const std::string& id, const xnote::notebook::UseRequest& request)
{
    xnote::notebook::Used out;
    const std::optional<xnote::storage::Record> stored = records.get("templates", id);
    const std::string source = stored.has_value() && !stored->deleted ? stored->data : (id == "blank" ? Templates::blank() : std::string());

    if (source.empty()) throw utils::exception::ErrorException(ExternalCode::StorageNotFound, id);
    std::vector<std::string> kinds = Page::list(source, "kinds");
    if (kinds.empty()) kinds.push_back("pages");
    const std::string into = request.into.empty() ? kinds.front() : request.into;

    if (std::find(kinds.begin(), kinds.end(), into) == kinds.end()) invalid("into", "this template does not create " + into.substr(0, 16));
    const std::string today = request.today.empty() ? Check::today() : request.today;
    const std::string day = request.date.empty() ? today : request.date;
    const std::string time = request.time.empty() ? Days::clock() : request.time;
    const std::string lang = request.lang.empty() ? request.defaultLang : request.lang;

    if (!Check::isDate(day)) invalid("date", "must be a date YYYY-MM-DD");
    if (time.size() != 5 || time[2] != ':') invalid("time", "must be a time HH:MM");
    if (!Check::isLang(lang)) invalid("lang", "must be a language code of 2 or 3 lower case letters");
    const std::string title = Check::name(request.title);
    if (into == "pages" && title.empty()) invalid("title", "is required");
    const std::string body = Templates::render(Page::localized(source, "body", lang), into == "pages" ? title : (title.empty() ? day : title), day, time, request.author.name);
    Doc data(request.data);

    out.kind = into;
    if (into == "journal") {
        const std::optional<xnote::storage::Record> existing = records.get("journal", day);

        if (existing.has_value() && !existing->deleted) {
            appendEntry(records, *existing, day, data, body, request, out);
            return out;
        }
        data.set("date", day);
    } else if (!data.has("folder")) {
        data.set("folder", "Inbox");
    }
    if (into == "pages") {
        data.set("title", title);
        data.set("template", id);
    }
    data.set("body", body);
    data.set("lang", lang);
    out.created = true;
    out.data = Check::normalize(into, data.write(), request.author, request.defaultLang);
    if (request.dryRun) {
        out.dry = true;
        return out;
    }
    std::string key = into == "journal" ? day : request.id;

    if (into == "pages" && key.empty()) key = freeKey(records, title);
    out.record = records.create(into, out.data, request.author, key);
    return out;
}
