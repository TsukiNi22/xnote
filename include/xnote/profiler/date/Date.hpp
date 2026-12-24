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
##  @file Date.hpp

File Description:
##  Profiler dates, ages and the go to parser
\**************************************************************/

#ifndef DATE_H
    #define DATE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <string>          // std::string
    #include <format>          // std::format

namespace xnote::profiler::date { // namespace start
//----------------------------------------------------------------//
/* TYPE */

struct Day {
    int year = 0;
    int month = 1;
    int day = 1;
};

// Where the timeline goes for a text typed by the user
struct Goto {
    bool ok = false;
    std::string kind;   // today, birth, age, date, month, year, decade
    std::string date;   // ISO day
    std::string level;  // month, year, decade
    std::string reason; // when not ok: empty, no-born, unknown
    std::optional<int> value; // the age
};

//----------------------------------------------------------------//
/* FUNCTION */

_hot _nodiscard std::optional<xnote::profiler::date::Day> parse(const std::string_view iso); // YYYY, YYYY-MM or YYYY-MM-DD of an existing day
_hot _nodiscard std::optional<int> ageAt(const std::string_view born, const std::string_view date); // nullopt before the birth or without one
_cold _nodiscard std::string today(void); // UTC
// "18 ans", "12/03/2021", "March 2021", "the 90s", "birth", "today"...
_cold _nodiscard xnote::profiler::date::Goto parseGoto(const std::string_view text, const std::string_view born, const std::string_view today);

// ----------- Function ----------- //
_hot _nodiscard inline std::string format(const xnote::profiler::date::Day& day) {return std::format("{:04}-{:02}-{:02}", day.year, day.month, day.day);}; // YYYY-MM-DD

} // namespace end
#endif /* DATE_H */
