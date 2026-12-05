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
##  @file Strings.cpp

File Description:
##  English and French texts of the terminal UI
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/Strings.hpp"
#include <algorithm>
#include <map>

using Table = std::map<std::string, std::string, std::less<>>;

static const Table& english(void)
{
    static const Table table = {
        {"title", "xnote --tty"},
        {"k.open", "open"}, {"k.back", "back"}, {"k.quit", "quit"}, {"k.help", "help"}, {"k.search", "filter"}, {"k.settings", "settings"},
        {"k.bases", "bases"}, {"k.lock", "lock"}, {"k.new", "new page"}, {"k.edit", "edit"}, {"k.save", "save"}, {"k.cancel", "cancel"},
        {"k.unlock", "unlock"}, {"k.change", "change"}, {"k.scroll", "scroll"}, {"k.move", "move"}, {"k.reload", "reload"}, {"k.keep", "keep"}, {"k.clear", "clear"},
        {"picker.title", "Bases"}, {"picker.sub", "Choose a base"}, {"picker.empty", "No base found. Create one from the web UI (xnote --no-window prints its address)."},
        {"picker.state.open", "OPEN"}, {"picker.state.held", "OPEN"}, {"picker.state.locked", "LOCKED"}, {"picker.state.unlocked", "UNLOCKED"}, {"picker.state.refused", "REFUSED"},
        {"picker.refused", "This base is encrypted or sensitive: the main app opens Open bases only. Use the dedicated app or role."},
        {"picker.elsewhere", "This base is unlocked in another window: lock it there first."},
        {"picker.destroyed", "The base was destroyed: too many wrong passphrases."},
        {"picker.mode.notebook", "Notebook"}, {"picker.mode.profiler", "Profiler"}, {"picker.mode.vault", "Vault"},
        {"level.0", "Open"}, {"level.1", "Encrypted"}, {"level.2", "Sensitive"}, {"level.3", "Restricted"},
        {"unlock.title", "Unlock"}, {"unlock.prompt", "Passphrase"}, {"unlock.hint", "Typed characters are not shown. Enter validates, Esc cancels."},
        {"unlock.busy", "Unlocking (this takes a moment)..."}, {"unlock.wrong", "Wrong passphrase."}, {"unlock.remaining", "Wrong passphrase. {n} attempts left before the base is destroyed."},
        {"unlock.running", "Another unlock of this base is running."}, {"unlock.failed", "The base could not be unlocked: {why}"},
        {"pages.title", "Pages"}, {"pages.sub", "{n} pages"}, {"pages.filter", "Filter"}, {"pages.none", "No page yet. Press n to write the first one."},
        {"pages.nomatch", "No page matches the filter."}, {"pages.readonly", "This base is read only."},
        {"pages.lost", "The base is no longer available: {why}"},
        {"reader.more", "{n}%"}, {"reader.untitled", "(untitled)"},
        {"edit.title", "Edit"}, {"edit.new", "New page"}, {"edit.hint", "First line: title. Then a blank line and the text."},
        {"edit.saved", "Saved."}, {"edit.discard", "Unsaved changes: press Esc again to discard them."}, {"edit.failed", "Not saved: {why}"},
        {"edit.conflict", "Not saved: the page changed elsewhere. Reload it first."}, {"edit.external", "Edited in {editor}."},
        {"edit.encrypted", "Encrypted base: edited here, never in a file."}, {"edit.unchanged", "No change."},
        {"settings.title", "Settings"}, {"settings.sub", "This session only"}, {"settings.language", "Language"}, {"settings.style", "Style"}, {"settings.theme", "Theme"},
        {"settings.dark", "dark"}, {"settings.light", "light"}, {"settings.base", "Base"}, {"settings.mode", "Mode"}, {"settings.level", "Level"},
        {"settings.access", "Access"}, {"settings.readonly", "read only"}, {"settings.readwrite", "read and write"}, {"settings.server", "Web UI"},
        {"settings.colors", "Colors"}, {"settings.size", "Terminal"}, {"settings.none", "none"}, {"settings.noserver", "not started"},
        {"depth.0", "none (NO_COLOR)"}, {"depth.1", "16 colors"}, {"depth.2", "256 colors"}, {"depth.3", "true color"},
        {"help.title", "Help"}, {"help.sub", "Keys of this screen"}, {"help.global", "Everywhere"},
        {"help.keys.global", "? help · q quit · Esc back"}, {"help.keys.picker", "Up Down choose · Enter open or unlock · s settings"},
        {"help.keys.pages", "Up Down move · Enter read · n new · / filter · l lock · b bases · s settings · r reload"},
        {"help.keys.reader", "Up Down PgUp PgDn scroll · e edit · Esc back"}, {"help.keys.editor", "Ctrl+S save · Esc cancel · arrows move"},
        {"help.panic", "Esc pressed 3 times quickly = panic: the bases are wiped, the screen and its scrollback are erased."},
        {"toosmall", "Terminal too small: {w}x{h} needed"}, {"wiped", "Wiped."}, {"quit.sure", "Press q again to quit."},
    };
    return table;
}

static const Table& french(void)
{
    static const Table table = {
        {"title", "xnote --tty"},
        {"k.open", "ouvrir"}, {"k.back", "retour"}, {"k.quit", "quitter"}, {"k.help", "aide"}, {"k.search", "filtrer"}, {"k.settings", "réglages"},
        {"k.bases", "bases"}, {"k.lock", "verrouiller"}, {"k.new", "nouvelle page"}, {"k.edit", "éditer"}, {"k.save", "enregistrer"}, {"k.cancel", "annuler"},
        {"k.unlock", "déverrouiller"}, {"k.change", "changer"}, {"k.scroll", "défiler"}, {"k.move", "déplacer"}, {"k.reload", "recharger"}, {"k.keep", "garder"}, {"k.clear", "effacer"},
        {"picker.title", "Bases"}, {"picker.sub", "Choisir une base"}, {"picker.empty", "Aucune base trouvée. Créez-en une depuis l'interface web (xnote --no-window affiche son adresse)."},
        {"picker.state.open", "OUVERTE"}, {"picker.state.held", "OUVERTE"}, {"picker.state.locked", "VERROUILLÉE"}, {"picker.state.unlocked", "DÉVERROUILLÉE"}, {"picker.state.refused", "REFUSÉE"},
        {"picker.refused", "Cette base est chiffrée ou sensible : l'application principale n'ouvre que les bases Ouvertes. Utilisez l'application ou le rôle dédié."},
        {"picker.elsewhere", "Cette base est déverrouillée dans une autre fenêtre : verrouillez-la d'abord là-bas."},
        {"picker.destroyed", "La base a été détruite : trop de phrases secrètes fausses."},
        {"picker.mode.notebook", "Carnet"}, {"picker.mode.profiler", "Profileur"}, {"picker.mode.vault", "Coffre"},
        {"level.0", "Ouverte"}, {"level.1", "Chiffrée"}, {"level.2", "Sensible"}, {"level.3", "Restreinte"},
        {"unlock.title", "Déverrouiller"}, {"unlock.prompt", "Phrase secrète"}, {"unlock.hint", "Les caractères tapés ne sont pas affichés. Entrée valide, Échap annule."},
        {"unlock.busy", "Déverrouillage (cela prend un instant)..."}, {"unlock.wrong", "Phrase secrète fausse."}, {"unlock.remaining", "Phrase secrète fausse. Il reste {n} essais avant la destruction de la base."},
        {"unlock.running", "Un autre déverrouillage de cette base est en cours."}, {"unlock.failed", "La base n'a pas pu être déverrouillée : {why}"},
        {"pages.title", "Pages"}, {"pages.sub", "{n} pages"}, {"pages.filter", "Filtre"}, {"pages.none", "Pas encore de page. Appuyez sur n pour écrire la première."},
        {"pages.nomatch", "Aucune page ne correspond au filtre."}, {"pages.readonly", "Cette base est en lecture seule."},
        {"pages.lost", "La base n'est plus disponible : {why}"},
        {"reader.more", "{n}%"}, {"reader.untitled", "(sans titre)"},
        {"edit.title", "Édition"}, {"edit.new", "Nouvelle page"}, {"edit.hint", "Première ligne : le titre. Puis une ligne vide et le texte."},
        {"edit.saved", "Enregistré."}, {"edit.discard", "Modifications non enregistrées : appuyez encore sur Échap pour les abandonner."}, {"edit.failed", "Non enregistré : {why}"},
        {"edit.conflict", "Non enregistré : la page a changé ailleurs. Rechargez-la d'abord."}, {"edit.external", "Édité dans {editor}."},
        {"edit.encrypted", "Base chiffrée : édition ici, jamais dans un fichier."}, {"edit.unchanged", "Aucun changement."},
        {"settings.title", "Réglages"}, {"settings.sub", "Cette session seulement"}, {"settings.language", "Langue"}, {"settings.style", "Style"}, {"settings.theme", "Thème"},
        {"settings.dark", "sombre"}, {"settings.light", "clair"}, {"settings.base", "Base"}, {"settings.mode", "Mode"}, {"settings.level", "Niveau"},
        {"settings.access", "Accès"}, {"settings.readonly", "lecture seule"}, {"settings.readwrite", "lecture et écriture"}, {"settings.server", "Interface web"},
        {"settings.colors", "Couleurs"}, {"settings.size", "Terminal"}, {"settings.none", "aucune"}, {"settings.noserver", "non démarrée"},
        {"depth.0", "aucune (NO_COLOR)"}, {"depth.1", "16 couleurs"}, {"depth.2", "256 couleurs"}, {"depth.3", "couleurs vraies"},
        {"help.title", "Aide"}, {"help.sub", "Touches de cet écran"}, {"help.global", "Partout"},
        {"help.keys.global", "? aide · q quitter · Échap retour"}, {"help.keys.picker", "Haut Bas choisir · Entrée ouvrir ou déverrouiller · s réglages"},
        {"help.keys.pages", "Haut Bas déplacer · Entrée lire · n nouvelle · / filtrer · l verrouiller · b bases · s réglages · r recharger"},
        {"help.keys.reader", "Haut Bas PgPréc PgSuiv défiler · e éditer · Échap retour"}, {"help.keys.editor", "Ctrl+S enregistrer · Échap annuler · flèches déplacer"},
        {"help.panic", "Échap pressé 3 fois vite = panique : les bases sont effacées, l'écran et son historique sont vidés."},
        {"toosmall", "Terminal trop petit : {w}x{h} nécessaires"}, {"wiped", "Effacé."}, {"quit.sure", "Appuyez encore sur q pour quitter."},
    };
    return table;
}

static const Table& table_of(const xnote::tty::Lang lang)
{
    return lang == xnote::tty::Lang::Fr ? french() : english();
}

std::string xnote::tty::Strings::get(const xnote::tty::Lang lang, const std::string_view key)
{
    const Table& table = table_of(lang);
    const auto it = table.find(key);

    return it == table.end() ? std::string(key) : it->second;
}

std::string xnote::tty::Strings::format(const xnote::tty::Lang lang, const std::string_view key, const std::vector<std::pair<std::string, std::string>>& values)
{
    std::string text = xnote::tty::Strings::get(lang, key);

    for (const auto& [name, value]: values) {
        const std::string marker = "{" + name + "}";

        for (std::size_t at = text.find(marker); at != std::string::npos; at = text.find(marker, at + value.size()))
            text.replace(at, marker.size(), value);
    }
    return text;
}

std::vector<std::string> xnote::tty::Strings::keys(const xnote::tty::Lang lang)
{
    std::vector<std::string> out;

    for (const std::pair<const std::string, std::string>& entry: table_of(lang)) out.push_back(entry.first);
    return out;
}

const char* xnote::tty::Strings::code(const xnote::tty::Lang lang)
{
    return lang == xnote::tty::Lang::Fr ? "fr" : "en";
}

bool xnote::tty::Strings::parse(const std::string_view code, xnote::tty::Lang& lang)
{
    const std::string_view base = code.substr(0, code.find_first_of("_-."));

    if (base == "en") lang = xnote::tty::Lang::En;
    else if (base == "fr") lang = xnote::tty::Lang::Fr;
    else return false;
    return true;
}
