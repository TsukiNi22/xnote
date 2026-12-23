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
##  @file Match.cpp

File Description:
##  Text and Match: the cases of web/tests/core/search.test.js and match.test.js, the c2dmp reference, Extract
\**************************************************************/

#define _C2DMP
#include <utils/utils.hpp>
#include "xnote/search/Extract.hpp"
#include "xnote/search/Match.hpp"
#include "xnote/search/Text.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <optional>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>

using xnote::search::Match;
using xnote::search::Text;
using xnote::search::Tier;

/* ------------------------------- helpers ------------------------------- */

namespace {

std::string tier(const std::string& query, const std::string& text)
{
    const std::optional<xnote::search::Score> score = Match::match(query, text);

    return score ? Match::tierName(score->tier) : std::string("none");
}

// The parts of `text` the ranges point to (ASCII and Latin-1 texts: UTF-16 offsets on the UTF-32 text)
std::vector<std::string> cut(const std::string& query, const std::string& text)
{
    const std::optional<xnote::search::Score> score = Match::match(query, text);
    const std::u32string wide = Text::toU32(text);
    std::vector<std::string> out;

    if (!score) return out;
    for (const xnote::search::Range& range: score->ranges)
        out.push_back(Text::toUtf8(std::u32string_view(wide).substr(range.start, range.end - range.start)));
    return out;
}

struct Row {
    int id;
    std::string title;
    std::string body;
    std::string tags;
};

// The order of match.test.js `filter`: best score first, stable
std::vector<int> ids(const std::vector<Row>& rows, const std::string& query, const bool title_only = false)
{
    std::vector<std::pair<double, int>> found;

    for (const Row& row: rows) {
        std::vector<xnote::search::FieldText> fields = {{"title", 1, row.title}};

        if (!title_only) {
            fields.push_back({"tags", 0.85, row.tags});
            fields.push_back({"body", 0.62, row.body});
        }
        const std::optional<xnote::search::Ranked> ranked = Match::rank(fields, query);

        if (ranked) found.push_back({ranked->score, row.id});
    }
    std::stable_sort(found.begin(), found.end(), [](const std::pair<double, int>& a, const std::pair<double, int>& b) {return a.first > b.first;});
    std::vector<int> out;
    for (const std::pair<double, int>& item: found)
        out.push_back(item.second);
    return out;
}

}

/* ------------------------------- search.test.js ------------------------------- */

TEST(SearchText, FoldAccentsAndLigatures) {
    EXPECT_EQ(Text::fold("Éléphant Œuvre Çà"), "elephant oeuvre ca");
    EXPECT_EQ(Text::fold("Éléphant_blanc.v2  (Œuvre)"), "elephant blanc v2 oeuvre");
    EXPECT_EQ(Text::fold("Straße Æsir"), "strasse aesir");
}

TEST(SearchText, Damerau) {
    EXPECT_EQ(Text::damerau(U"calibration", U"calibraiton", 2), 1u); // xstyle: ignore LU-DISTANCE (not a distance between two points of a vector type)
    EXPECT_EQ(Text::damerau(U"abc", U"wxyz", 1), 2u);
    EXPECT_EQ(Text::damerau(U"sensor", U"sensor", 2), 0u);
}

TEST(SearchText, Phonetic) {
    EXPECT_EQ(Text::phonetic("photographie"), Text::phonetic("fotografi"));
    EXPECT_EQ(Text::phonetic("bonjour"), Text::phonetic("bonjoure"));
    EXPECT_NE(Text::phonetic("maison"), Text::phonetic("montagne"));
}

TEST(SearchText, TokensAndLengths) {
    const std::vector<std::string> tokens = Text::tokens("Le relevé, du JOUR!");
    const std::string emoji = "a \xF0\x9F\x98\x80 b"; // a 😀 b

    EXPECT_EQ(tokens, (std::vector<std::string>{"le", "releve", "du", "jour"}));
    EXPECT_EQ(Text::utf16Length(emoji), 6u);
    EXPECT_EQ(Text::length(emoji), 5u);
    EXPECT_TRUE(Text::tokens(std::string(65, 'a')).empty()); // over 64 characters: not indexed
}

/* ------------------------------- match.test.js ------------------------------- */

TEST(SearchMatch, Normalisation) {
    EXPECT_EQ(tier("wifi", "Wi-Fi"), "exact");
    EXPECT_EQ(tier("wi fi", "WiFi"), "exact");
    EXPECT_EQ(tier("RELEVE", "relevé"), "exact");
}

TEST(SearchMatch, TiersAndScores) {
    const std::vector<std::string> texts = {"sensor", "sensor calibration", "buoy sensor", "multisensor", "senosr"};
    const std::vector<std::string> tiers = {"exact", "prefix", "word", "substring", "fuzzy"};
    double last = 2;

    for (std::size_t i = 0; i < texts.size(); ++i) {
        const std::optional<xnote::search::Score> score = Match::match("sensor", texts[i]);

        ASSERT_TRUE(score.has_value()) << texts[i];
        EXPECT_EQ(Match::tierName(score->tier), tiers[i]) << texts[i];
        EXPECT_LE(score->score, last) << texts[i];
        last = score->score;
    }
}

TEST(SearchMatch, TyposFoundAndRefused) {
    const std::vector<std::pair<std::string, std::string>> found = {{"calibraiton", "calibration"}, {"clibration", "calibration"}, {"sensr", "sensor"}, {"setings", "Settings"},
        {"pssword", "password"}, {"jurnal", "Journal"}, {"tak", "task"}, {"grpah", "Graph"}};
    const std::vector<std::pair<std::string, std::string>> refused = {{"abc", "xyz"}, {"task", "desk"}, {"vault", "salt"}, {"xyzzy", "sensor"}, {"calib", "calendar"},
        {"journal", "tribunal"}, {"settings", "strings"}, {"2024", "2042"}, {"ab", "ac"}};

    for (const auto &[query, text]: found)
        EXPECT_EQ(tier(query, text), "fuzzy") << query << " / " << text;
    for (const auto &[query, text]: refused)
        EXPECT_EQ(tier(query, text), "none") << query << " / " << text;
}

TEST(SearchMatch, RangesPointIntoTheText) {
    std::vector<std::string> parts = cut("cal sen", "Sensor calibration");

    EXPECT_EQ(cut("relev", "Le relevé du jour"), (std::vector<std::string>{"relev"}));
    EXPECT_EQ(cut("wifi", "Home Wi-Fi key"), (std::vector<std::string>{"Wi-Fi"}));
    std::sort(parts.begin(), parts.end());
    EXPECT_EQ(parts, (std::vector<std::string>{"Sen", "cal"}));
    std::string joined;
    for (const std::string& part: cut("sensr", "The sensor"))
        joined += part;
    EXPECT_EQ(joined, "sensr");
}

TEST(SearchMatch, RangesInUtf16) {
    const std::optional<xnote::search::Score> score = Match::match("cafe", "\xF0\x9F\x98\x80 café"); // 😀 café: the emoji takes 2 units

    ASSERT_TRUE(score.has_value());
    ASSERT_EQ(score->ranges.size(), 1u);
    EXPECT_EQ(score->ranges[0].start, 3u);
    EXPECT_EQ(score->ranges[0].end, 7u);
}

TEST(SearchMatch, RankWeightsThresholdAnd) {
    const std::vector<Row> rows = {{1, "Notes", "the sensor log", ""}, {2, "Sensor calibration", "buoy", ""}, {3, "Bread", "", "sensor"}, {4, "Sensor cables", "darkroom", ""}};

    EXPECT_EQ(ids(rows, "sensor"), (std::vector<int>{4, 2, 3, 1}));
    EXPECT_EQ(ids(rows, "sensor darkroom"), (std::vector<int>{4}));
    EXPECT_TRUE(ids(rows, "zzz").empty());
    EXPECT_EQ(ids(rows, "sensor", true), (std::vector<int>{4, 2}));
    EXPECT_FALSE(Match::rank({{"body", 0.4, "senosr"}}, "sensor").has_value()); // a fuzzy hit in a light field is under the threshold
    EXPECT_EQ(ids({{0, "alpha one", "", ""}, {1, "alpha two", "", ""}}, "alpha"), (std::vector<int>{0, 1}));
}

/* ------------------------------- c2dmp ------------------------------- */

TEST(SearchMatch, C2dmpReference) {
    std::ifstream file(std::string(XNOTE_SOURCE_DIR) + "/web/tests/c2dmp-reference.json");
    std::stringstream text;
    std::size_t rows = 0;

    ASSERT_TRUE(file.is_open());
    text << file.rdbuf();
    const std::string json = text.str();
    // rows: ["a", "b", depth3, ...]: the libutils call gives the depth-3 value of the reference
    for (std::size_t at = json.find("[\""); at != std::string::npos; at = json.find("[\"", at + 1)) {
        const std::size_t a_end = json.find('"', at + 2);
        const std::size_t b_start = json.find('"', a_end + 1) + 1;
        const std::size_t b_end = json.find('"', b_start);
        const std::size_t number = json.find_first_of("-0123456789", b_end + 1);
        const std::string a = json.substr(at + 2, a_end - at - 2);
        const std::string b = json.substr(b_start, b_end - b_start);

        if (a.find('\\') != std::string::npos || b.find('\\') != std::string::npos) continue;
        EXPECT_NEAR(utils::algorithms::c2dmp::c2dmp<3>(a, b), std::stod(json.substr(number, 24)), 1e-4) << a << " / " << b;
        ++rows;
    }
    EXPECT_GT(rows, 5u);
}

/* ------------------------------- extract ------------------------------- */

TEST(SearchExtract, PageWithTranslations) {
    const std::vector<xnote::search::Doc> docs = xnote::search::Extract::rows("pages", "p1", R"({"title":"Tide table","body":"# Coast\nLow tide at noon","tags":["sea"],"lang":"en","tr":{"fr":{"title":"Table des marées"}}})", "");

    ASSERT_EQ(docs.size(), 2u);
    EXPECT_EQ(docs[0].lang, "en");
    EXPECT_EQ(docs[0].fields[0], "Tide table");
    EXPECT_EQ(docs[1].lang, "fr");
    EXPECT_EQ(docs[1].fields[0], "Table des marées");
    EXPECT_NE(docs[1].fields[5].find("Low tide"), std::string::npos); // untranslated members fall back to the source
    EXPECT_NE(docs[0].fields[3].find("Coast"), std::string::npos);
    EXPECT_EQ(xnote::search::Extract::tags("pages", R"({"tags":["sea"]})", ""), (std::vector<std::string>{"sea"}));
}

TEST(SearchExtract, NotIndexed) {
    EXPECT_FALSE(xnote::search::Extract::indexed("settings"));
    EXPECT_TRUE(xnote::search::Extract::rows("settings", "content", "{}", "").empty());
    EXPECT_TRUE(xnote::search::Extract::rows("pages", "p1", "not json", "").empty());
    EXPECT_TRUE(xnote::search::Extract::rows("rows", "r1", R"({"table":"t1","cells":{}})", "").empty()); // a row without its table
}

TEST(SearchExtract, RowWithItsTable) {
    const std::string table = R"({"name":{"en":"Plants"},"columns":[{"id":"c1","name":{"en":"Name"},"type":"text"},{"id":"c2","name":{"en":"Kind"},"type":"select"}]})";
    const std::vector<xnote::search::Doc> docs = xnote::search::Extract::rows("rows", "r1", R"({"table":"t1","cells":{"c1":"Basil","c2":"herb"}})", table);

    ASSERT_FALSE(docs.empty());
    EXPECT_EQ(docs[0].fields[0], "Basil");
    EXPECT_EQ(xnote::search::Extract::tags("rows", R"({"table":"t1","cells":{"c1":"Basil","c2":"herb"}})", table), (std::vector<std::string>{"herb"}));
}
