/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Aliases.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/Aliases.hpp"
#include <string_view>
#include <functional>
#include <algorithm>
#include <iterator>
#include <cstdint>
#include <cstddef>
#include <random>
#include <string>
#include <vector>
#include <mutex>
#include <set>

#define XNOTE_ALIAS_MAX 48 // characters of an alias
#define XNOTE_DISPLAY_MAX 128 // bytes of a display name

/* ------------------------------- words ------------------------------- */

namespace {

struct Theme {
    std::string_view name;
    std::vector<std::string_view> words;
};

const std::vector<Theme>& themes_(void)
{
    static const std::vector<Theme> THEMES = {
        {"animals", {"Otter", "Heron", "Badger", "Lynx", "Marten", "Falcon", "Gecko", "Ibex", "Panda", "Walrus", "Beaver", "Puffin", "Raven", "Stoat", "Tapir", "Wombat", "Osprey", "Newt", "Moose", "Civet", "Egret", "Lemur", "Quokka", "Narwhal"}},
        {"objects", {"Lantern", "Anchor", "Compass", "Kettle", "Hammock", "Thimble", "Ladder", "Bucket", "Candle", "Mirror", "Pulley", "Satchel", "Teapot", "Trowel", "Bellows", "Abacus", "Locket", "Sextant", "Quill", "Spindle", "Ratchet", "Easel", "Gimlet", "Hourglass"}},
        {"plants", {"Fern", "Willow", "Clover", "Thistle", "Juniper", "Sorrel", "Maple", "Bramble", "Lichen", "Yarrow", "Hazel", "Tansy", "Sage", "Rowan", "Basil", "Aspen", "Mallow", "Heather", "Cedar", "Bracken", "Lupin", "Reed", "Mugwort", "Teasel"}},
        {"minerals", {"Quartz", "Basalt", "Garnet", "Opal", "Jasper", "Cobalt", "Granite", "Pyrite", "Beryl", "Obsidian", "Agate", "Fluorite", "Mica", "Onyx", "Topaz", "Zircon", "Gypsum", "Talc", "Apatite", "Calcite", "Rutile", "Spinel", "Galena", "Marble"}},
    };

    return THEMES;
}

} // namespace

/* ------------------------------- Aliases ------------------------------- */

std::vector<std::string> xnote::install::Aliases::themes(void)
{
    std::vector<std::string> names;

    for (const Theme& theme: themes_())
        names.emplace_back(theme.name);
    return names;
}

bool xnote::install::Aliases::isTheme(const std::string_view theme)
{
    return std::any_of(themes_().begin(), themes_().end(), [theme](const Theme& item) {return item.name == theme;});
}

std::string xnote::install::Aliases::generate(const std::string_view theme, const std::set<std::string>& taken, const xnote::install::Dice& dice)
{
    std::vector<std::string> words;

    if (!theme.empty() && !xnote::install::Aliases::isTheme(theme)) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "unknown theme");
    for (const Theme& item: themes_()) {
        if (!theme.empty() && item.name != theme) continue;
        for (const std::string_view word: item.words)
            words.emplace_back(word);
    }
    std::vector<std::string> free;

    for (const std::string& word: words) {
        if (taken.find(word) == taken.end()) free.push_back(word);
    }
    if (!free.empty()) return free[static_cast<std::size_t>(dice(free.size()))];
    return xnote::install::Aliases::unique(words[static_cast<std::size_t>(dice(words.size()))], taken);
}

std::string xnote::install::Aliases::unique(const std::string& alias, const std::set<std::string>& taken)
{
    if (taken.find(alias) == taken.end()) return alias;
    for (std::size_t n = 2;; n++) {
        const std::string candidate = alias + " (" + std::to_string(n) + ")";

        if (taken.find(candidate) == taken.end()) return candidate;
    }
}

void xnote::install::Aliases::checkAlias(const std::string_view alias)
{
    bool valid = !alias.empty() && alias.size() <= XNOTE_ALIAS_MAX && alias.front() != ' ' && alias.back() != ' ';

    for (const char c: alias) {
        valid = valid && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_' || c == '(' || c == ')');
    }
    if (!valid) throw utils::exception::ErrorException(utils::exception::ExternalCode::InstallInvalidAlias, "alias");
}

void xnote::install::Aliases::checkDisplayName(const std::string_view name)
{
    bool valid = !name.empty() && name.size() <= XNOTE_DISPLAY_MAX;

    for (const char c: name) {
        valid = valid && static_cast<unsigned char>(c) >= 0x20 && c != 0x7f;
    }
    if (!valid) throw utils::exception::ErrorException(utils::exception::ExternalCode::InstallInvalidAlias, "display name");
}

xnote::install::Dice xnote::install::Aliases::randomDice(void)
{
    return [](const std::uint64_t bound) {
        static std::mutex lock;
        static std::random_device device;
        std::uniform_int_distribution<std::uint64_t> pick(0, bound - 1);
        std::lock_guard<std::mutex> guard(lock);

        return pick(device);
    };
}
