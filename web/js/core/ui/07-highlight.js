/* xnote POC - tiny syntax highlighter. XN.hl.highlight(code, lang) -> HTML string (escaped, spans .tok-*).
   Languages: js ts python bash cpp c rust json sql css html yaml (others: plain). Not a parser: ordered sticky regexes. */
(function () {
    "use strict";

    const XN = window.XN;
    const esc = XN.util.esc;

    function words(list) { return new RegExp("(?:" + list.split(" ").join("|") + ")\\b", "y"); }

    const NUM = ["n", /(?:0x[\da-f]+|\d+(?:\.\d+)?(?:e[+-]?\d+)?)\b/iy];
    const FUNC = ["f", /[A-Za-z_$][\w$]*(?=\s*\()/y];
    const IDENT = ["i", /[A-Za-z_$][\w$]*/y];
    const SPACE = ["w", /\s+/y];
    const PUNCT = ["p", /[{}()[\];,.:<>=+\-*/%!&|^~?@#\\]/y];
    const SLASH = ["c", /\/\/[^\n]*|\/\*[\s\S]*?(?:\*\/|$)/y];
    const HASH = ["c", /#[^\n]*/y];
    const DQ = ["s", /"(?:\\.|[^"\\\n])*"?/y];
    const SQ = ["s", /'(?:\\.|[^'\\\n])*'?/y];
    const BT = ["s", /`(?:\\.|[^`\\])*`?/y];

    const JS_KW = words("const let var function return if else for while do switch case break continue new this class extends import from export default async await try catch finally throw typeof instanceof in of null undefined true false interface type enum implements public private readonly static void yield");
    const LANGS = {
        js: [SLASH, DQ, SQ, BT, ["k", JS_KW], NUM, FUNC, IDENT, SPACE, PUNCT],
        python: [HASH, ["s", /(?:"""[\s\S]*?(?:"""|$)|'''[\s\S]*?(?:'''|$))/y], DQ, SQ,
            ["k", words("def class return if elif else for while in not and or is import from as with try except finally raise lambda None True False pass break continue yield async await global")], NUM, FUNC, IDENT, SPACE, PUNCT],
        bash: [HASH, DQ, SQ, ["t", /\$[A-Za-z_]\w*|\$\{[^}]*\}|\$\(/y],
            ["k", words("if then else elif fi for while do done case esac in function return exit local export set echo cd source")], ["n", /--?[A-Za-z][\w-]*/y], NUM, FUNC, IDENT, SPACE, PUNCT],
        cpp: [SLASH, ["t", /#\s*\w+/y], DQ, SQ,
            ["k", words("auto const constexpr static inline virtual override class struct enum namespace template typename using return if else for while do switch case break continue new delete this public private protected void int char bool float double long unsigned nullptr true false try catch throw noexcept explicit operator")],
            ["t", /\b(?:std|size_t|string|vector|map|unique_ptr|shared_ptr|uint\d+_t|int\d+_t)\b/y], NUM, FUNC, IDENT, SPACE, PUNCT],
        rust: [SLASH, DQ, ["s", /'(?:\\.|[^'\\])'/y],
            ["k", words("fn let mut pub struct enum impl trait use mod crate self Self match if else for while loop in return const static ref move async await where as unsafe true false")],
            ["t", /\b(?:u8|u16|u32|u64|usize|i8|i16|i32|i64|isize|f32|f64|bool|str|String|Vec|Option|Result|Box)\b/y], NUM, ["f", /[A-Za-z_]\w*!?(?=\s*\()/y], IDENT, SPACE, PUNCT],
        json: [DQ, ["k", /\b(?:true|false|null)\b/y], NUM, SPACE, PUNCT],
        sql: [["c", /--[^\n]*|\/\*[\s\S]*?(?:\*\/|$)/y], SQ, DQ,
            ["k", /\b(?:select|from|where|group|by|order|having|insert|into|values|update|set|delete|create|table|index|join|left|right|inner|outer|on|as|and|or|not|null|limit|offset|distinct|count|sum|avg|max|min|primary|key|references|default|union|with|case|when|then|else|end|desc|asc|like|in|is|between|exists)\b/iy], NUM, FUNC, IDENT, SPACE, PUNCT],
        css: [["c", /\/\*[\s\S]*?(?:\*\/|$)/y], DQ, SQ, ["t", /[.#][\w-]+/y], ["k", /@[\w-]+/y], ["n", /#[\da-f]{3,8}\b|-?\d+(?:\.\d+)?(?:px|em|rem|%|vh|vw|s|ms)?/iy], ["f", /[\w-]+(?=\s*:)/y], ["i", /[\w-]+/y], SPACE, PUNCT],
        html: [["c", /<!--[\s\S]*?(?:-->|$)/y], DQ, SQ, ["k", /<\/?[A-Za-z][\w-]*/y], ["t", /[\w:-]+(?==)/y], ["p", /\/?>/y], ["i", /[^<>"'\s=]+/y], SPACE, PUNCT],
        yaml: [HASH, DQ, SQ, ["f", /[\w.-]+(?=\s*:)/y], ["k", /\b(?:true|false|null|yes|no)\b/y], NUM, IDENT, SPACE, PUNCT],
    };
    LANGS.ts = LANGS.js;
    LANGS.javascript = LANGS.js;
    LANGS.typescript = LANGS.js;
    LANGS.py = LANGS.python;
    LANGS.sh = LANGS.bash;
    LANGS.shell = LANGS.bash;
    LANGS.zsh = LANGS.bash;
    LANGS.c = LANGS.cpp;
    LANGS["c++"] = LANGS.cpp;
    LANGS.hpp = LANGS.cpp;
    LANGS.rs = LANGS.rust;
    LANGS.xml = LANGS.html;
    LANGS.yml = LANGS.yaml;
    LANGS.toml = LANGS.yaml;

    function highlight(code, lang) {
        const rules = LANGS[String(lang || "").toLowerCase()];
        if (!rules) { return esc(code); }
        let out = "";
        let pos = 0;
        while (pos < code.length) {
            let hit = false;
            for (let i = 0; i < rules.length; i += 1) {
                const rule = rules[i];
                rule[1].lastIndex = pos;
                const m = rule[1].exec(code);
                if (m && m[0].length) {
                    out += (rule[0] === "i" || rule[0] === "w") ? esc(m[0]) : "<span class='tok-" + rule[0] + "'>" + esc(m[0]) + "</span>";
                    pos += m[0].length;
                    hit = true;
                    break;
                }
            }
            if (!hit) { out += esc(code[pos]); pos += 1; }
        }
        return out;
    }
    XN.hl = {
        highlight: highlight,
        languages: function () { return ["js", "ts", "python", "bash", "cpp", "c", "rust", "json", "sql", "css", "html", "yaml"]; },
    };
})();
