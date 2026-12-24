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
##  @file Answer.hpp

File Description:
##  Ready answers and the one-page sheet
\**************************************************************/

#ifndef ANSWER_H
    #define ANSWER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include "Dossier.hpp"     // xnote::profiler::Dossier, Entity
    #include <string_view>     // std::string_view
    #include <string>          // std::string

namespace xnote::profiler { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// What a question asks: birth, age, address, phone, email, employer, job, accounts, contacts, web, last, else generic
_hot _nodiscard std::string questionKind(const std::string_view question);
// JSON {"entity", "kind", "answers": [{"value", "key", "since", "source", "reliability", "note"}]}
_cold _nodiscard std::string answer(const xnote::profiler::Dossier& dossier, const xnote::profiler::Entity& entity, const std::string_view question, const std::string_view today);
// The one-page sheet, JSON: identity, age, reliability, last change, values with their history, relations, events, sources
_cold _nodiscard std::string sheet(const xnote::profiler::Dossier& dossier, const xnote::profiler::Entity& entity, const std::string_view today);

} // namespace end
#endif /* ANSWER_H */
