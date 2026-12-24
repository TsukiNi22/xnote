/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Date.cpp

File Description:
##  Profiler dates, ages and the go to parser
\**************************************************************/

#include "xnote/profiler/date/Date.hpp"
#include "xnote/search/Text.hpp"
#include <unordered_map>
#include <algorithm>
#include <chrono>
#include <regex>

using xnote::profiler::date::Goto;
using xnote::profiler::date::Day;

namespace {

constexpr std::size_t INPUT_MAX = 100;

int days_in(const int year, const int month)
{
    const std::chrono::year_month_day_last last{std::chrono::year(year), std::chrono::month_day_last(std::chrono::month(static_cast<unsigned>(month)))};

    return static_cast<int>(static_cast<unsigned>(last.day()));
}

bool valid(const int year, const int month, const int day)
{
    return year >= 1 && year <= 9999 && month >= 1 && month <= 12 && day >= 1 && day <= days_in(year, month);
}

int month_index(const std::string& word)
{
    static const std::unordered_map<std::string, int> MONTHS = {
        {"january", 1}, {"february", 2}, {"march", 3}, {"april", 4}, {"may", 5}, {"june", 6}, {"july", 7}, {"august", 8}, {"september", 9}, {"october", 10}, {"november", 11}, {"december", 12},
        {"jan", 1}, {"feb", 2}, {"mar", 3}, {"apr", 4}, {"jun", 6}, {"jul", 7}, {"aug", 8}, {"sep", 9}, {"sept", 9}, {"oct", 10}, {"nov", 11}, {"dec", 12},
        {"janvier", 1}, {"fevrier", 2}, {"mars", 3}, {"avril", 4}, {"mai", 5}, {"juin", 6}, {"juillet", 7}, {"aout", 8}, {"septembre", 9}, {"octobre", 10}, {"novembre", 11}, {"decembre", 12},
        {"janv", 1}, {"fev", 2}, {"avr", 4}, {"juil", 7},
    };
    const std::unordered_map<std::string, int>::const_iterator found = MONTHS.find(word);

    return found == MONTHS.end() ? 0 : found->second;
}

// Lower case without accents, the date separators kept, the apostrophes dropped
std::string fold_query(const std::string_view text)
{
    std::u32string out;
    std::string clean;

    for (const char32_t c: xnote::search::Text::toU32(text.substr(0, INPUT_MAX))) {
        if (c == U'\'' || c == 0x2019) continue;
        if (c == U'.' || c == U',' || c == U' ' || c == U'\t' || c == U'\n') out += U' ';
        else if (c < 0x80) out += c >= U'A' && c <= U'Z' ? static_cast<char32_t>(c + 32) : c;
        else out += xnote::search::Text::toU32(xnote::search::Text::fold(xnote::search::Text::toUtf8(std::u32string_view(&c, 1))));
    }
    for (const char c: xnote::search::Text::toUtf8(out))
        if (c != ' ' || (!clean.empty() && clean.back() != ' ')) clean += c;
    if (!clean.empty() && clean.back() == ' ') clean.pop_back();
    return clean;
}

Goto found(const std::string& kind, const Day& day, const std::string& level)
{
    return Goto{true, kind, xnote::profiler::date::format(day), level, {}, std::nullopt};
}

Goto failed(const std::string& reason)
{
    return Goto{false, {}, {}, {}, reason, std::nullopt};
}

Goto day_of(const int year, const int month, const int day)
{
    return valid(year, month, day) ? found("date", Day{year, month, day}, "month") : failed("unknown");
}

// Age and birth questions, which need the birth date
std::optional<Goto> from_birth(const std::string& q, const std::string_view born)
{
    static const std::regex BIRTH("^(birth|born|birthday|naissance|date de naissance|ne|nee)$");
    static const std::regex AGE("^(?:(?:a|at|age|a lage de|age de) )?(\\d{1,3}) ?(?:ans?|years?(?: ?old)?|yrs?|yo|y)$");
    const std::optional<Day> birth = xnote::profiler::date::parse(born);
    std::smatch m;

    if (std::regex_match(q, BIRTH)) return birth ? found("birth", *birth, "month") : failed("no-born");
    if (!std::regex_match(q, m, AGE)) return std::nullopt;
    if (!birth) return failed("no-born");
    const int age = std::stoi(m[1]);
    const int year = birth->year + age;
    Goto out = found("age", Day{year, birth->month, std::min(birth->day, days_in(year, birth->month))}, "month");

    out.value = age;
    return out;
}

// One day written with numbers or with a month name
std::optional<Goto> from_day(const std::string& q)
{
    static const std::regex ISO("^(\\d{4})-(\\d{1,2})-(\\d{1,2})$");
    static const std::regex DMY("^(\\d{1,2})[/ ](\\d{1,2})[/ ](\\d{4})$");
    static const std::regex D_NAME_Y("^(?:le |the |on )?(\\d{1,2})(?:er|st|nd|rd|th)? ([a-z]+) (\\d{4})$");
    static const std::regex NAME_D_Y("^([a-z]+) (\\d{1,2})(?:st|nd|rd|th)? (\\d{4})$");
    std::smatch m;

    if (std::regex_match(q, m, ISO)) return day_of(std::stoi(m[1]), std::stoi(m[2]), std::stoi(m[3]));
    if (std::regex_match(q, m, DMY)) return day_of(std::stoi(m[3]), std::stoi(m[2]), std::stoi(m[1]));
    if (std::regex_match(q, m, D_NAME_Y) && month_index(m[2]) != 0) return day_of(std::stoi(m[3]), month_index(m[2]), std::stoi(m[1]));
    if (std::regex_match(q, m, NAME_D_Y) && month_index(m[1]) != 0) return day_of(std::stoi(m[3]), month_index(m[1]), std::stoi(m[2]));
    return std::nullopt;
}

// A month, a decade or a year
Goto from_period(const std::string& q)
{
    static const std::regex NAME_Y("^([a-z]+) (\\d{4})$");
    static const std::regex M_Y("^(\\d{1,2}) ?[/-] ?(\\d{4})$");
    static const std::regex Y_M("^(\\d{4}) ?[/-] ?(\\d{1,2})$");
    static const std::regex DECADE("^(?:(?:the|les) )?(?:(annees|years|decade) )?(\\d{3})0 ?(s?)$");
    static const std::regex SHORT_DECADE("^(?:(?:the|les) )?(?:annees |years )?(\\d{2})s$");
    static const std::regex YEAR("^(\\d{4})$");
    std::smatch m;

    if (std::regex_match(q, m, NAME_Y) && month_index(m[1]) != 0 && valid(std::stoi(m[2]), month_index(m[1]), 1)) return found("month", Day{std::stoi(m[2]), month_index(m[1]), 1}, "month");
    if (std::regex_match(q, m, M_Y) && valid(std::stoi(m[2]), std::stoi(m[1]), 1)) return found("month", Day{std::stoi(m[2]), std::stoi(m[1]), 1}, "month");
    if (std::regex_match(q, m, Y_M) && valid(std::stoi(m[1]), std::stoi(m[2]), 1)) return found("month", Day{std::stoi(m[1]), std::stoi(m[2]), 1}, "month");
    if (std::regex_match(q, m, DECADE) && (m[1].matched || m[3].length() > 0)) return found("decade", Day{std::stoi(m[2].str() + "0"), 1, 1}, "decade");
    if (std::regex_match(q, m, SHORT_DECADE)) return found("decade", Day{std::stoi(m[1]) + (std::stoi(m[1]) >= 30 ? 1900 : 2000), 1, 1}, "decade");
    if (std::regex_match(q, m, YEAR) && std::stoi(m[1]) >= 1000 && std::stoi(m[1]) <= 2999) return found("year", Day{std::stoi(m[1]), 1, 1}, "year");
    return failed("unknown");
}

}

std::optional<Day> xnote::profiler::date::parse(const std::string_view iso)
{
    static const std::regex SHAPE("^(\\d{4})(?:-(\\d{2})(?:-(\\d{2}))?)?$");
    std::match_results<std::string_view::const_iterator> m;

    if (iso.size() > 10 || !std::regex_match(iso.begin(), iso.end(), m, SHAPE)) return std::nullopt;
    const Day day{std::stoi(m[1]), m[2].matched ? std::stoi(m[2]) : 1, m[3].matched ? std::stoi(m[3]) : 1};

    if (!valid(day.year, day.month, day.day)) return std::nullopt;
    return day;
}

std::optional<int> xnote::profiler::date::ageAt(const std::string_view born, const std::string_view date)
{
    const std::optional<Day> b = parse(born);
    const std::optional<Day> t = parse(date);

    if (!b || !t) return std::nullopt;
    const int age = t->year - b->year - (t->month < b->month || (t->month == b->month && t->day < b->day) ? 1 : 0);

    if (age < 0) return std::nullopt;
    return age;
}

std::string xnote::profiler::date::today(void)
{
    const std::chrono::year_month_day now{std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())};

    return format(Day{static_cast<int>(now.year()), static_cast<int>(static_cast<unsigned>(now.month())), static_cast<int>(static_cast<unsigned>(now.day()))});
}

Goto xnote::profiler::date::parseGoto(const std::string_view text, const std::string_view born, const std::string_view now)
{
    static const std::regex TODAY("^(today|now|aujourdhui|maintenant)$");
    const std::string q = fold_query(text);

    if (q.empty()) return failed("empty");
    if (std::regex_match(q, TODAY)) {
        const std::optional<Day> day = parse(now);

        return day ? found("today", *day, "month") : failed("unknown");
    }
    if (const std::optional<Goto> birth = from_birth(q, born)) return *birth;
    if (const std::optional<Goto> day = from_day(q)) return *day;
    return from_period(q);
}
