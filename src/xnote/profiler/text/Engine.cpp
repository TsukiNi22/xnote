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
##  @file Engine.cpp

File Description:
##  Text tool: run, hits and words
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/profiler/text/Unicode.hpp"
#include "xnote/profiler/text/Engine.hpp"
#include "xnote/search/Text.hpp"
#include <exception>
#include <utility>

using xnote::profiler::text::Engine;
using xnote::search::Text;

namespace text = xnote::profiler::text;

namespace {

bool is_joined(const char32_t c)
{
    return text::isWord(c) || c == U'\'';
}

bool same_word(const std::u32string_view a, const std::u32string_view b)
{
    for (std::size_t i = 0; i < a.size(); ++i)
        if (text::toLower(a[i]) != text::toLower(b[i])) return false;
    return true;
}

}

xnote::profiler::text::Engine::Engine(const std::string_view input):
    _text{Text::toU32(input).substr(0, XNOTE_TEXT_LIMIT)}
{
    // Nothing
}

void xnote::profiler::text::Engine::hit_(const std::u32string_view before, const std::u32string_view after)
{
    this->_result.hits.push_back({this->_rule->id, this->_rule->type, Text::toUtf8(before), Text::toUtf8(after), {}, 0, 0, false, this->_rule->own});
}

void xnote::profiler::text::Engine::splice_(const std::size_t from, const std::size_t length, const std::u32string_view next)
{
    const std::u32string before = this->_text.substr(from, length);

    if (before == next) return;
    this->hit_(before, next);
    this->_text.replace(from, length, next);
}

// The replacement keeps the capital of what it replaces
void xnote::profiler::text::Engine::words_(const std::u32string_view from, const std::u32string_view to)
{
    if (from.empty()) return;
    for (std::size_t at = 0; at + from.size() <= this->_text.size(); ++at) {
        const std::size_t end = at + from.size();

        if ((at > 0 && is_joined(this->_text[at - 1])) || (end < this->_text.size() && is_joined(this->_text[end]))) continue;
        if (!same_word(std::u32string_view(this->_text).substr(at, from.size()), from)) continue;
        std::u32string next(to);

        if (!next.empty() && text::toLower(this->_text[at]) != this->_text[at] && text::toLower(next[0]) == next[0]) next[0] = text::toUpper(next[0]);
        this->splice_(at, from.size(), next);
        at += next.size() > 0 ? next.size() - 1 : 0;
    }
}

// A block on its own paragraph, before or after the text
void xnote::profiler::text::Engine::append_(const std::u32string_view block, const bool before)
{
    this->hit_(U"", block);
    if (before) {
        std::size_t start = 0;

        while (start < this->_text.size() && text::isSpace(this->_text[start]))
            ++start;
        this->_text = std::u32string(block) + U"\n\n" + this->_text.substr(start);
        return;
    }
    while (!this->_text.empty() && text::isSpace(this->_text.back()))
        this->_text.pop_back();
    this->_text += U"\n\n" + std::u32string(block);
}

void xnote::profiler::text::Engine::run(const xnote::profiler::text::Rule& rule)
{
    static const std::pair<std::string_view, void (Engine::*)(void)> RULES[] = {
        {"spelling", &Engine::spelling_}, {"punctuation", &Engine::punctuation_}, {"fuzzy", &Engine::fuzzy_}, {"regex", &Engine::regex_},
        {"tone", &Engine::tone_}, {"length", &Engine::length_}, {"emoji", &Engine::emoji_}, {"greeting", &Engine::greeting_},
        {"paragraphs", &Engine::paragraphs_}, {"hashtags", &Engine::hashtags_}, {"final", &Engine::final_}, {"signature", &Engine::signature_},
        {"expression", &Engine::expression_}, {"vocabulary", &Engine::vocabulary_},
    };

    if (!rule.on) return;
    this->_rule = &rule;
    const std::u32string before = this->_text;
    const std::size_t hits = this->_result.hits.size();

    try {
        if (rule.type == "word") this->words_(Text::toU32(rule.from), Text::toU32(rule.to));
        for (const std::pair<std::string_view, void (Engine::*)(void)>& entry: RULES)
            if (entry.first == rule.type) (this->*entry.second)();
    } catch (const utils::exception::IException& error) {
        this->_text = before;
        this->_result.hits.resize(hits);
        this->_result.errors.push_back({rule.id, error.info()});
    } catch (const std::exception& error) {
        this->_text = before;
        this->_result.hits.resize(hits);
        this->_result.errors.push_back({rule.id, error.what()});
    }
}

xnote::profiler::text::Result xnote::profiler::text::Engine::result(void)
{
    this->_result.text = Text::toUtf8(this->_text);
    return std::move(this->_result);
}

xnote::profiler::text::Result xnote::profiler::text::apply(const std::string_view input, const std::vector<xnote::profiler::text::Rule>& rules)
{
    Engine engine(input);

    for (const xnote::profiler::text::Rule& rule: rules)
        engine.run(rule);
    return engine.result();
}
