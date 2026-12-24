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
##  @file Request.cpp

File Description:
##  Text tool: built-in sets and one request
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/profiler/text/Request.hpp"
#include "xnote/profiler/text/Rules.hpp"
#include "xnote/core/json/Doc.hpp"
#include <functional>
#include <optional>
#include <utility>

using xnote::json::Doc;
using xnote::profiler::text::Rule;

namespace {

constexpr std::string_view SETS = R"json([
{"id":"cleanup","name":{"en":"Clean up a note","fr":"Nettoyer une note"},"group":"general","rules":[{"type":"spelling"},{"type":"punctuation"},{"type":"word","from":"asap","to":"as soon as possible"},{"type":"regex","from":"(\\d{1,2})h(\\d{2})","to":"$1:$2"},{"type":"length","on":false,"value":20}]},
{"id":"formal","name":{"en":"Formal message","fr":"Message soutenu"},"group":"general","rules":[{"type":"spelling"},{"type":"punctuation"},{"type":"tone","value":"formal"},{"type":"length","value":18},{"type":"signature","value":"Kind regards"}]},
{"id":"email","name":{"en":"Email","fr":"E-mail"},"group":"letters","rules":[{"type":"spelling"},{"type":"fuzzy","list":"business","action":"replace"},{"type":"punctuation"},{"type":"length","value":22},{"type":"greeting","value":"Hello,"},{"type":"signature","value":"Best regards"}]},
{"id":"letter","name":{"en":"Formal letter","fr":"Lettre formelle"},"group":"letters","rules":[{"type":"spelling"},{"type":"fuzzy","list":"business","action":"replace"},{"type":"punctuation"},{"type":"tone","value":"formal"},{"type":"emoji","value":"none"},{"type":"length","value":25},{"type":"greeting","value":"Dear Sir or Madam,"},{"type":"signature","value":"Yours faithfully,"}]},
{"id":"instagram","name":{"en":"Instagram","fr":"Instagram"},"group":"social","rules":[{"type":"spelling"},{"type":"punctuation"},{"type":"tone","value":"casual"},{"type":"length","value":12},{"type":"emoji","value":"often","list":["✨"]},{"type":"paragraphs","value":1},{"type":"hashtags","value":"#behindthescenes #update"}]},
{"id":"linkedin","name":{"en":"LinkedIn","fr":"LinkedIn"},"group":"social","rules":[{"type":"spelling"},{"type":"fuzzy","list":"business","action":"flag"},{"type":"punctuation"},{"type":"tone","value":"formal"},{"type":"emoji","value":"none"},{"type":"length","value":18},{"type":"paragraphs","value":2},{"type":"hashtags","value":"#logistics #trade"}]},
{"id":"chat","name":{"en":"Chat","fr":"Discussion"},"group":"social","rules":[{"type":"spelling"},{"type":"tone","value":"casual"},{"type":"word","from":"as soon as possible","to":"asap"},{"type":"emoji","value":"often","list":["🙂"]},{"type":"final"}]}
])json";

[[noreturn]] void refuse(const std::string& rule)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::ProfilerInvalidRequest, rule);
}

std::string text_of(yyjson_mut_val* object, const std::string_view key, const std::string_view fallback = {})
{
    return std::string(Doc::text(object, key).value_or(fallback));
}

std::uint64_t number_of(yyjson_mut_val* object, const std::string_view key)
{
    yyjson_mut_val* value = Doc::member(object, key);

    return yyjson_mut_is_uint(value) ? yyjson_mut_get_uint(value) : 0;
}

std::vector<std::string> texts_of(yyjson_mut_val* object, const std::string_view key)
{
    yyjson_mut_val* list = Doc::member(object, key);
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;
    std::vector<std::string> out;

    if (!yyjson_mut_is_arr(list)) return out;
    yyjson_mut_arr_foreach(list, index, count, item)
        if (yyjson_mut_is_str(item)) out.emplace_back(yyjson_mut_get_str(item), yyjson_mut_get_len(item));
    return out;
}

Rule rule_of(yyjson_mut_val* object)
{
    Rule rule;
    yyjson_mut_val* on = Doc::member(object, "on");
    yyjson_mut_val* threshold = Doc::member(object, "threshold");

    rule.id = text_of(object, "id");
    rule.type = text_of(object, "type");
    rule.from = text_of(object, "from");
    rule.to = text_of(object, "to");
    rule.value = text_of(object, "value");
    rule.list = text_of(object, "list", "business");
    rule.words = text_of(object, "words");
    rule.values = texts_of(object, "list");
    rule.number = static_cast<std::size_t>(number_of(object, "value"));
    if (yyjson_mut_is_num(threshold)) rule.threshold = yyjson_mut_get_num(threshold);
    rule.flag = text_of(object, "action") == "flag";
    rule.on = !yyjson_mut_is_false(on);
    return rule;
}

void add_rules(yyjson_mut_val* list, std::vector<Rule>& out)
{
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    if (!yyjson_mut_is_arr(list)) return;
    yyjson_mut_arr_foreach(list, index, count, item) {
        if (out.size() >= XNOTE_TEXT_RULES) refuse("200 rules at most");
        if (!yyjson_mut_is_obj(item)) refuse("rules holds objects only");
        out.push_back(rule_of(item));
        if (out.back().id.empty()) out.back().id = "r" + std::to_string(out.size());
    }
}

// The rules of a built-in set
void add_set(const std::string& id, std::vector<Rule>& out)
{
    const std::optional<Doc> sets = Doc::parse("{\"sets\":" + std::string(SETS) + "}");
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    if (!sets) refuse("the built-in sets cannot be read");
    yyjson_mut_arr_foreach(Doc::member(sets->root(), "sets"), index, count, item) {
        if (text_of(item, "id") != id) continue;
        add_rules(Doc::member(item, "rules"), out);
        return;
    }
    refuse("unknown set");
}

// The rules of a way of speaking: {formality, vocabulary, sentence, greeting, expressions, typos, emoji, emojiList, signature}
void add_speech(yyjson_mut_val* speech, const bool typos, std::vector<Rule>& out)
{
    const std::function<Rule&(const std::string&, const std::string&)> add = [&out](const std::string& type, const std::string& value) -> Rule& {
        Rule rule;

        rule.id = "style-" + type + "-" + std::to_string(out.size());
        rule.type = type;
        rule.value = value;
        rule.own = true;
        out.push_back(std::move(rule));
        return out.back();
    };
    const std::uint64_t formality = number_of(speech, "formality");
    const std::string sentence = text_of(speech, "sentence");
    const std::string emoji = text_of(speech, "emoji");
    const std::vector<std::string> vocabulary = texts_of(speech, "vocabulary");
    const std::vector<std::string> expressions = texts_of(speech, "expressions");
    yyjson_mut_val* list = Doc::member(speech, "typos");
    yyjson_mut_val* item = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;

    if (formality >= 4) add("tone", "formal");
    else if (formality >= 1 && formality <= 2) add("tone", "casual");
    if (!vocabulary.empty()) add("vocabulary", "").values = vocabulary;
    if (sentence == "short") add("length", "").number = 12;
    if (sentence == "medium") add("length", "").number = 22;
    if (!text_of(speech, "greeting").empty()) add("greeting", text_of(speech, "greeting"));
    if (!expressions.empty()) add("expression", expressions.front());
    if (typos && yyjson_mut_is_arr(list)) {
        yyjson_mut_arr_foreach(list, index, count, item) {
            if (out.size() >= XNOTE_TEXT_RULES) break;
            Rule& rule = add("word", "");

            rule.from = text_of(item, "from");
            rule.to = text_of(item, "to");
        }
    }
    if (emoji == "none") add("emoji", "none");
    if (emoji == "often") add("emoji", "often").values = texts_of(speech, "emojiList");
    if (!text_of(speech, "signature").empty()) add("signature", text_of(speech, "signature"));
}

// ---------- the answer -------- //

yyjson_mut_val* copy(yyjson_mut_doc* doc, const std::string& value)
{
    return yyjson_mut_strncpy(doc, value.data(), value.size());
}

std::string written(const xnote::profiler::text::Result& result)
{
    const std::optional<Doc> doc = Doc::parse("{}");
    yyjson_mut_doc* d = doc->get();
    yyjson_mut_val* hits = yyjson_mut_arr(d);
    yyjson_mut_val* errors = yyjson_mut_arr(d);

    Doc::set(d, doc->root(), "text", copy(d, result.text));
    Doc::set(d, doc->root(), "hits", hits);
    Doc::set(d, doc->root(), "errors", errors);
    for (const xnote::profiler::text::Hit& hit: result.hits) {
        yyjson_mut_val* item = yyjson_mut_arr_add_obj(d, hits);

        Doc::set(d, item, "rule", copy(d, hit.rule));
        Doc::set(d, item, "type", copy(d, hit.type));
        Doc::set(d, item, "before", copy(d, hit.before));
        Doc::set(d, item, "after", copy(d, hit.after));
        Doc::set(d, item, "own", yyjson_mut_bool(d, hit.own));
        if (hit.target.empty()) continue;
        Doc::set(d, item, "target", copy(d, hit.target));
        Doc::set(d, item, "score", yyjson_mut_real(d, hit.score));
        Doc::set(d, item, "distance", yyjson_mut_uint(d, hit.distance));
        Doc::set(d, item, "flag", yyjson_mut_bool(d, hit.flag));
    }
    for (const xnote::profiler::text::RuleError& error: result.errors) {
        yyjson_mut_val* item = yyjson_mut_arr_add_obj(d, errors);

        Doc::set(d, item, "rule", copy(d, error.rule));
        Doc::set(d, item, "message", copy(d, error.message));
    }
    return doc->write();
}

}

std::string_view xnote::profiler::text::builtinSets(void) // xstyle: ignore CPP-SINGLE-STATEMENT (the sets stay in this file)
{
    return SETS;
}

std::string xnote::profiler::text::rewrite(const std::string_view request)
{
    const std::optional<Doc> doc = Doc::parse(request);

    if (!doc) refuse("the request must be an object");
    yyjson_mut_val* root = doc->root();
    const std::string mode = text_of(root, "mode", "both");
    std::vector<Rule> rules;

    if (mode != "correct" && mode != "style" && mode != "both") refuse("mode must be correct, style or both");
    if (!Doc::text(root, "text")) refuse("text is required");
    if (mode != "style") {
        if (Doc::text(root, "set")) add_set(text_of(root, "set"), rules);
        add_rules(Doc::member(root, "rules"), rules);
    }
    // both: corrected first, so the typos of the person are not put back
    if (mode != "correct" && yyjson_mut_is_obj(Doc::member(root, "speech"))) add_speech(Doc::member(root, "speech"), mode == "style", rules);
    return written(xnote::profiler::text::apply(text_of(root, "text"), rules));
}
