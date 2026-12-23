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
##  @file Notebook.cpp

File Description:
##  Notebook mode: its record kinds and its service (pages, links, journal...)
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/ContentSettings.hpp"
#include "xnote/notebook/Notebook.hpp"
#include "xnote/notebook/content/Check.hpp"
#include "xnote/notebook/content/Links.hpp"
#include "xnote/notebook/content/Page.hpp"
#include "xnote/notebook/tables/Tables.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <cstdint>
#include <utility>
#include <string>
#include <vector>
#include <tuple>
#include <set>

namespace {

constexpr const char* edge = "link";
constexpr const char* mention = "mention";
constexpr const char* templateEdge = "template";

// The member of a kind whose [[links]] are read (nullptr: the kind has none)
const char* linkMember(const std::string_view kind)
{
    if (kind == "pages" || kind == "journal") return "body";
    if (kind == "tasks" || kind == "calendar") return "note";
    if (kind == "bookmarks") return "notes";
    if (kind == "snippets") return "desc";
    return nullptr;
}

bool hasLinks(const std::string_view kind)
{
    return linkMember(kind) != nullptr;
}

xnote::storage::Ref ref(const std::string& kind, const std::string& id)
{
    xnote::storage::Ref out;

    out.kind = kind;
    out.id = id;
    return out;
}

// Every live or deleted record of a kind, page after page
std::vector<xnote::storage::Record> all(const xnote::notebook::IRecords& records, const std::string& kind)
{
    std::vector<xnote::storage::Record> out;
    xnote::storage::Query query;

    query.kind = kind;
    query.limit = 500;
    do {
        xnote::storage::Page page = records.list(query);
        for (xnote::storage::Record& record: page.records) out.push_back(std::move(record));
        query.cursor = page.next;
    } while (!query.cursor.empty());
    return out;
}

} // namespace

// ---------- Constructor ---------- //
xnote::notebook::Notebook::Notebook(xnote::notebook::IRecords& records) : _records(records)
{
}

// ---------- Pre-Function ---------- //
const std::vector<std::string_view>& xnote::notebook::Notebook::kinds(void)
{
    static const std::vector<std::string_view> list = {"pages", "journal", "tasks", "media", "bookmarks", "snippets", "tables", "rows", "templates", "calendar"};
    return list;
}

bool xnote::notebook::Notebook::isKind(const std::string_view kind)
{
    const std::vector<std::string_view>& list = Notebook::kinds();

    return std::find(list.begin(), list.end(), kind) != list.end();
}

// ---------- Private ---------- //
xnote::notebook::TitleIndex xnote::notebook::Notebook::index(void) const
{
    xnote::notebook::TitleIndex out;

    for (const xnote::storage::Record& page: all(this->_records, "pages")) {
        if (page.deleted) continue;
        for (const std::string& title: Page::titles(page.data)) out.emplace(Links::fold(title), page.id);
    }
    return out;
}

void xnote::notebook::Notebook::indexLinks(const xnote::storage::Record& record, const xnote::notebook::TitleIndex& titles)
{
    std::vector<xnote::storage::Ref> to;
    std::vector<xnote::storage::Ref> mentions;
    std::vector<xnote::storage::Ref> templates;

    if (!record.deleted) {
        std::vector<xnote::notebook::Link> links = Page::links(record.data, linkMember(record.kind));

        if (record.kind == "tasks" && !Page::string(record.data, "page").empty()) links.push_back(xnote::notebook::Link{Page::string(record.data, "page"), "", ""});
        for (const xnote::notebook::Link& link: links) {
            const std::string key = Links::fold(link.target);
            const auto found = titles.find(key);
            const xnote::storage::Ref target = ref("pages", found != titles.end() ? found->second : Links::slug(key));

            if (key.empty() || (target.kind == record.kind && target.id == record.id)) continue;
            if (std::find_if(to.begin(), to.end(), [&target](const xnote::storage::Ref& other) {return other.id == target.id;}) == to.end()) to.push_back(target);
        }
        if (record.kind == "journal") {
            for (const std::string& id: Page::list(record.data, "tasks")) mentions.push_back(ref("tasks", id));
            for (const std::string& id: Page::list(record.data, "events")) mentions.push_back(ref("calendar", id));
        }
        if (record.kind == "pages" && !Page::string(record.data, "template").empty()) templates.push_back(ref("templates", Page::string(record.data, "template")));
    }
    this->_records.setEdges(ref(record.kind, record.id), edge, to);
    if (record.kind == "journal") this->_records.setEdges(ref(record.kind, record.id), mention, mentions);
    if (record.kind == "pages") this->_records.setEdges(ref(record.kind, record.id), templateEdge, templates);
}

std::vector<xnote::storage::Ref> xnote::notebook::Notebook::targets(const std::string& id, const std::vector<std::string>& titles) const
{
    std::vector<xnote::storage::Ref> out;

    if (!id.empty()) out.push_back(ref("pages", id));
    for (const std::string& title: titles) out.push_back(ref("pages", Links::slug(title)));
    return out;
}

void xnote::notebook::Notebook::relink(const std::vector<std::string>& titles, const std::string& id)
{
    std::set<std::pair<std::string, std::string>> sources;

    for (const xnote::storage::Ref& target: this->targets(id, titles))
        for (const xnote::storage::Edge& link: this->_records.getBacklinks(target))
            if (link.kind == edge && !(link.from.kind == "pages" && link.from.id == id)) sources.emplace(link.from.kind, link.from.id);
    if (sources.empty()) return;
    const xnote::notebook::TitleIndex titlesNow = this->index();
    for (const std::pair<std::string, std::string>& source: sources) {
        const std::optional<xnote::storage::Record> record = this->_records.get(source.first, source.second);
        if (record.has_value() && hasLinks(record->kind)) this->indexLinks(*record, titlesNow);
    }
}

std::string xnote::notebook::Notebook::defaultLang(void) const
{
    const std::optional<xnote::storage::Record> stored = this->_records.get(ContentSettings::kind, ContentSettings::id);

    return stored.has_value() && !stored->deleted ? ContentSettings::authorLang(stored->data) : std::string("en");
}

// ---------- Function ---------- //
xnote::storage::Record xnote::notebook::Notebook::create(const std::string& kind, const std::string& data, const xnote::storage::Author& author, const std::string& id)
{
    if (xnote::notebook::tables::Tables::isKind(kind)) return xnote::notebook::tables::Tables(this->_records).create(kind, data, author, id);
    const std::string clean = Check::normalize(kind, data, author, this->defaultLang());
    // A journal entry is the one of its day: its id is its date
    const std::string key = kind == "journal" ? Page::string(clean, "date") : id;

    if (kind == "journal" && !id.empty() && id != key) throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, "date: must be the id of the entry");
    const xnote::storage::Record record = this->_records.create(kind, clean, author, key);

    if (kind == "pages") this->relink(Page::titles(record.data), record.id);
    if (hasLinks(kind)) this->indexLinks(record, this->index());
    return record;
}

xnote::storage::Record xnote::notebook::Notebook::update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op)
{
    if (xnote::notebook::tables::Tables::isKind(kind)) return xnote::notebook::tables::Tables(this->_records).update(kind, id, data, rev, author, op);
    const std::optional<xnote::storage::Record> old = this->_records.get(kind, id);

    if (!old.has_value() || (old->deleted && op != xnote::storage::Op::Revert)) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound, id);
    const std::string clean = Check::normalize(kind, data, author, this->defaultLang());

    if (kind == "journal" && Page::string(clean, "date") != id) throw utils::exception::ErrorException(utils::exception::ExternalCode::NotebookInvalid, "date: must be the id of the entry");
    const xnote::storage::Record record = this->_records.update(kind, id, clean, rev, author, op);

    if (kind == "pages") {
        std::vector<std::string> titles = Page::titles(record.data);
        for (const std::string& title: Page::titles(old->data)) titles.push_back(title);
        this->relink(titles, id);
    }
    if (hasLinks(kind)) this->indexLinks(record, this->index());
    return record;
}

xnote::storage::Record xnote::notebook::Notebook::remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author)
{
    if (xnote::notebook::tables::Tables::isKind(kind)) return xnote::notebook::tables::Tables(this->_records).remove(kind, id, rev, author);
    const std::optional<xnote::storage::Record> old = this->_records.get(kind, id);
    const xnote::storage::Record record = this->_records.remove(kind, id, rev, author);

    if (!old.has_value()) return record;
    if (hasLinks(kind)) this->_records.setEdges(ref(kind, id), edge, {});
    if (kind == "journal") this->_records.setEdges(ref(kind, id), mention, {});
    if (kind == "pages") this->_records.setEdges(ref(kind, id), templateEdge, {});
    if (kind == "pages") this->relink(Page::titles(old->data), id);
    return record;
}

std::vector<xnote::notebook::Backlink> xnote::notebook::Notebook::backlinks(const std::string& id) const
{
    std::set<std::pair<std::string, std::string>> from;
    std::vector<xnote::notebook::Backlink> out;
    const std::optional<xnote::storage::Record> page = this->_records.get("pages", id);
    const std::vector<std::string> titles = page.has_value() ? Page::titles(page->data) : std::vector<std::string>();

    for (const xnote::storage::Ref& target: this->targets(id, titles))
        for (const xnote::storage::Edge& link: this->_records.getBacklinks(target))
            if (link.kind == edge && !(link.from.kind == "pages" && link.from.id == id)) from.emplace(link.from.kind, link.from.id);
    for (const std::pair<std::string, std::string>& source: from) {
        const std::optional<xnote::storage::Record> record = this->_records.get(source.first, source.second);

        if (!record.has_value() || record->deleted) continue;
        xnote::notebook::Backlink back;
        back.id = record->id;
        back.kind = record->kind;
        back.title = record->kind == "journal" ? Page::string(record->data, "date") : Page::string(record->data, "title");
        out.push_back(std::move(back));
    }
    std::sort(out.begin(), out.end(), [](const xnote::notebook::Backlink& a, const xnote::notebook::Backlink& b) {return a.kind == b.kind ? a.id < b.id : a.kind < b.kind;});
    return out;
}

std::vector<std::string> xnote::notebook::Notebook::outgoing(const std::string& kind, const std::string& id) const
{
    std::vector<std::string> out;

    for (const xnote::storage::Edge& link: this->_records.getEdges(ref(kind, id)))
        if (link.kind == edge) out.push_back(link.to.id);
    return out;
}

void xnote::notebook::Notebook::reindex(void)
{
    const xnote::notebook::TitleIndex titles = this->index();

    for (const char* kind: {"pages", "journal", "tasks", "calendar", "bookmarks", "snippets"})
        for (const xnote::storage::Record& record: all(this->_records, kind)) this->indexLinks(record, titles);
}

std::vector<xnote::notebook::Backlink> xnote::notebook::Notebook::backlinks(const std::string& kind, const std::string& id) const
{
    std::set<std::tuple<std::string, std::string, std::string>> from; // kind, id, edge
    std::vector<xnote::notebook::Backlink> out;
    std::vector<xnote::storage::Ref> to;

    if (kind == "pages") {
        const std::optional<xnote::storage::Record> page = this->_records.get("pages", id);

        to = this->targets(id, page.has_value() ? Page::titles(page->data) : std::vector<std::string>());
    } else {
        to.push_back(ref(kind, id));
    }
    for (const xnote::storage::Ref& target: to)
        for (const xnote::storage::Edge& link: this->_records.getBacklinks(target))
            if (!(link.from.kind == kind && link.from.id == id)) from.emplace(link.from.kind, link.from.id, link.kind);
    for (const std::tuple<std::string, std::string, std::string>& source: from) {
        const std::optional<xnote::storage::Record> record = this->_records.get(std::get<0>(source), std::get<1>(source));

        if (!record.has_value() || record->deleted) continue;
        xnote::notebook::Backlink back;
        back.id = record->id;
        back.kind = record->kind;
        back.edge = std::get<2>(source);
        if (record->kind == "journal") back.title = back.date = Page::string(record->data, "date");
        else back.title = Page::string(record->data, "title");
        if (record->kind == "tasks") back.date = Page::string(record->data, "due");
        if (record->kind == "calendar") back.date = Page::string(record->data, "date");
        out.push_back(std::move(back));
    }
    static const std::vector<std::string> order = {"pages", "journal", "tasks", "calendar", "bookmarks", "snippets", "templates"};
    const auto rank = [](const std::string& value) {return std::find(order.begin(), order.end(), value) - order.begin();};

    std::sort(out.begin(), out.end(), [&rank](const xnote::notebook::Backlink& a, const xnote::notebook::Backlink& b) {
        if (a.kind != b.kind) return rank(a.kind) < rank(b.kind);
        if (a.kind == "journal") return a.date > b.date;
        return a.title == b.title ? a.id < b.id : a.title < b.title;
    });
    if (out.size() > Limits::backlinks) out.resize(Limits::backlinks);
    return out;
}
