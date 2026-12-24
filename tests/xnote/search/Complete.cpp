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
##  @file Complete.cpp

File Description:
##  Completion, related items, classification, recents, merge and the cross-base search on an Open and a sealed base
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedTest.hpp"
#include "xnote/api/routes/CompleteRoutes.hpp"
#include "xnote/search/complete/Complete.hpp"
#include "xnote/search/complete/Recents.hpp"
#include "xnote/search/complete/Similar.hpp"
#include "xnote/api/routes/SearchRoutes.hpp"
#include "xnote/search/complete/Merge.hpp"
#include "xnote/core/base/BaseStore.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/server/ServerType.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/server/Router.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/api/ApiType.hpp"
#include "xnote/api/Api.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <functional>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using Method = xnote::server::Method;
using xnote::search::complete::Item;

/* ------------------------------- module ------------------------------- */

namespace {

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::vector<std::string> texts(const std::vector<Item>& items)
{
    std::vector<std::string> out;

    for (const Item& item: items)
        out.push_back(item.text);
    return out;
}

class CompleteTest: public ::testing::Test {
    protected:
        tests::storage::TempBase _temp;
        xnote::storage::Base _base{this->_temp.getFolder()};
        xnote::storage::Repository _repository{this->_base};
        xnote::storage::Author _me{"Ada example", false};
        xnote::storage::Author _other{"Bruno Example", false};
        xnote::storage::Author _ai{"Model example", true};

        void SetUp(void) override
        {
            this->_base.open();
            this->_repository.create("pages", R"({"title":"Sensor calibration","tags":["hardware","lab"],"body":"Calibrate the pressure sensor of the buoy with the barometer in the darkroom.","lang":"en"})", this->_me, "p1");
            this->_repository.create("pages", R"({"title":"Barometer drift","tags":["hardware"],"body":"The barometer of the buoy drifts; calibrate the pressure sensor again.","lang":"en"})", this->_other, "p2");
            this->_repository.create("pages", R"({"title":"Sourdough bread","tags":["cooking"],"body":"Flour, water, salt and sourdough starter. Knead then rest the dough.","lang":"en"})", this->_me, "p3");
            this->_repository.create("pages", R"({"title":"Rye bread","tags":["cooking"],"body":"Rye flour, water and sourdough starter, a long rest of the dough.","lang":"en"})", this->_ai, "p4");
            this->_repository.create("tasks", R"({"title":"Order sensor cables","tags":["hardware"],"note":"For the buoy.","priority":"high","lang":"en"})", this->_me, "t1");
            this->_repository.create("tasks", R"({"title":"Buy flour","tags":["cooking"],"priority":"low","lang":"en"})", this->_me, "t2");
            this->_repository.create("tasks", R"({"title":"Clean the lab","priority":"high","lang":"en"})", this->_me, "t3");
        };
};

}

TEST_F(CompleteTest, FieldsAndPaths) {
    EXPECT_EQ(xnote::search::complete::Complete::field(""), xnote::search::complete::Field::Word);
    EXPECT_EQ(xnote::search::complete::Complete::field("value"), xnote::search::complete::Field::Value);
    EXPECT_FALSE(xnote::search::complete::Complete::field("other").has_value());
    EXPECT_EQ(xnote::search::complete::Complete::path("cells.c2"), (std::vector<std::string>{"cells", "c2"}));
    EXPECT_TRUE(xnote::search::complete::Complete::path("a.b.c.d.e").empty());
    EXPECT_TRUE(xnote::search::complete::Complete::path("a..b").empty());
    EXPECT_TRUE(xnote::search::complete::Complete::path("a\"b").empty());
    EXPECT_TRUE(xnote::search::complete::Complete::path("").empty());
}

TEST_F(CompleteTest, WordsByFrequency) {
    const std::vector<Item> words = xnote::search::complete::Complete(this->_base).words("the bar", 5);

    ASSERT_FALSE(words.empty());
    EXPECT_EQ(words.front().text, "barometer");
    EXPECT_EQ(words.front().ranges.front().end, 3u);
    EXPECT_GE(*words.front().count, 2u);
    EXPECT_TRUE(xnote::search::complete::Complete(this->_base).words("", 5).empty());
}

TEST_F(CompleteTest, TitlesOfRecords) {
    const std::vector<Item> titles = xnote::search::complete::Complete(this->_base).titles("sens", {}, 5);

    ASSERT_FALSE(titles.empty());
    EXPECT_EQ(titles.front().text, "Sensor calibration");
    EXPECT_EQ(titles.front().kind, "pages");
    EXPECT_EQ(titles.front().id, "p1");
    EXPECT_TRUE(titles.front().tier.has_value());
    EXPECT_FALSE(titles.front().count.has_value());
    const std::vector<Item> tasks = xnote::search::complete::Complete(this->_base).titles("sens", {"tasks"}, 5);

    ASSERT_EQ(tasks.size(), 1u);
    EXPECT_EQ(tasks.front().id, "t1");
}

TEST_F(CompleteTest, TagsByRecords) {
    const std::vector<Item> all = xnote::search::complete::Complete(this->_base).tags("", 10);

    ASSERT_GE(all.size(), 3u);
    EXPECT_EQ(all[0].text, "cooking"); // same count: by text
    EXPECT_EQ(all[1].text, "hardware");
    EXPECT_EQ(*all[1].count, 3u);
    EXPECT_EQ(all[2].text, "lab");
    const std::vector<Item> co = xnote::search::complete::Complete(this->_base).tags("CO", 10);

    ASSERT_EQ(co.size(), 1u);
    EXPECT_EQ(co[0].text, "cooking");
    EXPECT_EQ(co[0].ranges.front().end, 2u);
    EXPECT_TRUE(xnote::search::complete::Complete(this->_base).tags("zzz", 10).empty());
}

TEST_F(CompleteTest, PeopleWithoutTheAi) {
    const std::vector<std::string> people = texts(xnote::search::complete::Complete(this->_base).people("", 10));

    EXPECT_EQ(people, (std::vector<std::string>{"Ada example", "Bruno Example"}));
    EXPECT_EQ(texts(xnote::search::complete::Complete(this->_base).people("bru", 10)), (std::vector<std::string>{"Bruno Example"}));
}

TEST_F(CompleteTest, SectionsAndValues) {
    const std::vector<Item> sections = xnote::search::complete::Complete(this->_base).sections("", 10);

    ASSERT_EQ(sections.size(), 2u);
    EXPECT_EQ(sections[0].text, "pages");
    EXPECT_EQ(*sections[0].count, 4u);
    EXPECT_EQ(texts(xnote::search::complete::Complete(this->_base).sections("ta", 10)), (std::vector<std::string>{"tasks"}));
    xnote::search::complete::ValueQuery priority = {"tasks", "", {"priority"}};
    const std::vector<Item> values = xnote::search::complete::Complete(this->_base).values(priority, "", 10);

    ASSERT_EQ(values.size(), 2u);
    EXPECT_EQ(values[0].text, "high");
    EXPECT_EQ(*values[0].count, 2u);
    EXPECT_EQ(texts(xnote::search::complete::Complete(this->_base).values(priority, "lo", 10)), (std::vector<std::string>{"low"}));
    xnote::search::complete::ValueQuery tags = {"pages", "", {"tags"}};

    EXPECT_EQ(texts(xnote::search::complete::Complete(this->_base).values(tags, "", 1)), (std::vector<std::string>{"cooking"})); // an array counts each text; ties by text
}

TEST_F(CompleteTest, RelatedRecords) {
    const xnote::search::complete::RelatedList related = xnote::search::complete::Similar(this->_base).related("pages", "p1", "en", 5);

    ASSERT_FALSE(related.results.empty());
    EXPECT_EQ(related.results.front().id, "p2");
    EXPECT_EQ(related.results.front().title, "Barometer drift");
    EXPECT_GT(related.results.front().score, 0.5);
    EXPECT_FALSE(related.results.front().shared.empty());
    for (const xnote::search::complete::Related& one: related.results)
        EXPECT_NE(one.id, "p1");
    EXPECT_FALSE(related.terms.empty());
    EXPECT_THROW((void)xnote::search::complete::Similar(this->_base).related("pages", "nope", "en", 5), utils::exception::IException);
}

TEST_F(CompleteTest, ClassifyANewText) {
    const xnote::search::complete::Classified bread = xnote::search::complete::Similar(this->_base).classify("Spelt bread", "Spelt flour, water, sourdough starter and a long rest of the dough.");

    EXPECT_EQ(bread.section, "pages");
    EXPECT_GT(bread.confidence, 0.5);
    EXPECT_GT(bread.known, 3u);
    ASSERT_FALSE(bread.tags.empty());
    EXPECT_EQ(bread.tags.front().name, "cooking");
    const xnote::search::complete::Classified unknown = xnote::search::complete::Similar(this->_base).classify("", "qwxz vbnm plkj");

    EXPECT_TRUE(unknown.section.empty());
    EXPECT_EQ(unknown.known, 0u);
}

TEST(CompleteRecents, CheckedKeptAndForgotten) {
    xnote::search::complete::Recents recents;

    EXPECT_EQ(xnote::search::complete::Recents::check({"pages:p1", "pages:p2", "pages:p1"}), (std::vector<std::string>{"pages:p1", "pages:p2"}));
    EXPECT_THROW((void)xnote::search::complete::Recents::check(std::vector<std::string>(9, "x")), utils::exception::IException);
    EXPECT_THROW((void)xnote::search::complete::Recents::check({""}), utils::exception::IException);
    EXPECT_THROW((void)xnote::search::complete::Recents::check({std::string(161, 'a')}), utils::exception::IException);
    EXPECT_THROW((void)xnote::search::complete::Recents::check({"a\nb"}), utils::exception::IException);
    recents.put("main", 1, {"pages:p1"});
    EXPECT_EQ(recents.get("main", 1), (std::vector<std::string>{"pages:p1"}));
    EXPECT_TRUE(recents.get("main", 2).empty()); // the base opened again
    recents.forget("main");
    EXPECT_TRUE(recents.get("main", 1).empty());
    recents.put("main", 1, {"pages:p1"});
    recents.clear();
    EXPECT_TRUE(recents.get("main", 1).empty());
}

TEST(CompleteMerge, TierThenScoreThenBase) {
    const std::function<xnote::search::Result(const std::string&, const xnote::search::Tier, const double)> result = [](const std::string& id, const xnote::search::Tier tier, const double score) {
        xnote::search::Result out;

        out.id = id;
        out.tier = tier;
        out.score = score;
        out.bm25 = -100; // never compared across bases
        return out;
    };
    std::vector<xnote::search::complete::BaseAnswer> answers(2);

    answers[0].base = "a";
    answers[0].results = {result("a1", xnote::search::Tier::Word, 0.9), result("a2", xnote::search::Tier::Fuzzy, 0.5)};
    answers[1].base = "b";
    answers[1].results = {result("b1", xnote::search::Tier::Exact, 0.4), result("b2", xnote::search::Tier::Word, 0.9)};
    const std::vector<xnote::search::complete::Merged> merged = xnote::search::complete::Merge::results(answers, 3);

    ASSERT_EQ(merged.size(), 3u);
    EXPECT_EQ(merged[0].result.id, "b1");
    EXPECT_EQ(merged[1].result.id, "a1"); // same tier and score: the first base first
    EXPECT_EQ(merged[1].base, "a");
    EXPECT_EQ(merged[2].result.id, "b2");
}

/* ------------------------------- routes ------------------------------- */

namespace {

// The base `main` of the test: Open (false) or sealed (true); `other` is an Open base, `vault` a sealed one, `shut` a locked one
class CompleteRoutesTest: public ::testing::TestWithParam<bool> {
    protected:
        std::unique_ptr<tests::storage::TempBase> _temp;
        std::unique_ptr<tests::storage::TempBase> _otherTemp;
        std::unique_ptr<tests::storage::TempBase> _vaultTemp;
        std::unique_ptr<xnote::storage::BaseWorker> _worker;
        std::unique_ptr<xnote::storage::BaseWorker> _otherWorker;
        std::unique_ptr<xnote::storage::BaseWorker> _vaultWorker;
        std::unique_ptr<xnote::core::BaseStore> _store;
        std::unique_ptr<xnote::core::BaseStore> _otherStore;
        std::unique_ptr<xnote::core::BaseStore> _vaultStore;
        xnote::server::Router _router;
        xnote::api::Api _api;
        std::unique_ptr<xnote::api::CompleteRoutes> _complete;
        xnote::storage::Author _me = {"Ada example", false};

        void SetUp(void) override
        {
            xnote::api::BaseInfo info;
            xnote::api::BaseInfo other;
            xnote::api::BaseInfo vault;
            xnote::api::BaseInfo shut;

            this->_temp = std::make_unique<tests::storage::TempBase>(true);
            this->_otherTemp = std::make_unique<tests::storage::TempBase>(true);
            this->_vaultTemp = std::make_unique<tests::storage::TempBase>(true);
            if (GetParam()) {
                this->_worker = xnote::storage::BaseWorker::createSealed(this->_temp->getFolder(), tests::sealed::spec(), tests::sealed::secret(tests::sealed::REAL), nullptr);
                info.kind = "sealed";
                info.level = 1;
            } else {
                xnote::storage::Base::create(this->_temp->getFolder(), xnote::storage::Mode::Notebook, "Notes example");
                this->_worker = std::make_unique<xnote::storage::BaseWorker>(this->_temp->getFolder());
            }
            xnote::storage::Base::create(this->_otherTemp->getFolder(), xnote::storage::Mode::Notebook, "Other example");
            this->_otherWorker = std::make_unique<xnote::storage::BaseWorker>(this->_otherTemp->getFolder());
            this->_vaultWorker = xnote::storage::BaseWorker::createSealed(this->_vaultTemp->getFolder(), tests::sealed::spec(), tests::sealed::secret(tests::sealed::REAL), nullptr);
            this->_store = std::make_unique<xnote::core::BaseStore>(*this->_worker);
            this->_otherStore = std::make_unique<xnote::core::BaseStore>(*this->_otherWorker);
            this->_vaultStore = std::make_unique<xnote::core::BaseStore>(*this->_vaultWorker);
            info.id = "main";
            info.name = "Notes example";
            info.mode = "notebook";
            other.id = "other";
            other.name = "Other example";
            other.mode = "notebook";
            vault.id = "vault";
            vault.alias = "Heron";
            vault.name = "Vault example";
            vault.mode = "notebook";
            vault.kind = "sealed";
            vault.level = 1;
            shut = vault;
            shut.id = "shut";
            shut.alias = "Otter";
            shut.name = "Shut example";
            shut.locked = true;
            this->_complete = std::make_unique<xnote::api::CompleteRoutes>(this->_api);
            this->_api.install(this->_router);
            this->_complete->install(this->_router);
            this->_api.addBase(info, *this->_store);
            this->_api.addBase(other, *this->_otherStore);
            this->_api.addBase(vault, *this->_vaultStore);
            this->_api.addBase(shut, *this->_vaultStore); // locked: never asked
            this->page(*this->_store, "p1", "Sensor calibration", "Calibrate the pressure sensor of the buoy.", "hardware");
            this->page(*this->_store, "p2", "Barometer drift", "The pressure sensor of the buoy drifts.", "hardware");
            this->page(*this->_otherStore, "o1", "Sensor cables", "Spare cables of the sensor.", "shop");
            this->page(*this->_vaultStore, "v1", "Sensor of the vault", "A secret sensor.", "secret");
        }

        void TearDown(void) override
        {
            this->_complete.reset();
            this->_store.reset();
            this->_otherStore.reset();
            this->_vaultStore.reset();
            this->_worker.reset();
            this->_otherWorker.reset();
            this->_vaultWorker.reset();
        }

        xnote::server::Response call(const Method method, const std::string& target, const std::string& body = "")
        {
            xnote::server::Request request;
            const std::size_t mark = target.find('?');

            request.method = method;
            request.path = "/api/v1" + target.substr(0, mark);
            if (mark != std::string::npos) {
                std::size_t from = mark + 1;

                while (from < target.size()) {
                    std::size_t to = target.find('&', from);
                    const std::string pair = target.substr(from, to == std::string::npos ? std::string::npos : to - from);
                    const std::size_t eq = pair.find('=');

                    request.query[pair.substr(0, eq)] = eq == std::string::npos ? "" : pair.substr(eq + 1);
                    if (to == std::string::npos) break;
                    from = to + 1;
                }
            }
            request.body = body;
            return this->_router.dispatch(request);
        }

        void page(xnote::core::BaseStore& store, const std::string& id, const std::string& title, const std::string& body, const std::string& tag) {(void)store.create("pages", id, "{\"title\":\"" + title + "\",\"body\":\"" + body + "\",\"tags\":[\"" + tag + "\"],\"lang\":\"en\"}", this->_me);};
};

}

INSTANTIATE_TEST_SUITE_P(Bases, CompleteRoutesTest, ::testing::Bool(), [](const ::testing::TestParamInfo<bool>& info) {return info.param ? std::string("Sealed") : std::string("Open");});

TEST_P(CompleteRoutesTest, TheCompletion) {
    const xnote::server::Response words = this->call(Method::Get, "/b/main/complete?q=cal");

    ASSERT_EQ(words.status, 200) << words.body;
    EXPECT_TRUE(has(words.body, "\"field\":\"word\",\"q\":\"cal\",\"items\":[{"));
    EXPECT_TRUE(has(words.body, "{\"text\":\"calibrate\",\"count\":1,\"ranges\":[[0,3]],\"kind\":null,\"id\":null,\"tier\":null}"));
    const xnote::server::Response titles = this->call(Method::Get, "/b/main/complete?q=bar&field=title");

    ASSERT_EQ(titles.status, 200) << titles.body;
    EXPECT_TRUE(has(titles.body, "{\"text\":\"Barometer drift\",\"count\":null,\"ranges\":[[0,3]],\"kind\":\"pages\",\"id\":\"p2\",\"tier\":\"prefix\"}"));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/complete?field=tag").body, "{\"text\":\"hardware\",\"count\":2"));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/complete?field=person&q=ada").body, "\"text\":\"Ada example\""));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/complete?field=section").body, "{\"text\":\"pages\",\"count\":2"));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/complete?field=value&kinds=pages&prop=tags").body, "{\"text\":\"hardware\",\"count\":2"));
    EXPECT_EQ(this->call(Method::Get, "/b/main/complete?field=nope").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/complete?field=value&prop=tags").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/complete?field=value&kinds=pages").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/complete?field=value&kinds=rows&prop=cells.c1").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/complete?field=value&kinds=pages&prop=tags&table=t1").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/b/main/complete?limit=x").status, 400);
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/complete?q=" + std::string(300, 'a')).body, "search.invalid_query"));
    EXPECT_EQ(this->call(Method::Get, "/b/nope/complete?q=a").status, 404);
}

TEST_P(CompleteRoutesTest, NoValueOfAVaultEntry) {
    xnote::api::BaseInfo safe;

    safe.id = "safe";
    safe.name = "Accounts example";
    safe.mode = "vault";
    this->_api.addBase(safe, *this->_otherStore);
    (void)this->_otherStore->create("entries", "mail", "{\"type\":\"account\",\"title\":\"Example mail\",\"notes\":\"hidden-note\",\"noteHidden\":true,\"totp\":{\"secret\":\"GEZDGNBVGY3TQOJQ\"}}", this->_me);
    for (const std::string prop: {"totp.secret", "notes", "title"}) {
        const xnote::server::Response response = this->call(Method::Get, "/b/safe/complete?field=value&kinds=entries&prop=" + prop);

        EXPECT_EQ(response.status, 400) << prop;
        EXPECT_FALSE(has(response.body, "GEZDGNBVGY3TQOJQ")) << response.body;
        EXPECT_FALSE(has(response.body, "hidden-note")) << response.body;
    }
}

TEST_P(CompleteRoutesTest, RelatedAndClassify) {
    const xnote::server::Response related = this->call(Method::Get, "/b/main/search/related?kind=pages&id=p1");

    ASSERT_EQ(related.status, 200) << related.body;
    EXPECT_TRUE(has(related.body, "\"results\":[{\"kind\":\"pages\",\"id\":\"p2\""));
    EXPECT_TRUE(has(related.body, "\"title\":\"Barometer drift\""));
    EXPECT_EQ(this->call(Method::Get, "/b/main/search/related?kind=pages&id=nope").status, 404);
    EXPECT_EQ(this->call(Method::Get, "/b/main/search/related?kind=pages").status, 400);
    const xnote::server::Response classified = this->call(Method::Post, "/b/main/search/classify", R"({"title":"Buoy","text":"the pressure sensor of the buoy"})");

    ASSERT_EQ(classified.status, 200) << classified.body;
    EXPECT_TRUE(has(classified.body, "\"section\":\"pages\""));
    EXPECT_TRUE(has(classified.body, "\"tags\":[{\"tag\":\"hardware\""));
    EXPECT_TRUE(has(this->call(Method::Post, "/b/main/search/classify", R"({"text":"qwxz"})").body, "\"section\":null"));
    EXPECT_EQ(this->call(Method::Post, "/b/main/search/classify", R"({"title":"x"})").status, 400);
    EXPECT_EQ(this->call(Method::Post, "/b/main/search/classify", "{\"text\":\"" + std::string(70000, 'a') + "\"}").status, 413);
}

TEST_P(CompleteRoutesTest, TheRecents) {
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/palette/recents").body, "\"items\":[]"));
    const xnote::server::Response put = this->call(Method::Put, "/b/main/palette/recents", R"({"items":["pages:p1","view:notebook/calendar","pages:p1"]})");

    ASSERT_EQ(put.status, 200) << put.body;
    EXPECT_TRUE(has(put.body, "\"items\":[\"pages:p1\",\"view:notebook/calendar\"]"));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/palette/recents").body, "\"items\":[\"pages:p1\",\"view:notebook/calendar\"]"));
    EXPECT_TRUE(has(this->call(Method::Get, "/b/other/palette/recents").body, "\"items\":[]"));
    EXPECT_EQ(this->call(Method::Put, "/b/main/palette/recents", R"({"items":"x"})").status, 400);
    EXPECT_EQ(this->call(Method::Put, "/b/main/palette/recents", R"({"items":[1]})").status, 400);
    EXPECT_EQ(this->call(Method::Put, "/b/main/palette/recents", R"({"items":["1","2","3","4","5","6","7","8","9"]})").status, 400);
    this->_complete->forget("main");
    EXPECT_TRUE(has(this->call(Method::Get, "/b/main/palette/recents").body, "\"items\":[]"));
    EXPECT_EQ(this->call(Method::Get, "/b/main/palette").status, 400); // a reserved name for the record routes
}

TEST_P(CompleteRoutesTest, TheCrossBaseSearch) {
    const xnote::server::Response all = this->call(Method::Get, "/search?from=main&q=sensor");

    ASSERT_EQ(all.status, 200) << all.body;
    EXPECT_TRUE(has(all.body, "{\"base\":\"main\",\"kind\":\"pages\",\"id\":\"p1\""));
    EXPECT_TRUE(has(all.body, "{\"base\":\"other\",\"kind\":\"pages\",\"id\":\"o1\""));
    EXPECT_TRUE(has(all.body, "\"bases\":[{\"base\":\"main\","));
    EXPECT_TRUE(has(all.body, "\"rev\":null"));
    if (GetParam()) { // a sensitive base sees every unlocked base, and names a locked one by its alias
        EXPECT_TRUE(has(all.body, "{\"base\":\"vault\",\"kind\":\"pages\",\"id\":\"v1\""));
        EXPECT_TRUE(has(all.body, "\"skipped\":[{\"base\":\"shut\",\"alias\":\"Otter\",\"reason\":\"locked\"}]"));
        EXPECT_FALSE(has(all.body, "Shut example"));
    } else { // an Open base never sees a sensitive one, not even locked
        EXPECT_FALSE(has(all.body, "vault"));
        EXPECT_FALSE(has(all.body, "\"v1\""));
        EXPECT_FALSE(has(all.body, "Otter"));
        EXPECT_TRUE(has(all.body, "\"skipped\":[]"));
    }
    EXPECT_EQ(this->call(Method::Get, "/search?q=sensor").status, 400);
    EXPECT_EQ(this->call(Method::Get, "/search?from=nope&q=sensor").status, 404);
    EXPECT_EQ(this->call(Method::Get, "/search?from=shut&q=sensor").status, 423);
    EXPECT_EQ(this->call(Method::Get, "/search?from=main&q=" + std::string(300, 'a')).status, 400);
    EXPECT_TRUE(has(this->call(Method::Get, "/search?from=main&q=sensor&limit=1").body, "\"results\":[{\"base\":"));
}
