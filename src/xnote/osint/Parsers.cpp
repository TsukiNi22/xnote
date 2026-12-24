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
##  The answer of each service turned into rows
\**************************************************************/

#include "xnote/osint/Lookups.hpp"
#include "xnote/net/Json.hpp"      // xnote::net::Json
#include "xnote/net/Url.hpp"       // xnote::net::encode
#include <algorithm>               // std::find
#include <cctype>                  // std::isdigit
#include <set>                     // std::set

using xnote::net::Json;
using Rows = std::vector<xnote::osint::Row>;

namespace {
constexpr std::size_t ROWS_MAX = 100;

struct Prefix {
    std::string_view code;
    std::string_view country;
};

// ITU calling codes, the longest first
constexpr Prefix PREFIXES[] = {
    {"+351", "Portugal"}, {"+352", "Luxembourg"}, {"+353", "Ireland"}, {"+354", "Iceland"}, {"+358", "Finland"}, {"+377", "Monaco"},
    {"+380", "Ukraine"}, {"+420", "Czechia"}, {"+421", "Slovakia"}, {"+212", "Morocco"}, {"+213", "Algeria"}, {"+216", "Tunisia"},
    {"+221", "Senegal"}, {"+225", "Ivory Coast"}, {"+262", "Reunion / Mayotte"}, {"+590", "Guadeloupe"}, {"+594", "French Guiana"},
    {"+596", "Martinique"}, {"+687", "New Caledonia"}, {"+689", "French Polynesia"}, {"+852", "Hong Kong"}, {"+971", "United Arab Emirates"},
    {"+972", "Israel"}, {"+20", "Egypt"}, {"+27", "South Africa"}, {"+30", "Greece"}, {"+31", "Netherlands"}, {"+32", "Belgium"},
    {"+33", "France"}, {"+34", "Spain"}, {"+36", "Hungary"}, {"+39", "Italy"}, {"+40", "Romania"}, {"+41", "Switzerland"},
    {"+43", "Austria"}, {"+44", "United Kingdom"}, {"+45", "Denmark"}, {"+46", "Sweden"}, {"+47", "Norway"}, {"+48", "Poland"},
    {"+49", "Germany"}, {"+52", "Mexico"}, {"+54", "Argentina"}, {"+55", "Brazil"}, {"+61", "Australia"}, {"+81", "Japan"},
    {"+82", "South Korea"}, {"+86", "China"}, {"+90", "Turkey"}, {"+91", "India"}, {"+1", "United States / Canada (NANP)"}, {"+7", "Russia / Kazakhstan"}
};

void add(Rows& rows, const std::string& kind, const std::string& value, const std::string& name = "", const std::string& url = "", const std::string& note = "")
{
    if (!value.empty() && rows.size() < ROWS_MAX) rows.push_back({kind, value, name, url, note});
}

// DNS over HTTPS: the type of a record by its number
void dns_rows(Rows& rows, const Json& json)
{
    for (yyjson_val* record: Json::items(Json::member(json.root(), "Answer"))) {
        const std::string type = Json::text(record, "type");
        std::string data = Json::text(record, "data");

        if (!data.empty() && data.back() == '.') data.pop_back();
        if (type == "1" || type == "28") add(rows, "ip", (type == "1" ? "A " : "AAAA ") + data, data);
        else if (type == "15") add(rows, "mx", "MX " + data, data.substr(data.rfind(' ') + 1));
        else if (type == "2") add(rows, "nameserver", data);
        else if (type == "16") add(rows, "txt", "TXT " + data);
        else if (type == "12") add(rows, "hostname", data);
    }
}

void rdap_rows(Rows& rows, const Json& json)
{
    yyjson_val* root = json.root();

    if (!Json::text(root, "startAddress").empty()) add(rows, "network", Json::text(root, "name") + " (" + Json::text(root, "startAddress") + " - " + Json::text(root, "endAddress") + ")");
    add(rows, "country", Json::text(root, "country"));
    for (yyjson_val* event: Json::items(Json::member(root, "events")))
        if (Json::text(event, "eventAction") == "registration") add(rows, "created", Json::text(event, "eventDate").substr(0, 10));
    for (yyjson_val* server: Json::items(Json::member(root, "nameservers")))
        add(rows, "nameserver", Json::text(server, "ldhName"));
    for (yyjson_val* entity: Json::items(Json::member(root, "entities"))) {
        const std::vector<yyjson_val*> card = Json::items(Json::member(entity, "vcardArray"));
        const std::vector<yyjson_val*> roles = Json::items(Json::member(entity, "roles"));
        const bool registrar = std::any_of(roles.begin(), roles.end(), [](yyjson_val* role) -> bool { return yyjson_equals_str(role, "registrar"); });

        if (!registrar || card.size() < 2) continue;
        for (yyjson_val* field: Json::items(card[1])) {
            const std::vector<yyjson_val*> parts = Json::items(field);

            if (parts.size() > 3 && yyjson_equals_str(parts[0], "fn") && yyjson_is_str(parts[3])) add(rows, "registrar", yyjson_get_str(parts[3]));
        }
    }
}

void crtsh_rows(Rows& rows, const Json& json)
{
    std::set<std::string> seen;

    for (yyjson_val* certificate: Json::items(json.root())) {
        const std::string names = Json::text(certificate, "name_value");
        std::size_t start = 0;

        while (start < names.size()) {
            std::size_t end = names.find('\n', start);

            if (end == std::string::npos) end = names.size();
            std::string name = names.substr(start, end - start);

            start = end + 1;
            if (name.starts_with("*.")) name.erase(0, 2);
            if (seen.insert(name).second) add(rows, "subdomain", name, name, "", Json::text(certificate, "not_before").substr(0, 10));
        }
    }
}

// Rows of [timestamp, original], the first one is the header
void wayback_rows(Rows& rows, const Json& json)
{
    const std::vector<yyjson_val*> lines = Json::items(json.root());

    for (std::size_t i = 1; i < lines.size(); ++i) {
        const std::vector<yyjson_val*> cells = Json::items(lines[i]);

        if (cells.size() < 2 || !yyjson_is_str(cells[0]) || !yyjson_is_str(cells[1]) || yyjson_get_len(cells[0]) < 8) continue;
        const std::string stamp = yyjson_get_str(cells[0]);
        const std::string original = yyjson_get_str(cells[1]);

        add(rows, "snapshot", stamp.substr(0, 4) + "-" + stamp.substr(4, 2) + "-" + stamp.substr(6, 2) + " " + original, original, "https://web.archive.org/web/" + stamp + "/" + original);
    }
}

void company_rows(Rows& rows, const std::string_view tool, const Json& json)
{
    yyjson_val* root = json.root();

    if (tool == "wikidata") {
        for (yyjson_val* hit: Json::items(Json::member(root, "search")))
            add(rows, "description", Json::text(hit, "label") + " - " + Json::text(hit, "description"), Json::text(hit, "label"), "https://www.wikidata.org/wiki/" + Json::text(hit, "id"));
    } else if (tool == "wikipedia") {
        for (yyjson_val* page: Json::items(Json::member(root, "pages")))
            add(rows, "description", Json::text(page, "title") + " - " + Json::text(page, "description"), Json::text(page, "title"), "https://en.wikipedia.org/wiki/" + xnote::net::encode(Json::text(page, "key")));
    } else if (tool == "gleif") {
        for (yyjson_val* record: Json::items(Json::member(root, "data"))) {
            yyjson_val* attributes = Json::member(record, "attributes");
            yyjson_val* entity = Json::member(attributes, "entity");
            const std::string name = Json::text(Json::member(entity, "legalName"), "name");
            const std::string lei = Json::text(attributes, "lei");

            add(rows, "lei", lei + " - " + name, name, "https://search.gleif.org/#/record/" + lei, Json::text(Json::member(entity, "legalAddress"), "city"));
        }
    } else {
        for (yyjson_val* company: Json::items(Json::member(root, "results")))
            add(rows, "siren", Json::text(company, "siren") + " - " + Json::text(company, "nom_complet"), Json::text(company, "nom_complet"), "", Json::text(Json::member(company, "siege"), "adresse"));
    }
}
} // namespace

std::vector<xnote::osint::Row> xnote::osint::rowsOf(const std::string_view tool, const std::string_view body)
{
    const Json json(body);
    Rows rows;

    if (json.root() == nullptr) return rows;
    if (tool == "dns" || tool == "mx") dns_rows(rows, json);
    else if (tool == "rdap") rdap_rows(rows, json);
    else if (tool == "crtsh") crtsh_rows(rows, json);
    else if (tool == "wayback") wayback_rows(rows, json);
    else if (tool == "wikidata" || tool == "wikipedia" || tool == "gleif" || tool == "fr-entreprises") company_rows(rows, tool, json);
    else if (tool == "gravatar") {
        add(rows, "profile", Json::text(json.root(), "display_name"), "", Json::text(json.root(), "profile_url"), Json::text(json.root(), "location"));
        for (yyjson_val* account: Json::items(Json::member(json.root(), "verified_accounts")))
            add(rows, "account", Json::text(account, "service_label"), "", Json::text(account, "url"));
    } else if (tool == "hibp") {
        for (yyjson_val* breach: Json::items(json.root()))
            add(rows, "breach", Json::text(breach, "Name") + " (" + Json::text(breach, "BreachDate") + ")", "", "", Json::text(breach, "Domain"));
    } else if (tool == "internetdb") {
        for (yyjson_val* port: Json::items(Json::member(json.root(), "ports")))
            add(rows, "port", std::to_string(yyjson_get_sint(port)) + "/tcp");
        for (yyjson_val* host: Json::items(Json::member(json.root(), "hostnames")))
            if (yyjson_is_str(host)) add(rows, "hostname", yyjson_get_str(host));
    } else if (tool == "nominatim") {
        for (yyjson_val* place: Json::items(json.root()))
            add(rows, "coordinates", Json::text(place, "lat") + ", " + Json::text(place, "lon"), Json::text(place, "display_name"),
                "https://www.openstreetmap.org/" + Json::text(place, "osm_type") + "/" + Json::text(place, "osm_id"), Json::text(place, "display_name"));
    }
    return rows;
}

std::vector<xnote::osint::Row> xnote::osint::phoneRows(const std::string_view number)
{
    std::string compact;
    Rows rows;

    for (const char c: number)
        if (std::isdigit(static_cast<unsigned char>(c)) != 0 || (c == '+' && compact.empty())) compact.push_back(c);
    if (compact.starts_with("00")) compact = "+" + compact.substr(2);
    if (!compact.starts_with("+")) return rows; // a national number: its country is not written in it
    for (const Prefix& prefix: PREFIXES)
        if (compact.starts_with(prefix.code)) {
            add(rows, "country", std::string(prefix.country));
            break;
        }
    add(rows, "format", compact);
    return rows;
}
