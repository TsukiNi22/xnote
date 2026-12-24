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
##  @file Parsers.cpp

File Description:
##  The answer of each search service turned into results
\**************************************************************/

#include "xnote/net/search/Search.hpp"
#include "xnote/net/Json.hpp"      // xnote::net::Json
#include "xnote/net/Url.hpp"       // xnote::net::encode
#include <array>                   // std::array

using xnote::net::Json;
namespace search = xnote::net::search;
using Results = std::vector<search::Result>;

namespace {
constexpr std::size_t RESULTS_MAX = 40;

void add(Results& results, search::Result result)
{
    if (!result.url.empty() && results.size() < RESULTS_MAX) results.push_back(std::move(result));
}

void web_results(Results& results, const Json& json)
{
    for (yyjson_val* hit: Json::items(Json::member(json.root(), "results"))) {
        const std::string url = Json::text(hit, "url");

        // the instance is not trusted with other schemes
        if (url.starts_with("https://") || url.starts_with("http://"))
            add(results, {search::plainText(Json::text(hit, "title")), url, search::plainText(Json::text(hit, "content")), Json::text(hit, "publishedDate").substr(0, 10), "SearXNG"});
    }
}

void word_results(Results& results, const Json& json, const std::string_view query)
{
    for (const char* language: {"en", "fr", "de", "es", "it"}) {
        for (yyjson_val* entry: Json::items(Json::member(json.root(), language))) {
            search::Result result{std::string(query) + " (" + language + ")", "https://en.wiktionary.org/wiki/" + xnote::net::encode(query)};

            result.source = "Wiktionary";
            result.kind = Json::text(entry, "partOfSpeech");
            for (yyjson_val* definition: Json::items(Json::member(entry, "definitions"))) {
                const std::string text = search::plainText(Json::text(definition, "definition"));

                if (!text.empty()) result.paragraphs.push_back(text);
            }
            if (result.paragraphs.empty()) continue;
            result.snippet = result.paragraphs.front();
            add(results, std::move(result));
        }
    }
}

void knowledge_results(Results& results, const Json& json)
{
    for (yyjson_val* page: Json::items(Json::member(json.root(), "pages"))) {
        search::Result result{Json::text(page, "title"), "https://en.wikipedia.org/wiki/" + xnote::net::encode(Json::text(page, "key"))};

        result.snippet = search::plainText(Json::text(page, "excerpt"));
        result.kind = Json::text(page, "description");
        result.source = "Wikipedia";
        add(results, std::move(result));
    }
}

void image_results(Results& results, const Json& json)
{
    for (yyjson_val* image: Json::items(Json::member(json.root(), "results"))) {
        const std::string license = Json::text(image, "license");
        search::Result result{Json::text(image, "title"), Json::text(image, "foreign_landing_url")};

        // open licenses only
        if (license != "cc0" && license != "pdm" && license != "by" && license != "by-sa") continue;
        result.license = license == "cc0" ? "CC0" : license == "pdm" ? "Public domain" : license == "by" ? "CC BY" : "CC BY-SA";
        result.author = Json::text(image, "creator");
        result.source = "Openverse";
        result.snippet = result.title;
        result.size = Json::text(image, "filesize");
        add(results, std::move(result));
    }
}

void place_results(Results& results, const Json& json)
{
    for (yyjson_val* place: Json::items(json.root())) {
        const std::string name = Json::text(place, "display_name");
        search::Result result{name.substr(0, name.find(',')), "https://www.openstreetmap.org/" + Json::text(place, "osm_type") + "/" + Json::text(place, "osm_id")};

        result.snippet = name;
        result.kind = Json::text(place, "type");
        result.latitude = Json::text(place, "lat");
        result.longitude = Json::text(place, "lon");
        result.source = "Nominatim";
        add(results, std::move(result));
    }
}

// Rows of [timestamp, original, statuscode, length], the first one is the header
void archive_results(Results& results, const Json& json)
{
    const std::vector<yyjson_val*> lines = Json::items(json.root());

    for (std::size_t i = 1; i < lines.size(); ++i) {
        const std::vector<yyjson_val*> cells = Json::items(lines[i]);
        std::array<std::string, 4> cell;

        for (std::size_t j = 0; j < cells.size() && j < cell.size(); ++j)
            if (yyjson_is_str(cells[j])) cell[j] = yyjson_get_str(cells[j]);
        if (cell[0].size() < 8) continue;
        const std::string date = cell[0].substr(0, 4) + "-" + cell[0].substr(4, 2) + "-" + cell[0].substr(6, 2);
        search::Result result{cell[1] + " - " + date, "https://web.archive.org/web/" + cell[0] + "/" + cell[1]};

        result.date = date;
        result.status = cell[2];
        result.size = cell[3];
        result.snippet = cell[1] + " (" + date + ")";
        result.source = "Wayback Machine";
        add(results, std::move(result));
    }
}
} // namespace

std::string search::plainText(const std::string_view html)
{
    static constexpr std::array<std::pair<std::string_view, char>, 6> ENTITIES = {{
        {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&#39;", '\''}, {"&nbsp;", ' '}
    }};
    std::string out;
    bool tag = false;

    for (std::size_t i = 0; i < html.size(); ++i) {
        if (tag || html[i] == '<') {
            tag = html[i] != '>';
            continue;
        }
        char c = html[i];

        for (const std::pair<std::string_view, char>& entity: ENTITIES)
            if (html.substr(i).starts_with(entity.first)) {
                c = entity.second;
                i += entity.first.size() - 1;
                break;
            }
        out.push_back(c);
    }
    return out;
}

std::vector<search::Result> search::resultsOf(const search::Tab tab, const std::string_view body, const std::string_view query)
{
    const Json json(body);
    Results results;

    if (json.root() == nullptr) return results;
    if (tab == search::Tab::Web) web_results(results, json);
    else if (tab == search::Tab::Words) word_results(results, json, query);
    else if (tab == search::Tab::Knowledge) knowledge_results(results, json);
    else if (tab == search::Tab::Images) image_results(results, json);
    else if (tab == search::Tab::Places) place_results(results, json);
    else archive_results(results, json);
    return results;
}
