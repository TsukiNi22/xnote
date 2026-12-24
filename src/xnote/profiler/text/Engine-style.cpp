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
##  @file Engine-style.cpp

File Description:
##  Text tool: tone, length, emoji and message rules
\**************************************************************/

#include "xnote/profiler/text/Unicode.hpp"
#include "xnote/profiler/text/Engine.hpp"
#include "xnote/search/Text.hpp"
#include <algorithm>
#include <utility>
#include <array>

using xnote::search::Text;

namespace text = xnote::profiler::text;

namespace {

using Pair = std::pair<std::u32string_view, std::u32string_view>;

constexpr std::array<Pair, 18> FORMAL = {{
    {U"can't", U"cannot"}, {U"won't", U"will not"}, {U"don't", U"do not"}, {U"doesn't", U"does not"}, {U"didn't", U"did not"}, {U"isn't", U"is not"},
    {U"aren't", U"are not"}, {U"i'm", U"I am"}, {U"i'll", U"I will"}, {U"i've", U"I have"}, {U"we're", U"we are"}, {U"we'll", U"we will"},
    {U"it's", U"it is"}, {U"that's", U"that is"}, {U"you're", U"you are"}, {U"gonna", U"going to"}, {U"wanna", U"want to"}, {U"yeah", U"yes"},
}};

constexpr std::array<Pair, 15> CASUAL = {{
    {U"cannot", U"can't"}, {U"will not", U"won't"}, {U"do not", U"don't"}, {U"does not", U"doesn't"}, {U"did not", U"didn't"}, {U"is not", U"isn't"},
    {U"are not", U"aren't"}, {U"i am", U"I'm"}, {U"i will", U"I'll"}, {U"i have", U"I've"}, {U"we are", U"we're"}, {U"we will", U"we'll"},
    {U"it is", U"it's"}, {U"that is", U"that's"}, {U"you are", U"you're"},
}};

/* a word of the person's vocabulary replaces the plain ones */
constexpr std::array<Pair, 9> SYNONYMS = {{
    {U"consignment", U"shipment"}, {U"consignment", U"package"}, {U"paperwork", U"documents"}, {U"paperwork", U"papers"}, {U"schedule", U"timetable"},
    {U"schedule", U"planning"}, {U"kindly", U"please"}, {U"vessel", U"boat"}, {U"berth", U"dock"},
}};

constexpr std::array<std::u32string_view, 6> GREETINGS = {U"hello", U"hi", U"hey", U"dear", U"bonjour", U"salut"};
constexpr std::array<std::u32string_view, 12> LOWERABLE = {U"The", U"We", U"It", U"This", U"That", U"There", U"Please", U"You", U"Our", U"Your", U"A", U"An"};

std::u32string trimmed(const std::string& value)
{
    std::u32string out = Text::toU32(value);
    std::size_t start = 0;

    while (!out.empty() && text::isSpace(out.back()))
        out.pop_back();
    while (start < out.size() && text::isSpace(out[start]))
        ++start;
    return out.substr(start);
}

std::size_t skip_spaces(const std::u32string_view value, std::size_t at)
{
    while (at < value.size() && text::isSpace(value[at]))
        ++at;
    return at;
}

bool starts_greeting(const std::u32string_view value)
{
    const std::size_t start = skip_spaces(value, 0);

    for (const std::u32string_view word: GREETINGS) {
        const std::size_t end = start + word.size();

        if (end > value.size() || (end < value.size() && text::isWord(value[end]))) continue;
        if (std::equal(word.begin(), word.end(), value.begin() + static_cast<std::ptrdiff_t>(start), [](const char32_t a, const char32_t b) {return a == text::toLower(b);})) return true;
    }
    return false;
}

bool is_end(const char32_t c)
{
    return c == U'.' || c == U'!' || c == U'?';
}

// The sentences of a line, each with the spaces that follow it; what has no letter stays with the one before
std::vector<std::u32string> sentences_of(const std::u32string_view line)
{
    std::vector<std::u32string> out;
    std::size_t start = 0;

    for (std::size_t i = 0; i < line.size(); ++i) {
        if (i + 1 < line.size() && (!is_end(line[i]) || !text::isSpace(line[i + 1]))) continue;
        const std::size_t end = skip_spaces(line, i + 1);
        const std::u32string part(line.substr(start, end - start));

        if (!out.empty() && std::none_of(part.begin(), part.end(), [](const char32_t c) {return text::isLetter(c) || text::isDigit(c);})) out.back() += part;
        else out.push_back(part);
        start = end;
        i = end - 1;
    }
    return out;
}

// The joint a long sentence can be cut at: "; ", ", and " or ", but " before a letter; 0 when there is none at `at`
std::size_t joint_at(const std::u32string_view value, const std::size_t at, bool& but)
{
    but = false;
    if (value[at] != U';' && value[at] != U',') return 0;
    std::size_t end = skip_spaces(value, at + 1);

    if (end == at + 1) return 0;
    if (value[at] == U',') {
        const std::u32string_view word = value.substr(end, 3);

        if (word != U"and" && word != U"but") return 0;
        but = word == U"but";
        end = skip_spaces(value, end + 3);
        if (end == skip_spaces(value, at + 1) + 3) return 0;
    }
    return end < value.size() && text::isLetter(value[end]) ? end - at : 0;
}

std::size_t word_count(const std::u32string_view value)
{
    std::size_t count = 0;

    for (std::size_t i = 0; i < value.size(); ++i)
        if (!text::isSpace(value[i]) && (i == 0 || text::isSpace(value[i - 1]))) ++count;
    return count;
}

}

void xnote::profiler::text::Engine::tone_(void)
{
    std::replace(this->_text.begin(), this->_text.end(), char32_t(0x2019), U'\'');
    if (this->_rule->value == "casual") {
        for (const Pair& pair: CASUAL)
            this->words_(pair.first, pair.second);
        this->words_(U"hello", U"hi");
        return;
    }
    for (const Pair& pair: FORMAL)
        this->words_(pair.first, pair.second);
    this->words_(U"hi", U"hello");
}

// A sentence over the limit is cut at its joints
void xnote::profiler::text::Engine::length_(void)
{
    const std::size_t max = std::max<std::size_t>(5, this->_rule->number == 0 ? 20 : this->_rule->number);

    for (std::size_t start = 0; start < this->_text.size();) {
        std::size_t end = start;

        while (end < this->_text.size() && !is_end(this->_text[end]) && this->_text[end] != U'\n')
            ++end;
        if (word_count(std::u32string_view(this->_text).substr(start, end - start)) > max) {
            for (std::size_t at = start; at < end; ++at) {
                bool but = false;
                const std::size_t length = joint_at(this->_text, at, but);

                if (length == 0) continue;
                const std::u32string before = this->_text.substr(at, length + 1);
                const std::u32string next = but ? U". But " + std::u32string(1, this->_text[at + length]) : U". " + std::u32string(1, text::toUpper(this->_text[at + length]));

                this->hit_(before, next);
                this->_text.replace(at, length + 1, next);
                end = end + next.size() - before.size();
                at += next.size() - 1;
            }
        }
        start = end + 1;
    }
}

void xnote::profiler::text::Engine::emoji_(void)
{
    if (this->_rule->value == "none") {
        for (std::size_t i = 0; i < this->_text.size(); ++i) {
            const std::size_t space = this->_text[i] == U' ' && i + 1 < this->_text.size() && text::isEmoji(this->_text[i + 1]) ? 1 : 0;
            std::size_t end = i + space;

            while (end < this->_text.size() && (text::isEmoji(this->_text[end]) || this->_text[end] == 0x200D))
                ++end;
            if (end > i + space) this->splice_(i, end - i, U"");
        }
        return;
    }
    const std::u32string mark = Text::toU32(this->_rule->values.empty() ? std::string_view("🙂") : std::string_view(this->_rule->values.front()));

    if (mark.empty() || std::all_of(this->_text.begin(), this->_text.end(), text::isSpace) || std::any_of(this->_text.begin(), this->_text.end(), text::isEmoji)) return;
    while (!this->_text.empty() && text::isSpace(this->_text.back()))
        this->_text.pop_back();
    this->hit_(U"", mark);
    this->_text += U" " + mark;
}

void xnote::profiler::text::Engine::greeting_(void)
{
    const std::u32string greeting = trimmed(this->_rule->value);
    const std::size_t start = skip_spaces(this->_text, 0);

    if (greeting.empty() || start == this->_text.size() || starts_greeting(this->_text) || std::u32string_view(this->_text).substr(start).starts_with(greeting)) return;
    this->append_(greeting, true);
}

void xnote::profiler::text::Engine::signature_(void)
{
    const std::u32string sign = trimmed(this->_rule->value);

    if (sign.empty() || skip_spaces(this->_text, 0) == this->_text.size() || this->_text.find(sign) != std::u32string::npos) return;
    this->append_(sign, false);
}

void xnote::profiler::text::Engine::hashtags_(void)
{
    const std::u32string tags = trimmed(this->_rule->value);

    if (tags.empty() || skip_spaces(this->_text, 0) == this->_text.size()) return;
    for (std::size_t i = 0; i + 1 < this->_text.size(); ++i)
        if (this->_text[i] == U'#' && text::isLetter(this->_text[i + 1]) && (i == 0 || text::isSpace(this->_text[i - 1]))) return;
    this->append_(tags, false);
}

// No full stop at the very end (emojis may follow it)
void xnote::profiler::text::Engine::final_(void)
{
    std::size_t at = this->_text.size();

    while (at > 0 && (text::isSpace(this->_text[at - 1]) || text::isEmoji(this->_text[at - 1])))
        --at;
    if (at >= 2 && this->_text[at - 1] == U'.' && this->_text[at - 2] != U'.' && this->_text[at - 2] != U'\n') this->splice_(at - 1, 1, U"");
}

// A blank line every `number` sentences, in the lines holding more
void xnote::profiler::text::Engine::paragraphs_(void)
{
    const std::size_t size = this->_rule->number == 0 ? 2 : this->_rule->number;
    std::u32string out;

    for (std::size_t start = 0; start <= this->_text.size();) {
        const std::size_t end = std::min(this->_text.find(U'\n', start), this->_text.size());
        const std::u32string line = this->_text.substr(start, end - start);
        const std::vector<std::u32string> sentences = sentences_of(line);

        if (sentences.size() <= size) {
            out += line;
        } else {
            for (std::size_t i = 0; i < sentences.size(); ++i) {
                if (i != 0 && i % size == 0) {
                    while (!out.empty() && text::isSpace(out.back()))
                        out.pop_back();
                    out += U"\n\n";
                    this->hit_(U" ", U"\n\n");
                }
                out += sentences[i];
            }
        }
        if (end < this->_text.size()) out += U'\n';
        start = end + 1;
    }
    this->_text = out;
}

// Before the first sentence of the body, after a greeting line
void xnote::profiler::text::Engine::expression_(void)
{
    const std::u32string phrase = trimmed(this->_rule->value);
    std::size_t at = 0;

    if (phrase.empty() || phrase.back() != U',' || skip_spaces(this->_text, 0) == this->_text.size() || this->_text.find(phrase) != std::u32string::npos) return;
    if (starts_greeting(this->_text)) {
        const std::size_t line = this->_text.find(U'\n', skip_spaces(this->_text, 0));

        at = line == std::u32string::npos ? 0 : line;
        while (at > 0 && at < this->_text.size() && this->_text[at] == U'\n')
            ++at;
    }
    std::size_t end = at;

    while (end < this->_text.size() && text::isLetter(this->_text[end]))
        ++end;
    if (std::find(LOWERABLE.begin(), LOWERABLE.end(), std::u32string_view(this->_text).substr(at, end - at)) != LOWERABLE.end()) this->_text[at] = text::toLower(this->_text[at]);
    this->hit_(U"", phrase);
    this->_text.insert(at, phrase + U" ");
}

void xnote::profiler::text::Engine::vocabulary_(void)
{
    for (const std::string& word: this->_rule->values)
        for (const Pair& pair: SYNONYMS)
            if (Text::toU32(word) == pair.first) this->words_(pair.second, pair.first);
}
