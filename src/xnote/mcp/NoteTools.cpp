/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file NoteTools.cpp

File Description:
##  Search, read, tags, append, write and propose of the pages, with compact answers
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/wire/Json.hpp"
#include "xnote/mcp/NoteTools.hpp"
#include <algorithm>
#include <yyjson.h>
#include <chrono>
#include <memory>
#include <map>

namespace {

constexpr const char* NOTICE = "This base is sensitive: keep nothing of what you read from it and remove it from your context and files once the task is done.";
constexpr std::size_t ARGS_MAX = 200; // bytes of the log summary of a call
constexpr std::size_t PAGES_MAX = 4000; // pages read by list_tags

using Document = std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)>;

struct Tool {
    std::string_view name;
    bool (*allowed)(const xnote::mcp::Mode);
    bool write;
    std::string_view description;
    std::string_view schema;
};

constexpr Tool TOOLS[] = {
    {"search", &xnote::mcp::canRead, false, "Search the pages", R"j({"type":"object","properties":{"query":{"type":"string"},"limit":{"type":"integer"}},"required":["query"]})j"},
    {"read_page", &xnote::mcp::canRead, false, "Read one page (Markdown)", R"j({"type":"object","properties":{"id":{"type":"string"}},"required":["id"]})j"},
    {"list_tags", &xnote::mcp::canRead, false, "Tags of the pages with their count", R"j({"type":"object","properties":{}})j"},
    {"append_note", &xnote::mcp::canAppend, true, "Add a new page (nothing is merged: duplicates are possible)",
        R"j({"type":"object","properties":{"title":{"type":"string"},"body":{"type":"string"},"tags":{"type":"array","items":{"type":"string"}},"author":{"type":"string"}},"required":["title","body"]})j"},
    {"write_page", &xnote::mcp::canWrite, true, "Create a page, or replace the title, body or tags of the page `id`",
        R"j({"type":"object","properties":{"id":{"type":"string"},"title":{"type":"string"},"body":{"type":"string"},"tags":{"type":"array","items":{"type":"string"}},"author":{"type":"string"}}})j"},
    {"propose_edit", &xnote::mcp::canPropose, true, "Propose a new body for the page `id`: the user accepts or refuses it",
        R"j({"type":"object","properties":{"id":{"type":"string"},"title":{"type":"string"},"body":{"type":"string"},"author":{"type":"string"}},"required":["id","body"]})j"},
    {"propose_page", &xnote::mcp::canPropose, true, "Propose a new page: the user accepts or refuses it",
        R"j({"type":"object","properties":{"title":{"type":"string"},"body":{"type":"string"},"tags":{"type":"array","items":{"type":"string"}},"author":{"type":"string"}},"required":["title","body"]})j"},
};

std::string str(yyjson_val* object, const char* key)
{
    const char* text = yyjson_get_str(yyjson_obj_get(object, key));

    return text == nullptr ? std::string() : std::string(text);
}

std::vector<std::string> strings(yyjson_val* object, const char* key)
{
    std::vector<std::string> out;
    std::size_t index = 0;
    std::size_t max = 0;
    yyjson_val* value = nullptr;

    yyjson_arr_foreach(yyjson_obj_get(object, key), index, max, value)
    {
        if (yyjson_is_str(value)) out.emplace_back(yyjson_get_str(value));
    }
    return out;
}

std::string array_json(const std::vector<std::string>& values)
{
    std::string out = "[";

    for (const std::string& value: values)
        out += (out.size() == 1 ? "" : ",") + xnote::server::Json::escape(value);
    return out + "]";
}

std::string joined(const std::vector<std::string>& values)
{
    std::string out;

    for (const std::string& value: values)
        out += (out.empty() ? "" : ",") + value;
    return out;
}

// One request on the routes of the app; `ai` marks every write in the history
xnote::server::Response send(const xnote::mcp::Services& services, const xnote::server::Method method, const std::string& path, const std::string& body = {}, const std::map<std::string, std::string>& query = {}, const std::uint64_t rev = 0)
{
    xnote::server::Request request;

    request.method = method;
    request.path = path;
    request.body = body;
    request.ai = true;
    request.query.insert(query.begin(), query.end());
    if (!body.empty()) request.headers["content-type"] = "application/json";
    if (rev != 0) request.headers["if-match"] = std::to_string(rev);
    return services.dispatch(request);
}

// The JSON of an answer, an error of the routes becomes a McpToolFailed with its code and message
Document parsed(const xnote::server::Response& response)
{
    Document doc(yyjson_read(response.body.data(), response.body.size(), YYJSON_READ_NOFLAG), &yyjson_doc_free);
    yyjson_val* root = doc ? yyjson_doc_get_root(doc.get()) : nullptr;

    if (response.status >= 300 || root == nullptr) {
        yyjson_val* error = yyjson_obj_get(root, "error");

        throw utils::exception::ErrorException(utils::exception::ExternalCode::McpToolFailed, str(error, "code") + ": " + str(error, "message"));
    }
    return doc;
}

bool valid_id(const std::string& id)
{
    return !id.empty() && id.size() <= 128 && std::all_of(id.begin(), id.end(), [](const char c) {return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';});
}

class Run {
    private:
        const xnote::mcp::Scope& _scope;
        const xnote::mcp::Services& _services;
        yyjson_val* _args;
        const std::string _root;

        std::string path_(const std::string& id) const
        {
            if (!valid_id(id)) throw utils::exception::ErrorException(utils::exception::ExternalCode::McpToolFailed, "id: not a page id");
            return this->_root + "/pages/" + id;
        }

        std::string need_(const char* key) const
        {
            const std::string out = str(this->_args, key);

            if (out.empty()) throw utils::exception::ErrorException(utils::exception::ExternalCode::McpToolFailed, std::string(key) + " is required");
            return out;
        }

    public:
        std::string author(void) const
        {
            const std::string given = str(this->_args, "author");

            return given.empty() ? this->_scope.author : given;
        }

        std::string search(void) const
        {
            const std::int64_t limit = yyjson_get_int(yyjson_obj_get(this->_args, "limit"));
            const Document doc = parsed(send(this->_services, xnote::server::Method::Get, this->_root + "/search", {},
                {{"q", this->need_("query")}, {"kinds", "pages"}, {"limit", std::to_string(limit <= 0 || limit > 50 ? 10 : limit)}}));
            yyjson_val* data = yyjson_obj_get(yyjson_doc_get_root(doc.get()), "data");
            std::string out = "total " + std::to_string(yyjson_get_int(yyjson_obj_get(data, "total")));
            std::size_t index = 0;
            std::size_t max = 0;
            yyjson_val* result = nullptr;

            yyjson_arr_foreach(yyjson_obj_get(data, "results"), index, max, result)
            {
                yyjson_val* first = yyjson_arr_get_first(yyjson_obj_get(result, "highlights"));

                out += "\n" + str(result, "id") + "\t" + str(yyjson_obj_get(result, "title"), "text");
                if (first != nullptr) out += "\n  " + str(first, "text");
            }
            return out;
        }

        std::string readPage(void) const
        {
            const Document doc = parsed(send(this->_services, xnote::server::Method::Get, this->path_(this->need_("id"))));
            yyjson_val* record = yyjson_obj_get(yyjson_doc_get_root(doc.get()), "data");
            yyjson_val* data = yyjson_obj_get(record, "data");

            return "# " + str(data, "title") + "\nid: " + str(record, "id") + " rev: " + std::to_string(yyjson_get_uint(yyjson_obj_get(record, "rev"))) + " tags: " + joined(strings(data, "tags")) + "\n\n" + str(data, "body");
        }

        std::string listTags(void) const
        {
            std::map<std::string, std::size_t> counts;
            std::string cursor;
            std::string out;
            std::size_t read = 0;

            do {
                std::map<std::string, std::string> query = {{"limit", "500"}, {"fields", "tags"}};

                if (!cursor.empty()) query["cursor"] = cursor;

                const Document doc = parsed(send(this->_services, xnote::server::Method::Get, this->_root + "/pages", {}, query));
                std::size_t index = 0;
                std::size_t max = 0;
                yyjson_val* record = nullptr;

                yyjson_arr_foreach(yyjson_obj_get(yyjson_doc_get_root(doc.get()), "data"), index, max, record)
                {
                    for (const std::string& tag: strings(yyjson_obj_get(record, "data"), "tags"))
                        ++counts[tag];
                }
                read += max;
                cursor = str(yyjson_doc_get_root(doc.get()), "next");
            } while (!cursor.empty() && read < PAGES_MAX);
            for (const auto &[tag, count]: counts)
                out += tag + " " + std::to_string(count) + "\n";
            return out.empty() ? std::string("no tag") : out;
        }

        // The members of the call that a page takes, as the object of its data
        std::string pageData(const bool complete) const
        {
            std::string out = "{";

            for (const char* key: {"title", "body"}) {
                if (complete || yyjson_is_str(yyjson_obj_get(this->_args, key)))
                    out += std::string(out.size() == 1 ? "" : ",") + "\"" + key + "\":" + xnote::server::Json::escape(complete ? this->need_(key) : str(this->_args, key));
            }
            if (yyjson_is_arr(yyjson_obj_get(this->_args, "tags")))
                out += std::string(out.size() == 1 ? "" : ",") + "\"tags\":" + array_json(strings(this->_args, "tags"));
            return out + "}";
        }

        std::string create(void) const
        {
            const std::string body = "{\"data\":" + this->pageData(true) + ",\"author\":" + xnote::server::Json::escape(this->author()) + "}";
            const Document doc = parsed(send(this->_services, xnote::server::Method::Post, this->_root + "/pages", body));

            return "ok id=" + str(yyjson_obj_get(yyjson_doc_get_root(doc.get()), "data"), "id") + " rev=1";
        }

        std::string writePage(void) const
        {
            const std::string id = str(this->_args, "id");

            if (id.empty()) return this->create();

            const std::string path = this->path_(id);
            const Document current = parsed(send(this->_services, xnote::server::Method::Get, path));
            const std::uint64_t rev = yyjson_get_uint(yyjson_obj_get(yyjson_obj_get(yyjson_doc_get_root(current.get()), "data"), "rev"));
            const std::string body = "{\"data\":" + this->pageData(false) + ",\"author\":" + xnote::server::Json::escape(this->author()) + "}";
            const Document doc = parsed(send(this->_services, xnote::server::Method::Patch, path, body, {}, rev));

            return "ok id=" + id + " rev=" + std::to_string(yyjson_get_uint(yyjson_obj_get(yyjson_doc_get_root(doc.get()), "rev")));
        }

        // The answer never says what the page holds nor if it exists: the modes that propose may not read
        std::string propose(const bool edit) const
        {
            xnote::mcp::Proposal proposal;

            proposal.date = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
            proposal.author = this->author().substr(0, 128);
            proposal.kind = edit ? "edit" : "create";
            proposal.after = this->need_("body");
            proposal.tags = strings(this->_args, "tags");
            if (edit) {
                proposal.page = this->need_("id");

                const xnote::server::Response response = send(this->_services, xnote::server::Method::Get, this->path_(proposal.page));

                if (response.status == 200) {
                    const Document doc = parsed(response);
                    yyjson_val* record = yyjson_obj_get(yyjson_doc_get_root(doc.get()), "data");

                    proposal.rev = yyjson_get_uint(yyjson_obj_get(record, "rev"));
                    proposal.title = str(yyjson_obj_get(record, "data"), "title");
                    proposal.before = str(yyjson_obj_get(record, "data"), "body");
                }
            }
            if (!str(this->_args, "title").empty() || !edit) proposal.title = this->need_("title");
            return "proposal " + std::to_string(this->_services.propose(proposal)) + " stored, waiting for the user";
        }

        // What the log shows of the call: the query, id or title, never a body
        std::string summary(void) const
        {
            for (const char* key: {"query", "id", "title"}) {
                const std::string value = str(this->_args, key);

                if (!value.empty()) return value.substr(0, ARGS_MAX);
            }
            return {};
        }

        std::string run(const std::string_view name) const
        {
            if (name == "search") return this->search();
            if (name == "read_page") return this->readPage();
            if (name == "list_tags") return this->listTags();
            if (name == "append_note") return this->create();
            if (name == "write_page") return this->writePage();
            return this->propose(name == "propose_edit");
        }

        Run(const xnote::mcp::Scope& scope, const xnote::mcp::Services& services, yyjson_val* args): _scope{scope}, _services{services}, _args{args}, _root{"/api/v1/b/" + scope.base} { /* Nothing */ };
};

}

std::string xnote::mcp::NoteTools::instructions(void) const
{
    std::string out = "xnote notebook, mode " + std::string(xnote::mcp::modeName(this->_scope.mode)) + ". Pages are Markdown; [[title]] links pages. Give your name in `author`.";

    if (this->_scope.sensitive) out += std::string(" ") + NOTICE;
    return out;
}

std::string xnote::mcp::NoteTools::list(void) const
{
    std::string out = "[";

    for (const Tool& tool: TOOLS) {
        if (!tool.allowed(this->_scope.mode)) continue;
        out += std::string(out.size() == 1 ? "" : ",") + "{\"name\":\"" + std::string(tool.name) + "\",\"description\":" + xnote::server::Json::escape(tool.description) + ",\"inputSchema\":" + std::string(tool.schema) + "}";
    }
    return out + "]";
}

std::optional<xnote::mcp::Reply> xnote::mcp::NoteTools::call(const std::string_view name, const std::string_view arguments)
{
    const Tool* tool = std::find_if(std::begin(TOOLS), std::end(TOOLS), [name](const Tool& one) {return one.name == name;});
    const Document doc(yyjson_read(arguments.data(), arguments.size(), YYJSON_READ_NOFLAG), &yyjson_doc_free);
    const Run run(this->_scope, this->_services, doc ? yyjson_doc_get_root(doc.get()) : nullptr);
    xnote::mcp::Call entry;
    xnote::mcp::Reply reply;

    entry.date = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    entry.tool = std::string(name.substr(0, 64));
    entry.args = run.summary();
    entry.mode = std::string(xnote::mcp::modeName(this->_scope.mode));
    if (tool == std::end(TOOLS) || !tool->allowed(this->_scope.mode)) {
        const bool readOnly = tool != std::end(TOOLS) && tool->write && this->_scope.mode == xnote::mcp::Mode::Read;

        entry.result = "refused";
        entry.note = readOnly ? "read-only active" : "not found";
        this->_services.log(entry);
        if (!readOnly) return std::nullopt;
        return xnote::mcp::Reply{"read-only active", true};
    }
    try {
        reply.text = run.run(name);
        if (this->_scope.sensitive) reply.text += std::string("\n\n") + NOTICE;
        entry.result = xnote::mcp::canPropose(this->_scope.mode) && tool->write ? "inbox" : "ok";
    } catch (const utils::exception::IException& e) {
        reply = {e.info(), true};
        entry.result = "refused";
        entry.note = reply.text.substr(0, ARGS_MAX);
    }
    this->_services.log(entry);
    return reply;
}
