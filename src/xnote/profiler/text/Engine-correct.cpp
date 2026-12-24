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
##  @file Engine-correct.cpp

File Description:
##  Text tool: spelling, punctuation, near words, regex
\**************************************************************/

#define _C2DMP
#define _Exception
#include <utils/utils.hpp>
#include "xnote/profiler/text/Unicode.hpp"
#include "xnote/profiler/text/Engine.hpp"
#include "xnote/search/Match.hpp"
#include "xnote/search/Text.hpp"
#include <algorithm>
#include <utility>
#include <regex>
#include <array>

using xnote::search::Text;

namespace text = xnote::profiler::text;

namespace {

constexpr std::array<std::pair<std::u32string_view, std::u32string_view>, 21> SPELLING = {{
    {U"teh", U"the"}, {U"arent", U"aren't"}, {U"dont", U"don't"}, {U"isnt", U"isn't"}, {U"doesnt", U"doesn't"}, {U"recieve", U"receive"}, {U"recieved", U"received"},
    {U"adress", U"address"}, {U"definately", U"definitely"}, {U"seperate", U"separate"}, {U"occured", U"occurred"}, {U"untill", U"until"}, {U"wich", U"which"},
    {U"becuase", U"because"}, {U"beleive", U"believe"}, {U"tommorow", U"tomorrow"}, {U"shipement", U"shipment"}, {U"enviroment", U"environment"},
    {U"malgrés", U"malgré"}, {U"parmis", U"parmi"}, {U"dailleurs", U"d'ailleurs"},
}};

constexpr std::string_view BUSINESS = "address,attachment,available,confirm,consignment,definitely,delivery,document,invoice,meeting,necessary,paperwork,receive,schedule,separate,shipment,signature,timetable,warehouse";
constexpr std::string_view NAMES = "Carvalho,Elena,Heron,Lindqvist,Logistics,Marlowe,Northgate,Tidewater";

struct Target {
    std::u32string word;
    std::u32string to;
    std::u32string folded;
};

std::u32string trimmed(const std::u32string_view value)
{
    std::size_t start = 0;
    std::size_t end = value.size();

    while (start < end && text::isSpace(value[start]))
        ++start;
    while (end > start && text::isSpace(value[end - 1]))
        --end;
    return std::u32string(value.substr(start, end - start));
}

std::u32string lowered(std::u32string value)
{
    for (char32_t& c: value)
        c = text::toLower(c);
    return value;
}

// "word" or "target => replacement", one per line or separated by commas or semicolons
std::vector<Target> targets_of(const xnote::profiler::text::Rule& rule)
{
    const std::u32string source = Text::toU32(rule.list == "custom" ? std::string_view(rule.words) : rule.list == "names" ? NAMES : BUSINESS);
    std::vector<Target> out;

    for (std::size_t start = 0; start <= source.size();) {
        const std::size_t end = std::min(source.find_first_of(U"\n,;", start), source.size());
        const std::u32string line = source.substr(start, end - start);
        const std::size_t arrow = line.find(U'=');
        const std::u32string word = trimmed(line.substr(0, arrow));
        const std::u32string to = arrow == std::u32string::npos ? word : trimmed(line.substr(arrow + (arrow + 1 < line.size() && line[arrow + 1] == U'>' ? 2 : 1)));

        if (!word.empty() && !to.empty() && std::none_of(word.begin(), word.end(), text::isSpace))
            out.push_back({word, to, Text::toU32(Text::fold(Text::toUtf8(word)))});
        start = end + 1;
    }
    return out;
}

bool plural(const std::u32string& a, const std::u32string& b)
{
    return a == b + U"s" || a == b + U"es" || b == a + U"s" || b == a + U"es";
}

// The target a word is close to (nullptr: none). A word of the list is never close to another; a typo keeps its first
// letter and about its length, and a plural is not a typo
const Target* near(const std::u32string& word, const std::vector<Target>& targets, const double threshold, double& score)
{
    const std::u32string low = lowered(word);
    const Target* best = nullptr;

    for (const Target& target: targets) {
        if (lowered(target.word) != low) continue;
        score = 1;
        return lowered(target.to) == low ? nullptr : &target;
    }
    if (word.size() < 4 || std::any_of(word.begin(), word.end(), text::isDigit)) return nullptr;
    const std::u32string norm = Text::toU32(Text::fold(Text::toUtf8(word)));

    for (const Target& target: targets) {
        const std::u32string& goal = target.folded;

        if (norm.empty() || goal.empty() || goal[0] != norm[0] || std::max(goal.size(), norm.size()) - std::min(goal.size(), norm.size()) > 2 || plural(norm, goal)) continue;
        const double value = norm == goal ? 1 : xnote::search::Match::similarity(norm, goal);

        if (value < threshold / 100 || (best != nullptr && value <= score)) continue;
        best = &target;
        score = value;
    }
    return best;
}

// An address, a link, a tag or a file name
bool left_alone(const std::u32string_view chunk)
{
    if (chunk.starts_with(U"#") || chunk.starts_with(U"/") || chunk.find(U'@') != std::u32string_view::npos || chunk.find(U"://") != std::u32string_view::npos) return true;
    for (std::size_t i = 1; i + 1 < chunk.size(); ++i)
        if (chunk[i] == U'.' && text::isWord(chunk[i - 1]) && text::isWord(chunk[i + 1])) return true;
    return false;
}

}

void xnote::profiler::text::Engine::spelling_(void)
{
    for (const std::pair<std::u32string_view, std::u32string_view>& entry: SPELLING)
        this->words_(entry.first, entry.second);
}

void xnote::profiler::text::Engine::punctuation_(void)
{
    std::u32string& t = this->_text;

    for (std::size_t i = 1; i < t.size(); ++i) { // runs of spaces
        std::size_t end = i;

        while (end < t.size() && t[end] == U' ')
            ++end;
        if (end - i >= 2 && t[i - 1] != U'\n' && t[i - 1] != U' ') this->splice_(i, end - i, U" ");
    }
    for (std::size_t i = 0; i < t.size(); ++i) { // no space before a comma or a full stop
        std::size_t end = i;

        while (end < t.size() && t[end] == U' ')
            ++end;
        if (end > i && end < t.size() && (t[end] == U',' || t[end] == U'.')) this->splice_(i, end - i, U"");
    }
    for (std::size_t i = 0; i + 1 < t.size(); ++i) { // !!! and ???
        std::size_t end = i + 1;

        while ((t[i] == U'!' || t[i] == U'?') && end < t.size() && t[end] == t[i])
            ++end;
        if (end > i + 1) this->splice_(i, end - i, std::u32string(1, t[i]));
    }
    for (std::size_t i = 0; i + 1 < t.size(); ++i) // a space after a comma
        if ((t[i] == U',' || t[i] == U';') && text::isLetter(t[i + 1])) this->splice_(i, 1, std::u32string(1, t[i]) + U" ");
    for (std::size_t i = 0; i < t.size(); ++i) { // the capital of a sentence
        if (!text::isLower(t[i])) continue;
        std::size_t back = i;

        while (back > 0 && text::isSpace(t[back - 1]))
            --back;
        if (i == 0 || t[i - 1] == U'\n' || (back < i && back > 0 && (t[back - 1] == U'.' || t[back - 1] == U'!' || t[back - 1] == U'?')))
            this->splice_(i, 1, std::u32string(1, text::toUpper(t[i])));
    }
    for (std::size_t i = 0; i < t.size(); ++i) { // "i" alone
        if (t[i] != U'i' || (i > 0 && text::isLetter(t[i - 1]))) continue;
        if (i + 1 == t.size() || (!text::isLetter(t[i + 1]) && t[i + 1] != U'\'' && t[i + 1] != 0x2019 && t[i + 1] != U'.')) this->splice_(i, 1, U"I");
    }
}

void xnote::profiler::text::Engine::fuzzy_(void)
{
    const std::vector<Target> targets = targets_of(*this->_rule);
    bool skip = false;

    for (std::size_t at = 0; at < this->_text.size();) {
        if (at == 0 || text::isSpace(this->_text[at - 1])) {
            std::size_t end = at;

            while (end < this->_text.size() && !text::isSpace(this->_text[end]))
                ++end;
            skip = left_alone(std::u32string_view(this->_text).substr(at, end - at));
        }
        std::size_t end = at;

        while (end < this->_text.size() && text::isWord(this->_text[end]))
            ++end;
        if (end == at || skip) {
            at = std::max(end, at + 1);
            continue;
        }
        const std::u32string word = this->_text.substr(at, end - at);
        double score = 0;
        const Target* found = near(word, targets, this->_rule->threshold, score);

        at = end;
        if (found == nullptr) continue;
        std::u32string next = found->to;

        if (text::toLower(word[0]) != word[0] && text::toLower(next[0]) == next[0]) next[0] = text::toUpper(next[0]);
        if (!this->_rule->flag && next == word) continue;
        this->_result.hits.push_back({this->_rule->id, this->_rule->type, Text::toUtf8(word), Text::toUtf8(next), Text::toUtf8(found->word), score,
            static_cast<std::size_t>(utils::algorithms::c2dmp::c2dmp<3>(Text::toUtf8(word), Text::toUtf8(found->word))), this->_rule->flag, this->_rule->own});
        if (this->_rule->flag) continue;
        this->_text.replace(end - word.size(), word.size(), next);
        at = end - word.size() + next.size();
    }
}

// The pattern of the user runs on the UTF-8 bytes; on libstdc++ without backtracking, so it cannot exhaust the stack
void xnote::profiler::text::Engine::regex_(void)
{
    if (this->_rule->from.empty()) return;
    if (this->_rule->from.size() > XNOTE_TEXT_REGEX || this->_rule->to.size() > XNOTE_TEXT_LIMIT) throw utils::exception::ErrorException(utils::exception::ExternalCode::ProfilerInvalidRequest, "pattern or replacement too long");
    #ifdef __GLIBCXX__
        const std::regex pattern(this->_rule->from, std::regex_constants::ECMAScript | std::regex_constants::__polynomial);
    #else
        const std::regex pattern(this->_rule->from);
    #endif
    const std::string source = Text::toUtf8(this->_text);
    std::string out;
    std::size_t copied = 0;

    for (std::sregex_iterator match(source.begin(), source.end(), pattern); match != std::sregex_iterator(); ++match) {
        std::string next;

        for (std::size_t i = 0; i < this->_rule->to.size(); ++i) {
            const char c = this->_rule->to[i];
            const char digit = i + 1 < this->_rule->to.size() ? this->_rule->to[i + 1] : '\0';

            if (c == '$' && digit >= '0' && digit <= '9') {
                next += (*match)[static_cast<std::size_t>(digit - '0')].str();
                ++i;
            } else {
                next += c;
            }
        }
        const std::size_t at = static_cast<std::size_t>(match->position());

        out.append(source, copied, at - copied);
        out += next;
        copied = at + static_cast<std::size_t>(match->length());
        if (next != match->str()) this->hit_(Text::toU32(match->str()), Text::toU32(next));
        if (out.size() > 8 * XNOTE_TEXT_LIMIT) throw utils::exception::ErrorException(utils::exception::ExternalCode::ProfilerInvalidRequest, "the replacement makes the text too long");
    }
    out.append(source, copied, std::string::npos);
    this->_text = Text::toU32(out);
}
