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
##  @file Protocol.cpp

File Description:
##  initialize, ping, tools/list and tools/call of the Model Context Protocol
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/server/wire/Json.hpp"
#include "xnote/mcp/Protocol.hpp"
#include <yyjson.h>
#include <cstdlib>
#include <memory>

#ifndef XNOTE_VERSION
    #error "XNOTE_VERSION is defined by the CMakeLists.txt (project version)"
#endif

namespace {

constexpr const char* LATEST = "2025-06-18";

using Document = std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)>;

std::string value_json(yyjson_val* value)
{
    std::size_t length = 0;
    const std::unique_ptr<char, decltype(&std::free)> text(yyjson_val_write(value, YYJSON_WRITE_NOFLAG, &length), &std::free);

    return text ? std::string(text.get(), length) : std::string("null");
}

std::string answer(const std::string& id, const std::string& result)
{
    return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"result\":" + result + "}";
}

std::string failure(const std::string& id, const int code, const std::string_view message)
{
    return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"error\":{\"code\":" + std::to_string(code) + ",\"message\":" + xnote::server::Json::escape(message) + "}}";
}

std::string initialize(yyjson_val* params, const xnote::mcp::IToolHost& host)
{
    const char* asked = yyjson_get_str(yyjson_obj_get(params, "protocolVersion"));
    std::string version = LATEST;

    for (const std::string_view known: {"2025-06-18", "2025-03-26", "2024-11-05"}) {
        if (asked != nullptr && known == asked) version = known;
    }
    return "{\"protocolVersion\":" + xnote::server::Json::escape(version) + ",\"capabilities\":{\"tools\":{}},\"serverInfo\":{\"name\":\"xnote\",\"version\":" + xnote::server::Json::escape(XNOTE_VERSION)
        + "},\"instructions\":" + xnote::server::Json::escape(host.instructions()) + "}";
}

std::string call(const std::string& id, yyjson_val* params, xnote::mcp::IToolHost& host)
{
    const char* name = yyjson_get_str(yyjson_obj_get(params, "name"));
    yyjson_val* arguments = yyjson_obj_get(params, "arguments");

    if (name == nullptr || (arguments != nullptr && !yyjson_is_obj(arguments))) return failure(id, -32602, "name and an arguments object are expected");

    const std::optional<xnote::mcp::Reply> reply = host.call(name, arguments == nullptr ? std::string("{}") : value_json(arguments));

    if (!reply) return failure(id, -32602, "Unknown tool: " + std::string(name));
    return answer(id, "{\"content\":[{\"type\":\"text\",\"text\":" + xnote::server::Json::escape(reply->text) + "}],\"isError\":" + (reply->error ? "true" : "false") + "}");
}

}

std::optional<std::string> xnote::mcp::Protocol::handle(const std::string_view message, xnote::mcp::IToolHost& host)
{
    const Document doc(yyjson_read(message.data(), message.size(), YYJSON_READ_NOFLAG), &yyjson_doc_free);

    if (!doc) return failure("null", -32700, "Parse error");

    yyjson_val* root = yyjson_doc_get_root(doc.get());
    const char* method = yyjson_get_str(yyjson_obj_get(root, "method"));
    yyjson_val* key = yyjson_obj_get(root, "id");

    if (method == nullptr) return failure("null", -32600, "Invalid request");
    if (key == nullptr) return std::nullopt; // notification

    const std::string id = value_json(key);
    const std::string_view name = method;
    yyjson_val* params = yyjson_obj_get(root, "params");

    if (name == "initialize") return answer(id, initialize(params, host));
    if (name == "ping") return answer(id, "{}");
    if (name == "tools/list") return answer(id, "{\"tools\":" + host.list() + "}");
    if (name == "tools/call") return call(id, params, host);
    return failure(id, -32601, "Method not found");
}
