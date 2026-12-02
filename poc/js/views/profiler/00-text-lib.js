/* xnote POC - the text tool engine, pure and deterministic (tests/text.test.js): XN.profiler.textLib. No model, no network.
   A rule is {id, type, on, from, to, value}; types: spelling, punctuation, word, regex, tone (formal | casual), length (words per
   sentence), greeting, signature, emoji (none | often), expression, vocabulary. apply(text, rules) -> {text, hits, errors};
   rewrite(text, {mode: "correct" | "style" | "both", rules, speech}) adds the rules of a way of speaking; diff(a, b).
   The rule sets are kept across reloads: loadSets(storage), saveSets(storage, sets), clearSets(storage). */
(function () {
    "use strict";

    const XN = window.XN;
    const pr = XN.profiler = XN.profiler || {};
    const tx = pr.textLib = {};

    tx.LIMIT = 5000;
    tx.TYPES = ["spelling", "punctuation", "word", "regex", "tone", "length", "greeting", "signature"];
    const SPELLING = { teh: "the", arent: "aren't", dont: "don't", isnt: "isn't", doesnt: "doesn't", recieve: "receive", recieved: "received", adress: "address", definately: "definitely", seperate: "separate", occured: "occurred", untill: "until",
        wich: "which", becuase: "because", beleive: "believe", tommorow: "tomorrow", shipement: "shipment", enviroment: "environment", "malgrés": "malgré", parmis: "parmi", dailleurs: "d'ailleurs" };
    const FORMAL = [["can't", "cannot"], ["won't", "will not"], ["don't", "do not"], ["doesn't", "does not"], ["didn't", "did not"], ["isn't", "is not"], ["aren't", "are not"], ["i'm", "I am"],
        ["i'll", "I will"], ["i've", "I have"], ["we're", "we are"], ["we'll", "we will"], ["it's", "it is"], ["that's", "that is"], ["you're", "you are"], ["gonna", "going to"], ["wanna", "want to"], ["yeah", "yes"], ["hi", "hello"]];
    const CASUAL = [["cannot", "can't"], ["will not", "won't"], ["do not", "don't"], ["does not", "doesn't"], ["did not", "didn't"], ["is not", "isn't"], ["are not", "aren't"], ["i am", "I'm"],
        ["i will", "I'll"], ["i have", "I've"], ["we are", "we're"], ["we will", "we'll"], ["it is", "it's"], ["that is", "that's"], ["you are", "you're"], ["hello", "hi"]];
    /* a word of the person's vocabulary replaces the plain ones */
    const SYNONYMS = { consignment: ["shipment", "package"], paperwork: ["documents", "papers"], schedule: ["timetable", "planning"], kindly: ["please"], vessel: ["boat", "ship"], berth: ["dock"] };
    const LOWERABLE = ["The", "We", "It", "This", "That", "There", "Please", "You", "Our", "Your", "A", "An"];

    function esc(text) { return String(text).replace(/[.*+?^${}()|[\]\\]/g, "\\$&"); }
    function words(from) { return new RegExp("(^|[^\\p{L}\\p{N}_'])(" + esc(from) + ")(?![\\p{L}\\p{N}_'])", "giu"); }
    /* the replacement keeps the capital of what it replaces */
    function like(model, text) {
        return model.charAt(0) !== model.charAt(0).toLowerCase() && text.charAt(0) === text.charAt(0).toLowerCase() ? text.charAt(0).toUpperCase() + text.slice(1) : text;
    }
    function replaceWords(text, from, to, hit) {
        return text.replace(words(from), function (all, before, found) {
            const next = like(found, to);
            if (next !== found) { hit(found, next); }
            return before + next;
        });
    }
    function sub(text, re, to, hit) {
        return text.replace(re, function () {
            const args = Array.prototype.slice.call(arguments);
            const found = args[0];
            const next = typeof to === "function" ? to.apply(null, args) : to;
            if (next !== found) { hit(found, next); }
            return next;
        });
    }

    const APPLY = {
        spelling: function (text, rule, hit) {
            Object.keys(SPELLING).forEach(function (bad) { text = replaceWords(text, bad, SPELLING[bad], hit); });
            return text;
        },
        punctuation: function (text, rule, hit) {
            text = sub(text, /([^\n ]) {2,}/g, function (all, c) { return c + " "; }, hit);
            text = sub(text, / +([,.])/g, function (all, c) { return c; }, hit);
            text = sub(text, /([!?])\1+/g, function (all, c) { return c; }, hit);
            text = sub(text, /([,;])(?=\p{L})/gu, function (all, c) { return c + " "; }, hit);
            text = sub(text, /(^|[.!?]\s+|\n)(\p{Ll})/gu, function (all, before, c) { return before + c.toUpperCase(); }, hit);
            return sub(text, /(^|[^\p{L}])i(?=$|[^\p{L}'’.])/gu, function (all, before) { return before + "I"; }, hit);
        },
        word: function (text, rule, hit) { return rule.from ? replaceWords(text, rule.from, rule.to || "", hit) : text; },
        regex: function (text, rule, hit) {
            if (!rule.from) { return text; }
            const re = new RegExp(rule.from, "gu");
            return text.replace(re, function () {
                const args = Array.prototype.slice.call(arguments);
                const next = String(rule.to || "").replace(/\$(\d)/g, function (all, n) { return args[Number(n)] === undefined ? "" : args[Number(n)]; });
                if (next !== args[0]) { hit(args[0], next); }
                return next;
            });
        },
        tone: function (text, rule, hit) {
            (rule.value === "casual" ? CASUAL : FORMAL).forEach(function (pair) { text = replaceWords(text.replace(/’/g, "'"), pair[0], pair[1], hit); });
            return text;
        },
        /* a sentence over the limit is cut at "; ", ", and " or ", but " */
        length: function (text, rule, hit) {
            const max = Math.max(5, Number(rule.value) || 20);
            return text.replace(/[^.!?\n]+[.!?]?/g, function (sentence) {
                if (sentence.trim().split(/\s+/).length <= max) { return sentence; }
                return sentence.replace(/(;\s+|,\s+and\s+|,\s+but\s+)(\p{L})/gu, function (all, joint, c) {
                    const start = /but/.test(joint) ? "But " + c : c.toUpperCase();
                    hit(joint.trim() + " " + c, ". " + start);
                    return ". " + start;
                });
            });
        },
        greeting: function (text, rule, hit) {
            const greeting = String(rule.value || "").trim();
            if (!greeting || !text.trim()) { return text; }
            if (/^\s*(hello|hi|hey|dear|bonjour|salut)\b/i.test(text) || text.trim().indexOf(greeting) === 0) { return text; }
            hit("", greeting);
            return greeting + "\n\n" + text.replace(/^\s+/, "");
        },
        signature: function (text, rule, hit) {
            const sign = String(rule.value || "").trim();
            if (!sign || !text.trim() || text.indexOf(sign) >= 0) { return text; }
            hit("", sign);
            return text.replace(/\s+$/, "") + "\n\n" + sign;
        },
        emoji: function (text, rule, hit) {
            if (rule.value === "none") { return sub(text, / ?\p{Extended_Pictographic}️?/gu, "", hit); }
            const list = rule.list || [];
            if (!list.length || /\p{Extended_Pictographic}/u.test(text) || !text.trim()) { return text; }
            const next = text.replace(/\s+$/, "") + " " + list[0];
            hit("", list[0]);
            return next;
        },
        expression: function (text, rule, hit) {
            const phrase = String(rule.value || "").trim();
            if (!phrase || !/,$/.test(phrase) || !text.trim() || text.indexOf(phrase) >= 0) { return text; }
            /* before the first sentence of the body (after a greeting line) */
            const at = /^(\s*(?:hello|hi|hey|dear|bonjour|salut)\b[^\n]*\n+)/i.exec(text);
            const head = at ? at[1] : "";
            let body = text.slice(head.length);
            const first = /^\p{L}+/u.exec(body);
            if (first && LOWERABLE.indexOf(first[0]) >= 0) { body = body.charAt(0).toLowerCase() + body.slice(1); }
            hit("", phrase);
            return head + phrase + " " + body;
        },
        vocabulary: function (text, rule, hit) {
            (rule.list || []).forEach(function (word) { (SYNONYMS[word] || []).forEach(function (plain) { text = replaceWords(text, plain, word, hit); }); });
            return text;
        },
    };

    tx.apply = function (input, rules) {
        let text = String(input || "").slice(0, tx.LIMIT);
        const hits = [];
        const errors = [];
        (rules || []).forEach(function (rule) {
            if (rule.on === false || !APPLY[rule.type]) { return; }
            try {
                text = APPLY[rule.type](text, rule, function (before, after) { hits.push({ rule: rule.id, type: rule.type, before: before, after: after, own: !!rule.own }); });
            } catch (e) { errors.push({ rule: rule.id, message: e.message }); }
        });
        return { text: text, hits: hits, errors: errors };
    };
    /* the rules of a way of speaking (XN.profiler.profile speech); opts.typos: false keeps the person's typos out */
    tx.styleRules = function (speech, opts) {
        const o = opts || {};
        const sp = speech || {};
        const out = [];
        function add(type, extra) { out.push(Object.assign({ id: "style-" + type + "-" + out.length, type: type, on: true, own: true }, extra)); }
        if (sp.formality >= 4) { add("tone", { value: "formal" }); } else if (sp.formality <= 2) { add("tone", { value: "casual" }); }
        if (sp.vocabulary && sp.vocabulary.length) { add("vocabulary", { list: sp.vocabulary }); }
        if (sp.sentence === "short") { add("length", { value: 12 }); } else if (sp.sentence === "medium") { add("length", { value: 22 }); }
        if (sp.greeting) { add("greeting", { value: sp.greeting }); }
        if (sp.expressions && sp.expressions[0]) { add("expression", { value: sp.expressions[0] }); }
        if (o.typos !== false) { (sp.typos || []).forEach(function (t) { add("word", { from: t.from, to: t.to }); }); }
        if (sp.emoji === "none") { add("emoji", { value: "none" }); } else if (sp.emoji === "often") { add("emoji", { value: "often", list: sp.emojiList }); }
        if (sp.signature) { add("signature", { value: sp.signature }); }
        return out;
    };
    tx.rewrite = function (input, opts) {
        const mode = opts.mode || "both";
        let rules = [];
        if (mode !== "style") { rules = rules.concat(opts.rules || []); }
        /* "both": corrected first, so the person's typos are not put back */
        if (mode !== "correct") { rules = rules.concat(tx.styleRules(opts.speech, { typos: mode === "style" })); }
        return tx.apply(input, rules);
    };

    /* word level diff (longest common subsequence): [{op: "same" | "del" | "add", text}] */
    tx.diff = function (a, b) {
        const split = function (s) { return String(s).match(/\s+|[\p{L}\p{N}_'’]+|[^\s\p{L}\p{N}_'’]/gu) || []; };
        const x = split(a);
        const y = split(b);
        const w = y.length + 1;
        const len = new Int32Array((x.length + 1) * w);
        for (let i = x.length - 1; i >= 0; i -= 1) {
            for (let j = y.length - 1; j >= 0; j -= 1) {
                len[i * w + j] = x[i] === y[j] ? len[(i + 1) * w + j + 1] + 1 : Math.max(len[(i + 1) * w + j], len[i * w + j + 1]);
            }
        }
        const out = [];
        let dels = "";
        let adds = "";
        function flush() {
            if (dels) { out.push({ op: "del", text: dels }); }
            if (adds) { out.push({ op: "add", text: adds }); }
            dels = "";
            adds = "";
        }
        function same(t) {
            flush();
            const last = out[out.length - 1];
            if (last && last.op === "same") { last.text += t; } else { out.push({ op: "same", text: t }); }
        }
        let i = 0;
        let j = 0;
        while (i < x.length || j < y.length) {
            if (i < x.length && j < y.length && x[i] === y[j]) {
                /* a lone space between two changes stays inside them */
                if (/^ +$/.test(x[i]) && (dels || adds) && !(i + 1 < x.length && j + 1 < y.length && x[i + 1] === y[j + 1])) { dels += x[i]; adds += y[j]; } else { same(x[i]); }
                i += 1;
                j += 1;
            } else if (j >= y.length || (i < x.length && len[(i + 1) * w + j] >= len[i * w + j + 1])) { dels += x[i]; i += 1; } else { adds += y[j]; j += 1; }
        }
        flush();
        return out;
    };

    tx.defaultSets = function () {
        return [
            { id: "cleanup", name: { en: "Clean up a note", fr: "Nettoyer une note" }, rules: [
                { id: "r1", type: "spelling", on: true }, { id: "r2", type: "punctuation", on: true }, { id: "r3", type: "word", on: true, from: "asap", to: "as soon as possible" },
                { id: "r4", type: "regex", on: true, from: "(\\d{1,2})h(\\d{2})", to: "$1:$2" }, { id: "r5", type: "length", on: false, value: 20 }] },
            { id: "formal", name: { en: "Formal message", fr: "Message soutenu" }, rules: [
                { id: "r1", type: "spelling", on: true }, { id: "r2", type: "tone", on: true, value: "formal" }, { id: "r3", type: "punctuation", on: true }, { id: "r4", type: "length", on: true, value: 18 },
                { id: "r5", type: "signature", on: true, value: "Kind regards" }] },
        ];
    };
    /* in localStorage like the preferences (try / catch: file:// may refuse it); anything unreadable gives the default sets */
    tx.STORE = "xnote-poc-text-rules";
    function validSet(set) {
        return !!set && typeof set.id === "string" && !!set.name && Array.isArray(set.rules)
            && set.rules.every(function (r) { return !!r && typeof r.id === "string" && tx.TYPES.indexOf(r.type) >= 0; });
    }
    tx.loadSets = function (storage) {
        try {
            const saved = JSON.parse(storage.getItem(tx.STORE) || "null");
            if (Array.isArray(saved) && saved.length && saved.every(validSet)) { return saved; }
        } catch (e) { /* no storage, or not ours */ }
        return tx.defaultSets();
    };
    tx.saveSets = function (storage, sets) { try { storage.setItem(tx.STORE, JSON.stringify(sets)); } catch (e) { /* kept in memory only */ } };
    tx.clearSets = function (storage) { try { storage.removeItem(tx.STORE); } catch (e) { /* nothing stored */ } };
    tx.SAMPLE = "the shipment documents arent ready , i can't recieve teh papers before 18h30!!  we will check the timetable asap and it is seperate from the other file.";
})();
