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
##  @file Dossier.hpp

File Description:
##  Profiler records read for one answer
\**************************************************************/

#ifndef DOSSIER_H
    #define DOSSIER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                  // _cold, _hot, _nodiscard
    #include "xnote/storage/StorageType.hpp"    // xnote::storage::Record
    #include <string_view>                      // std::string_view
    #include <string>                           // std::string
    #include <vector>                           // std::vector
    #include <map>                              // std::map

namespace xnote::profiler { // namespace start
//----------------------------------------------------------------//
/* TYPE */

// One value of one attribute, with the date and the author of its change
struct Attr {
    std::string key;
    std::string value;
    std::string date;
    std::string author;
    std::string source;
};

struct Entity {
    std::string id;
    std::string type;
    std::string name;
    std::string born;
    std::string bornSource;
    std::vector<std::string> aliases;
    std::vector<std::string> tags;
    std::vector<xnote::profiler::Attr> attrs;
};

struct Relation {
    std::string id;
    std::string from;
    std::string to;
    std::string type;
    std::string since;
    std::string source;
};

struct Event {
    std::string id;
    std::string date;
    std::string time;
    std::string kind;
    std::string title; // JSON text: a string or {"<lang>": text}
    std::string source;
    std::vector<std::string> entities;
};

struct Source {
    std::string id;
    std::string title; // JSON text, as Event.title
    std::string reliability; // verified, probable, rumor
};

//----------------------------------------------------------------//
/* CLASS */

// The records of a Profiler base, read once for one answer
class Dossier {
    private:
        std::map<std::string, xnote::profiler::Entity, std::less<>> _entities;
        std::vector<xnote::profiler::Relation> _relations;
        std::vector<xnote::profiler::Event> _events; // by date and time
        std::map<std::string, xnote::profiler::Source, std::less<>> _sources;

    public:
        // ---------- Pre-Function -------- //
        /* getter */
        _hot _nodiscard const xnote::profiler::Entity* entity(const std::string_view id) const; // nullptr when unknown
        _hot _nodiscard const xnote::profiler::Source* source(const std::string_view id) const; // nullptr when unknown
        _hot _nodiscard std::string reliability(const std::string_view sourceId) const; // "probable" without a known one
        // the values of every attribute of an entity: keys in their first order, newest value first
        _hot _nodiscard static std::vector<std::vector<const xnote::profiler::Attr*>> fields(const xnote::profiler::Entity& entity);
        _hot _nodiscard std::string lowest(const xnote::profiler::Entity& entity) const; // lowest reliability of its current values

        // ----------- Function ----------- //
        _hot _nodiscard inline const std::vector<xnote::profiler::Relation>& relations(void) const {return this->_relations;};
        _hot _nodiscard inline const std::vector<xnote::profiler::Event>& events(void) const       {return this->_events;};

        // ------------ Operator ---------- //
        Dossier& operator=(const Dossier& other) = default;
        Dossier& operator=(Dossier&& other) = default;

        // ---------- Constructor --------- //
        Dossier(const std::vector<xnote::storage::Record>& entities, const std::vector<xnote::storage::Record>& relations, const std::vector<xnote::storage::Record>& events, const std::vector<xnote::storage::Record>& sources); // a record that is not an object is left out
        Dossier(const Dossier& other) = default;
        Dossier(Dossier&& other) = default;

        // ----------- Destructor --------- //
        ~Dossier() = default;
};

} // namespace end
#endif /* DOSSIER_H */
