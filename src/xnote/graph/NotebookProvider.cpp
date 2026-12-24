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
##  @file NotebookProvider.cpp
File Description:
##  Notebook nodes: pages, journal entries, sections, tags and media embeds
\**************************************************************/
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/graph/NotebookProvider.hpp"
#include "xnote/graph/GraphType.hpp"
#include "xnote/graph/Label.hpp"
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <yyjson.h>
#include <cstddef>
#include <string>
#include <vector>

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::size_t MAX_EMBEDS = 200; // media nodes of one page

// The ids of (media:<id>) in a Markdown body, first seen first
void embeds_of(const std::string& body, std::vector<std::string>& out)
{
    std::size_t at = 0;

    while ((at = body.find("(media:", at)) != std::string::npos && out.size() < MAX_EMBEDS) {
        std::size_t end = at + 7;
        std::string id;

        while (end < body.size() && ((body[end] >= 'a' && body[end] <= 'z') || (body[end] >= 'A' && body[end] <= 'Z') || (body[end] >= '0' && body[end] <= '9') || body[end] == '.' || body[end] == '_' || body[end] == '-'))
            id += body[end++];
        if (end < body.size() && body[end] == ')' && !id.empty() && std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
        at = end;
    }
}

struct Parsed {
    std::string folder;
    std::vector<std::string> tags;
    std::vector<std::string> embeds;
};

Parsed parse_page(const std::string& data)
{
    yyjson_doc* doc = yyjson_read(data.data(), data.size(), YYJSON_READ_NOFLAG);
    yyjson_val* root = doc != nullptr ? yyjson_doc_get_root(doc) : nullptr;
    Parsed out;

    if (root != nullptr && yyjson_is_obj(root)) {
        yyjson_val* folder = yyjson_obj_get(root, "folder");
        yyjson_val* tags = yyjson_obj_get(root, "tags");
        yyjson_val* body = yyjson_obj_get(root, "body");
        yyjson_val* tr = yyjson_obj_get(root, "tr");
        std::size_t index = 0;
        std::size_t max = 0;
        yyjson_val* key = nullptr;
        yyjson_val* entry = nullptr;

        if (yyjson_is_str(folder)) out.folder = std::string(yyjson_get_str(folder), yyjson_get_len(folder));
        if (yyjson_is_arr(tags)) {
            yyjson_arr_foreach(tags, index, max, entry) {
                if (yyjson_is_str(entry) && yyjson_get_len(entry) > 0) out.tags.emplace_back(yyjson_get_str(entry), yyjson_get_len(entry));
            }
        }
        if (yyjson_is_str(body)) embeds_of(std::string(yyjson_get_str(body), yyjson_get_len(body)), out.embeds);
        if (yyjson_is_obj(tr)) {
            yyjson_obj_foreach(tr, index, max, key, entry) {
                yyjson_val* text = yyjson_is_obj(entry) ? yyjson_obj_get(entry, "body") : nullptr;

                if (yyjson_is_str(text)) embeds_of(std::string(yyjson_get_str(text), yyjson_get_len(text)), out.embeds);
            }
        }
    }
    yyjson_doc_free(doc);
    return out;
}

std::string key_of(const std::string& kind, const std::string& id)
{
    return kind + '\x1f' + id;
}

// A page with its section, its tags and its media; linked: a link edge touches it
void add_page(xnote::graph::Model& model, const xnote::storage::Record& page, const bool linked, const std::unordered_map<std::string, const xnote::storage::Record*>& media)
{
    xnote::graph::Node node = model.nodeFor(page);
    const Parsed parsed = parse_page(page.data);
    std::string cover;

    node.category = linked ? "page" : "orphan";
    for (const std::string& id: parsed.embeds) {
        const auto found = media.find(id);
        const std::string type = found == media.end() ? std::string() : xnote::graph::Label::text(found->second->data, "type");

        if (type == "image" || type == "gif" || type == "video") {
            cover = id;
            break;
        }
    }
    node.info = "{\"cover\":" + (cover.empty() ? std::string("null") : xnote::graph::Label::quote("media:" + cover)) + "}";
    if (!model.add(node)) return;
    if (!parsed.folder.empty()) {
        xnote::graph::Node section;

        section.id = "section:" + parsed.folder;
        section.category = "section";
        section.kind = "section";
        section.label = xnote::graph::Label::quote(parsed.folder);
        section.layer = 1;
        (void)model.add(section);
        model.link(node.id, section.id, "section", true);
    }
    for (const std::string& tag: parsed.tags) {
        xnote::graph::Node leaf;

        leaf.id = "tag:" + tag;
        leaf.category = "tag";
        leaf.kind = "tag";
        leaf.label = xnote::graph::Label::quote("#" + tag);
        leaf.layer = 2;
        (void)model.add(leaf);
        model.link(node.id, leaf.id, "tag", true);
    }
    for (const std::string& id: parsed.embeds) {
        const auto found = media.find(id);

        if (found == media.end()) continue;
        (void)model.add(model.nodeFor(*found->second));
        model.link(node.id, "media:" + id, "embed", true);
    }
}

}

/* ------------------------------- provider ------------------------------- */

void xnote::graph::NotebookProvider::provide(xnote::graph::Model& model) const
{
    std::unordered_map<std::string, std::size_t> links; // link edges touching a record
    std::unordered_set<std::string> touched; // records with an edge of any kind (journal)
    std::unordered_map<std::string, const xnote::storage::Record*> media;
    const std::vector<xnote::storage::Edge>& edges = model.edges();

    model.expect({"page", "orphan", "missing", "journal", "section", "tag", "media"});
    model.markDone("pages");
    model.markDone("journal");
    model.allowMissing("pages");
    for (const xnote::storage::Edge& edge: edges) {
        touched.insert(key_of(edge.from.kind, edge.from.id));
        if (edge.kind != "link") continue;
        ++links[key_of(edge.from.kind, edge.from.id)];
        ++links[key_of(edge.to.kind, edge.to.id)];
    }
    for (const xnote::storage::Record& record: model.records("media"))
        media.emplace(record.id, &record);
    for (const xnote::storage::Record& page: model.records("pages"))
        add_page(model, page, links.contains(key_of("pages", page.id)), media);
    for (const xnote::storage::Record& entry: model.records("journal"))
        if (touched.contains(key_of("journal", entry.id))) (void)model.add(model.nodeFor(entry));
}
