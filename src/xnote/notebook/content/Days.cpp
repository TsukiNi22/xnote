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
##  @file Days.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include "xnote/notebook/content/Days.hpp"
#include <string_view>
#include <cstdint>
#include <cstdio>
#include <string>
#include <ctime>

// Civil calendar <-> day number (proleptic Gregorian, H. Hinnant's algorithm)
std::int64_t xnote::notebook::Days::number(const std::string_view date)
{
    std::int64_t year = std::stoll(std::string(date.substr(0, 4)));
    const std::int64_t month = std::stoll(std::string(date.substr(5, 2)));
    const std::int64_t day = std::stoll(std::string(date.substr(8, 2)));

    year -= month <= 2 ? 1 : 0;
    const std::int64_t era = (year >= 0 ? year : year - 399) / 400;
    const std::int64_t yoe = year - era * 400;
    const std::int64_t doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const std::int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;

    return era * 146097 + doe - 719468;
}

std::string xnote::notebook::Days::date(const std::int64_t number)
{
    const std::int64_t z = number + 719468;
    const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const std::int64_t doe = z - era * 146097;
    const std::int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const std::int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const std::int64_t mp = (5 * doy + 2) / 153;
    const std::int64_t day = doy - (153 * mp + 2) / 5 + 1;
    const std::int64_t month = mp < 10 ? mp + 3 : mp - 9;
    const std::int64_t year = yoe + era * 400 + (month <= 2 ? 1 : 0);
    char text[32] = {0};

    (void)std::snprintf(text, sizeof(text), "%04lld-%02lld-%02lld", static_cast<long long>(year), static_cast<long long>(month), static_cast<long long>(day));
    return text;
}

std::string xnote::notebook::Days::add(const std::string_view date, const std::int64_t days)
{
    return Days::date(Days::number(date) + days);
}

std::string xnote::notebook::Days::week(const std::string_view date)
{
    const std::int64_t n = Days::number(date);
    const std::int64_t weekday = ((n + 3) % 7 + 7) % 7; // Monday = 0 (1970-01-01 was a Thursday)
    const std::int64_t thursday = n - weekday + 3; // the Thursday decides the year of the week
    const std::string year = Days::date(thursday).substr(0, 4);
    const std::int64_t first = Days::number(year + "-01-01");
    char text[16] = {0};

    (void)std::snprintf(text, sizeof(text), "%s-W%02lld", year.c_str(), static_cast<long long>((thursday - first) / 7 + 1));
    return text;
}

std::string xnote::notebook::Days::clock(void)
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    char text[8] = {0};

    #ifdef _WIN32
        localtime_s(&local, &now);
    #else
        localtime_r(&now, &local);
    #endif
    (void)std::strftime(text, sizeof(text), "%H:%M", &local);
    return text;
}
