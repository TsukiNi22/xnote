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
##  @file Days.hpp

File Description:
##  Day numbers of plain dates (YYYY-MM-DD): add days, difference, ISO week
\**************************************************************/
#ifndef DAYS_H
    #define DAYS_H
    //----------------------------------------------------------------//
    /* INCLUDE */
    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <cstdint>         // std::int64_t
    #include <string>          // std::string
namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */
// Plain days with no time zone (ARCHITECTURE: floating dates); every date given is a real YYYY-MM-DD (Check::isDate)
class Days {
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static std::int64_t number(const std::string_view date); // days since 1970-01-01
        _cold _nodiscard static std::string date(const std::int64_t number); // the day of that number
        _cold _nodiscard static std::string week(const std::string_view date); // ISO week: 2026-W49
        _cold _nodiscard static std::string clock(void); // local time now, HH:MM

        // ------------ Function ---------- //
        _cold _nodiscard static inline std::string add(const std::string_view date, const std::int64_t days) {return Days::date(Days::number(date) + days);}; // date + days

        // ------------ Operator ---------- //
        Days& operator=(const Days& other) = delete;
        Days& operator=(Days&& other) = delete;

        // ---------- Constructor --------- //
        Days() = delete;
        Days(const Days& other) = delete;
        Days(Days&& other) = delete;

        // ----------- Destructor --------- //
        ~Days() = default;
};
} // namespace end
#endif /* DAYS_H */
