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
##  @file Record.hpp

File Description:
##  Profiler records: checks and last change per value
\**************************************************************/

#ifndef RECORD_H
    #define RECORD_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include <string_view>     // std::string_view
    #include <string>          // std::string

namespace xnote::profiler::record { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// Kinds of a Profiler base: entities {type, name, aliases, tags, born, bornSource, attrs: [{key, value, date, author,
// source}]}, relations {from, to, type, since, source, note}, events {date, time, kind, title, entities, source},
// sources {title, kind, date, reliability: verified | probable | rumor}

// The data to store: checked, and every attribute value carries the date and the author of its last change (kept from
// previous when the value did not change, empty previous = a new record). ProfilerInvalidRecord
_cold _nodiscard std::string stored(const std::string_view kind, const std::string_view previous, const std::string_view incoming, const std::string_view author, const std::string_view today);

// ----------- Function ----------- //
_hot _nodiscard inline bool applies(const std::string_view mode, const std::string_view kind) {return mode == "profiler" && (kind == "entities" || kind == "relations" || kind == "events" || kind == "sources");};

} // namespace end
#endif /* RECORD_H */
