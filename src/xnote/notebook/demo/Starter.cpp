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
##  @file Starter.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/demo/Starter.hpp"
#include "xnote/notebook/Notebook.hpp"
#include <string>
#include <vector>

namespace {

struct Seed {
    const char* id;
    const char* json;
};

const std::vector<Seed> seeds = {
    {"blank", R"({"name":{"en":"Blank page","fr":"Page vierge"},"icon":"wiki","desc":{"en":"An empty page with a title.","fr":"Une page vide avec un titre."},"body":"# {{title}}\n\n","kinds":["pages"]})"},
    {"meeting", R"({"name":{"en":"Meeting notes","fr":"Compte rendu de réunion"},"icon":"users","desc":{"en":"Attendees, agenda, notes and action items.","fr":"Participants, ordre du jour, notes et actions."},"body":"# {{title}}\n\n**Attendees:** \n\n## Agenda\n1. \n\n## Notes\n- \n\n## Action items\n- [ ] \n","kinds":["pages"]})"},
    {"decision", R"({"name":{"en":"Decision record","fr":"Décision"},"icon":"flag","desc":{"en":"Context, decision and consequences.","fr":"Contexte, décision et conséquences."},"body":"# {{title}}\n\n**Status:** proposed - {{date}}\n\n## Context\n\n## Decision\n\n## Consequences\n- \n","kinds":["pages"]})"},
    {"book", R"({"name":{"en":"Book note","fr":"Fiche de lecture"},"icon":"book","desc":{"en":"Summary, quotes and thoughts.","fr":"Résumé, citations et réflexions."},"body":"# {{title}}\n\n**Author:** - **Status:** to read - **Rating:** /5\n\n## Summary\n\n## Quotes\n> \n\n## Thoughts\n","kinds":["pages"]})"},
    {"person", R"({"name":{"en":"Person","fr":"Personne"},"icon":"user","desc":{"en":"A contact card with context.","fr":"Une fiche contact avec du contexte."},"body":"# {{title}}\n\n- Role: \n- Works on: \n- Notes: \n\nMet: {{date}}\n","kinds":["pages"]})"},
    {"weekly", R"({"name":{"en":"Weekly review","fr":"Revue hebdomadaire"},"icon":"calendar","desc":{"en":"Wins, slipped items, next week.","fr":"Réussites, retards, semaine suivante."},"body":"# {{title}}\n\n## Wins\n- \n\n## Slipped\n- \n\n## Next week\n- [ ] \n","kinds":["pages"]})"},
    {"daily", R"({"name":{"en":"Day plan","fr":"Plan du jour"},"icon":"journal","desc":{"en":"Three priorities and a line for the evening.","fr":"Trois priorités et une ligne pour le soir."},"body":{"en":"## {{date}} ({{week}})\n\n- [ ] \n- [ ] \n- [ ] \n\nEvening: ","fr":"## {{date}} ({{week}})\n\n- [ ] \n- [ ] \n- [ ] \n\nSoir : "},"kinds":["journal"]})"},
};

} // namespace

void xnote::notebook::Starter::seed(xnote::notebook::Notebook& notebook)
{
    const xnote::storage::Author author;

    for (const Seed& seed: seeds) {
        try {
            (void)notebook.create("templates", seed.json, author, seed.id);
        } catch (const utils::exception::IException& e) {
            if (e.getCode() != static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::StorageConflict)) throw;
        }
    }
}
