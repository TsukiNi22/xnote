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
##  @file GraphBuilder.cpp
File Description:
##  Unit tests of the graph builder on a fake source: categories, links, sections, tags, media, around a node, categories only, limits, timing
\**************************************************************/
#define _Exception
#include <utils/utils.hpp>
#include "xnote/graph/GraphBuilder.hpp"
#include "xnote/graph/IGraphSource.hpp"
#include "xnote/graph/GraphType.hpp"
#include "xnote/graph/Label.hpp"
#include "tools/ExpectCode.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <iostream>
#include <chrono>
#include <string>
#include <vector>
#include <map>

using Code = utils::exception::ExternalCode;
using xnote::graph::Graph;
using xnote::graph::Query;
using xnote::graph::View;

/* ------------------------------- fixture ------------------------------- */

namespace {

class FakeSource final: public xnote::graph::IGraphSource {
    public:
        std::map<std::string, std::vector<xnote::storage::Record>> kinds;
        std::vector<xnote::storage::Edge> links;

        std::vector<xnote::storage::Record> records(const std::string& kind) const override
        {
            const auto found = this->kinds.find(kind);

            return found == this->kinds.end() ? std::vector<xnote::storage::Record>() : found->second;
        }

        std::vector<xnote::storage::Edge> edges(void) const override {return this->links;};

        void put(const std::string& kind, const std::string& id, const std::string& data)
        {
            xnote::storage::Record record;

            record.kind = kind;
            record.id = id;
            record.data = data;
            record.rev = 1;
            this->kinds[kind].push_back(record);
        }

        void page(const std::string& id, const std::string& title, const std::string& folder = "", const std::string& tags = "[]", const std::string& body = "")
        {
            this->put("pages", id, "{\"title\":\"" + title + "\",\"folder\":\"" + folder + "\",\"tags\":" + tags + ",\"body\":\"" + body + "\"}");
        }

        void link(const std::string& from, const std::string& to, const std::string& kind = "link", const std::string& fromKind = "pages", const std::string& toKind = "pages")
        {
            this->links.push_back({{fromKind, from}, {toKind, to}, kind});
        }
};

const xnote::graph::Node* find(const Graph& graph, const std::string& id)
{
    const auto found = std::find_if(graph.nodes.begin(), graph.nodes.end(), [&id](const xnote::graph::Node& node) {return node.id == id;});

    return found == graph.nodes.end() ? nullptr : &*found;
}

bool has_edge(const Graph& graph, const std::string& from, const std::string& to, const std::string& kind)
{
    return std::any_of(graph.edges.begin(), graph.edges.end(), [&](const xnote::graph::Edge& edge) {return edge.from == from && edge.to == to && edge.kind == kind;});
}

const xnote::graph::Category* category(const Graph& graph, const std::string& name)
{
    const auto found = std::find_if(graph.categories.begin(), graph.categories.end(), [&name](const xnote::graph::Category& item) {return item.category == name;});

    return found == graph.categories.end() ? nullptr : &*found;
}

Graph build(const FakeSource& source, const Query& query = Query())
{
    return xnote::graph::GraphBuilder("notebook").build(source, "notebook", query);
}

// a - b - c - d in a chain
void chain(FakeSource& source)
{
    for (const char* id: {"a", "b", "c", "d"})
        source.page(id, id);
    source.link("a", "b");
    source.link("b", "c");
    source.link("c", "d");
}

}

/* ------------------------------- pages ------------------------------- */

TEST(GraphBuilder, PagesAreLinkedOrphanOrMissing) {
    FakeSource source;

    source.page("home", "Home");
    source.page("guide", "Guide");
    source.page("alone", "Alone");
    source.link("home", "guide");
    source.link("home", "ghost"); // nobody wrote it
    const Graph graph = build(source);

    ASSERT_NE(find(graph, "pages:home"), nullptr);
    EXPECT_EQ(find(graph, "pages:home")->category, "page");
    EXPECT_EQ(find(graph, "pages:guide")->category, "page");
    EXPECT_EQ(find(graph, "pages:alone")->category, "orphan");
    ASSERT_NE(find(graph, "pages:ghost"), nullptr);
    EXPECT_EQ(find(graph, "pages:ghost")->category, "missing");
    EXPECT_EQ(find(graph, "pages:ghost")->refId, "ghost");
    EXPECT_EQ(find(graph, "pages:home")->weight, 2u);
    EXPECT_EQ(find(graph, "pages:alone")->weight, 0u);
    EXPECT_TRUE(has_edge(graph, "pages:home", "pages:ghost", "link"));
    EXPECT_EQ(graph.totalNodes, 4u);
    EXPECT_EQ(graph.totalEdges, 2u);
    EXPECT_EQ(category(graph, "page")->count, 2u);
    EXPECT_EQ(category(graph, "orphan")->shown, 1u);
}

TEST(GraphBuilder, CategoriesAreListedInTheOrderOfTheLegend) {
    FakeSource source;

    source.page("a", "A", "Docs", R"(["t"])");
    source.page("b", "B");
    source.link("a", "ghost");
    const Graph graph = build(source);
    std::vector<std::string> names;

    for (const xnote::graph::Category& item: graph.categories)
        names.push_back(item.category);
    EXPECT_EQ(names, (std::vector<std::string>{"page", "orphan", "missing", "section", "tag"}));
    EXPECT_EQ(category(graph, "section")->layer, 1);
    EXPECT_EQ(category(graph, "tag")->layer, 2);
}

TEST(GraphBuilder, ASectionAndTagsAreNodesWithWeakEdges) {
    FakeSource source;

    source.page("a", "A", "Projects", R"(["x","y"])");
    source.page("b", "B", "Projects", R"(["x"])");
    const Graph graph = build(source);

    ASSERT_NE(find(graph, "section:Projects"), nullptr);
    ASSERT_NE(find(graph, "tag:x"), nullptr);
    EXPECT_EQ(find(graph, "tag:x")->label, "\"#x\"");
    EXPECT_EQ(find(graph, "tag:x")->weight, 2u);
    EXPECT_TRUE(has_edge(graph, "pages:a", "section:Projects", "section"));
    EXPECT_TRUE(has_edge(graph, "pages:a", "tag:y", "tag"));
    for (const xnote::graph::Edge& edge: graph.edges)
        EXPECT_TRUE(edge.weak);
    EXPECT_TRUE(find(graph, "section:Projects")->refKind.empty());
}

TEST(GraphBuilder, MediaEmbedsBecomeNodesAndTheFirstPictureIsTheCover) {
    FakeSource source;

    source.put("media", "m-doc", R"({"title":"Manual","type":"pdf"})");
    source.put("media", "m-pic", R"({"title":"Photo","type":"image"})");
    source.put("media", "m-unused", R"({"title":"Unused","type":"image"})");
    source.page("a", "A", "", "[]", "![x](media:m-doc) and ![y](media:m-pic) and ![z](media:m-gone)");
    const Graph graph = build(source);

    ASSERT_NE(find(graph, "media:m-pic"), nullptr);
    EXPECT_EQ(find(graph, "media:m-pic")->info, R"({"type":"image"})");
    EXPECT_EQ(find(graph, "media:m-pic")->layer, 2);
    EXPECT_EQ(find(graph, "media:m-unused"), nullptr); // no page shows it
    EXPECT_EQ(find(graph, "media:m-gone"), nullptr);   // no such record
    EXPECT_TRUE(has_edge(graph, "pages:a", "media:m-doc", "embed"));
    EXPECT_EQ(find(graph, "pages:a")->info, R"({"cover":"media:m-pic"})");
}

TEST(GraphBuilder, TranslatedTitlesGiveALanguageObject) {
    FakeSource source;

    source.put("pages", "home", R"({"title":"Home","lang":"en","tr":{"fr":{"title":"Accueil"}}})");
    source.put("pages", "plain", R"({"title":"Plain"})");
    const Graph graph = build(source);

    EXPECT_EQ(find(graph, "pages:home")->label, R"({"en":"Home","fr":"Accueil"})");
    EXPECT_EQ(find(graph, "pages:plain")->label, "\"Plain\"");
}

/* ------------------------------- other kinds ------------------------------- */

TEST(GraphBuilder, JournalEntriesAppearOnlyWithAnEdge) {
    FakeSource source;

    source.page("a", "A");
    source.put("journal", "2026-12-01", R"({"date":"2026-12-01"})");
    source.put("journal", "2026-12-02", R"({"date":"2026-12-02"})");
    source.link("2026-12-01", "a", "link", "journal");
    const Graph graph = build(source);

    ASSERT_NE(find(graph, "journal:2026-12-01"), nullptr);
    EXPECT_EQ(find(graph, "journal:2026-12-01")->category, "journal");
    EXPECT_EQ(find(graph, "journal:2026-12-01")->label, "\"2026-12-01\"");
    EXPECT_EQ(find(graph, "journal:2026-12-02"), nullptr);
    EXPECT_EQ(find(graph, "pages:a")->category, "page"); // a link from the journal counts
}

TEST(GraphBuilder, AKindWithoutAProviderGetsNodesOnlyThroughEdges) {
    FakeSource source;

    source.page("home", "Home");
    source.put("tasks", "t1", R"({"title":"Write"})");
    source.put("tasks", "t2", R"({"title":"Never linked"})");
    source.put("rows", "tab.r1", R"({"title":"Row one"})");
    source.link("t1", "home", "link", "tasks");
    source.link("tab.r1", "home", "relation", "rows");
    const Graph graph = build(source);

    ASSERT_NE(find(graph, "tasks:t1"), nullptr);
    EXPECT_EQ(find(graph, "tasks:t1")->category, "tasks");
    EXPECT_EQ(find(graph, "tasks:t1")->label, "\"Write\"");
    EXPECT_EQ(find(graph, "tasks:t2"), nullptr);
    EXPECT_TRUE(has_edge(graph, "rows:tab.r1", "pages:home", "relation"));
    EXPECT_EQ(category(graph, "rows")->count, 1u);
}

TEST(GraphBuilder, AnEdgeFromAnUnknownRecordIsDropped) {
    FakeSource source;

    source.page("home", "Home");
    source.link("old", "home", "link", "tasks"); // the task was purged
    const Graph graph = build(source);

    EXPECT_TRUE(graph.edges.empty());
    EXPECT_EQ(graph.totalNodes, 1u);
}

TEST(GraphBuilder, AProfilerBaseGetsTheGenericGraph) {
    FakeSource source;

    source.put("entities", "ada", R"({"name":"Ada Example"})");
    source.put("entities", "acme", R"({"name":"Acme Example"})");
    source.link("ada", "acme", "relation", "entities", "entities");
    const Graph graph = xnote::graph::GraphBuilder("profiler").build(source, "profiler", Query());

    EXPECT_EQ(graph.mode, "profiler");
    ASSERT_NE(find(graph, "entities:ada"), nullptr);
    EXPECT_EQ(find(graph, "entities:ada")->label, "\"Ada Example\"");
    EXPECT_TRUE(has_edge(graph, "entities:ada", "entities:acme", "relation"));
}

/* ------------------------------- query ------------------------------- */

TEST(GraphBuilder, AroundANodeKeepsTheNodesWithinTheDepth) {
    FakeSource source;

    chain(source);
    Query query;

    query.around = "pages:a";
    EXPECT_EQ(build(source, query).nodes.size(), 2u);
    query.depth = 2;
    query.depthGiven = true;
    EXPECT_EQ(build(source, query).nodes.size(), 3u);
    query.depth = 3;
    const Graph deep = build(source, query);

    EXPECT_EQ(deep.nodes.size(), 4u);
    EXPECT_EQ(deep.edges.size(), 3u);
    EXPECT_EQ(deep.totalNodes, 4u);
}

TEST(GraphBuilder, AroundTheMiddleGoesBothWays) {
    FakeSource source;

    chain(source);
    Query query;

    query.around = "pages:b";
    const Graph graph = build(source, query);

    EXPECT_NE(find(graph, "pages:a"), nullptr);
    EXPECT_NE(find(graph, "pages:c"), nullptr);
    EXPECT_EQ(find(graph, "pages:d"), nullptr);
}

TEST(GraphBuilder, AroundAnUnknownNodeOrOneOfAFilteredCategoryIsNotFound) {
    FakeSource source;

    chain(source);
    Query query;

    source.page("tagged", "T", "", R"(["x"])");
    query.around = "pages:nope";
    tests::tools::expectCode([&] {(void)build(source, query);}, Code::GraphNodeNotFound);
    query.around = "tag:x";
    query.categories = {"page"};
    tests::tools::expectCode([&] {(void)build(source, query);}, Code::GraphNodeNotFound);
}

TEST(GraphBuilder, AQueryOutOfRangeIsRefused) {
    FakeSource source;

    chain(source);
    Query depth;
    Query noAround;
    Query limit;
    Query category;
    Query open;

    depth.around = "pages:a";
    depth.depth = 4;
    noAround.depthGiven = true;
    limit.limit = 0;
    category.categories = {"nope"};
    open.open = {"page"};
    tests::tools::expectCode([&] {(void)build(source, depth);}, Code::GraphInvalidQuery);
    tests::tools::expectCode([&] {(void)build(source, noAround);}, Code::GraphInvalidQuery);
    tests::tools::expectCode([&] {(void)build(source, limit);}, Code::GraphInvalidQuery);
    tests::tools::expectCode([&] {(void)build(source, category);}, Code::GraphInvalidQuery);
    tests::tools::expectCode([&] {(void)build(source, open);}, Code::GraphInvalidQuery); // open needs the categories view
    limit.limit = xnote::graph::MAX_LIMIT + 1;
    tests::tools::expectCode([&] {(void)build(source, limit);}, Code::GraphInvalidQuery);
}

TEST(GraphBuilder, TheCategoryFilterLeavesTheOthersOut) {
    FakeSource source;

    source.page("a", "A", "Docs", R"(["t"])");
    source.page("b", "B");
    source.link("a", "b");
    Query query;

    query.categories = {"page", "tag"};
    const Graph graph = build(source, query);

    EXPECT_EQ(graph.nodes.size(), 3u); // the two pages and the tag
    EXPECT_EQ(find(graph, "section:Docs"), nullptr);
    EXPECT_EQ(category(graph, "section")->shown, 0u);
    EXPECT_EQ(category(graph, "section")->count, 1u); // the count stays the whole graph's
}

TEST(GraphBuilder, CategoriesOnlyShowsOneNodePerCategoryWithItsCount) {
    FakeSource source;

    source.page("a", "A", "Docs", R"(["x","y"])");
    source.page("b", "B", "Docs", R"(["x"])");
    source.link("a", "b");
    Query query;

    query.view = View::Categories;
    const Graph graph = build(source, query);

    ASSERT_NE(find(graph, "category:page"), nullptr);
    EXPECT_EQ(find(graph, "category:page")->count, 2u);
    EXPECT_EQ(find(graph, "category:tag")->count, 2u);
    EXPECT_EQ(find(graph, "category:section")->count, 1u);
    EXPECT_EQ(find(graph, "category:page")->kind, "category");
    EXPECT_TRUE(find(graph, "category:page")->refKind.empty());
    EXPECT_EQ(graph.nodes.size(), 3u);
    for (const xnote::graph::Edge& edge: graph.edges) // the link between two pages is inside a category: no self edge
        EXPECT_NE(edge.from, edge.to);
    ASSERT_TRUE(std::any_of(graph.edges.begin(), graph.edges.end(), [](const xnote::graph::Edge& edge) {return edge.from == "category:page" && edge.to == "category:tag" && edge.kind == "tag";}));
    EXPECT_EQ(std::find_if(graph.edges.begin(), graph.edges.end(), [](const xnote::graph::Edge& edge) {return edge.to == "category:tag";})->count, 3u);
    EXPECT_EQ(category(graph, "page")->shown, 0u); // folded
}

TEST(GraphBuilder, ACategoryOpensBackIntoItsNodes) {
    FakeSource source;

    source.page("a", "A", "", R"(["x"])");
    source.page("b", "B", "", R"(["x"])");
    source.link("a", "b");
    Query query;

    query.view = View::Categories;
    query.open = {"page"};
    const Graph graph = build(source, query);

    ASSERT_NE(find(graph, "pages:a"), nullptr);
    ASSERT_NE(find(graph, "pages:b"), nullptr);
    EXPECT_NE(find(graph, "category:tag"), nullptr);
    EXPECT_EQ(find(graph, "category:page"), nullptr);
    EXPECT_TRUE(has_edge(graph, "pages:a", "pages:b", "link"));
    EXPECT_TRUE(has_edge(graph, "pages:a", "category:tag", "tag"));
    EXPECT_EQ(category(graph, "page")->shown, 2u);
}

TEST(GraphBuilder, TheLimitKeepsTheMostLinkedNodesAndSaysSo) {
    FakeSource source;

    for (int i = 0; i < 30; ++i)
        source.page("p" + std::to_string(i), "P" + std::to_string(i));
    for (int i = 1; i < 30; ++i)
        source.link("p0", "p" + std::to_string(i)); // p0 is the hub
    Query query;

    query.limit = 5;
    const Graph graph = build(source, query);

    EXPECT_EQ(graph.nodes.size(), 5u);
    EXPECT_TRUE(graph.truncated);
    EXPECT_EQ(graph.totalNodes, 30u);
    EXPECT_EQ(graph.totalEdges, 29u);
    EXPECT_NE(find(graph, "pages:p0"), nullptr);
    EXPECT_EQ(graph.edges.size(), 4u); // only the edges between the nodes kept
    EXPECT_EQ(category(graph, "page")->count, 30u);
    EXPECT_EQ(category(graph, "page")->shown, 5u);
}

TEST(GraphBuilder, TheLimitKeepsTheNearestNodesAroundACentre) {
    FakeSource source;

    chain(source);
    Query query;

    source.page("far", "Far");
    source.link("d", "far");
    query.around = "pages:a";
    query.depth = 3;
    query.depthGiven = true;
    query.limit = 2;
    const Graph graph = build(source, query);

    EXPECT_EQ(graph.nodes.size(), 2u);
    EXPECT_NE(find(graph, "pages:a"), nullptr);
    EXPECT_NE(find(graph, "pages:b"), nullptr);
    EXPECT_TRUE(graph.truncated);
}

TEST(GraphBuilder, ADeletedPageIsMissingUntilItComesBack) {
    FakeSource source;

    source.page("home", "Home");
    source.link("home", "old"); // `old` is deleted: the source lists live records only
    const Graph graph = build(source);

    EXPECT_EQ(find(graph, "pages:old")->category, "missing");
    source.page("old", "Old");
    EXPECT_EQ(find(build(source), "pages:old")->category, "page");
}

/* ------------------------------- size and time ------------------------------- */

TEST(GraphBuilder, AThousandPagesAreBuiltQuicklyWhateverTheView) {
    FakeSource source;

    for (int i = 0; i < 1000; ++i)
        source.page("p" + std::to_string(i), "Page " + std::to_string(i), "Folder " + std::to_string(i % 10), "[\"tag" + std::to_string(i % 25) + "\"]", i % 7 == 0 ? "![m](media:m" + std::to_string(i % 20) + ")" : "text");
    for (int i = 0; i < 20; ++i)
        source.put("media", "m" + std::to_string(i), R"({"title":"M","type":"image"})");
    for (int i = 1; i < 1000; ++i)
        source.link("p" + std::to_string(i), "p" + std::to_string(i / 2));
    Query around;
    Query folded;
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    const Graph all = build(source);
    const std::chrono::steady_clock::time_point built = std::chrono::steady_clock::now();

    around.around = "pages:p500";
    around.depth = 2;
    around.depthGiven = true;
    folded.view = View::Categories;
    const Graph closeBy = build(source, around);
    const Graph categories = build(source, folded);
    const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();

    std::cout << "[graph] 1000 pages: whole " << std::chrono::duration_cast<std::chrono::milliseconds>(built - start).count() << " ms, three builds "
        << std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count() << " ms" << std::endl;
    EXPECT_EQ(all.totalNodes, all.nodes.size());
    EXPECT_GT(all.nodes.size(), 1000u);
    EXPECT_LT(closeBy.nodes.size(), all.nodes.size() / 4); // the page, its parent, and the members of its section and tag
    EXPECT_NE(find(closeBy, "pages:p500"), nullptr);
    EXPECT_LE(categories.nodes.size(), 8u);
    EXPECT_EQ(find(categories, "category:page")->count, 1000u);
    EXPECT_LT(std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count(), 3000);
}

TEST(GraphBuilder, TheLabelHelperEscapesWhatItQuotes) {
    EXPECT_EQ(xnote::graph::Label::quote("a\"b\\c\n"), R"("a\"b\\c\u000a")");
    EXPECT_EQ(xnote::graph::Label::of("not json", "fallback"), "\"fallback\"");
    EXPECT_EQ(xnote::graph::Label::of(R"({"name":{"en":"Blank","fr":"Vide"}})", "x"), R"({"en":"Blank","fr":"Vide"})");
    EXPECT_EQ(xnote::graph::Label::text(R"({"type":"image"})", "type"), "image");
    EXPECT_EQ(xnote::graph::Label::text(R"({"type":3})", "type"), "");
}
