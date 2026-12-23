/* xnote POC - the text tool engine, pure and deterministic (tests/profiler/text.test.js): XN.profiler.textLib. No model, no network.
   A rule is {id, type, on, from, to, value}; types: spelling, punctuation, fuzzy, word, regex, tone (formal | casual), length (words
   per sentence), emoji (none | often), greeting, paragraphs (sentences each), hashtags, final (no last full stop), signature, and for
   a way of speaking only: expression, vocabulary. A fuzzy rule is {list: "business" | "names" | "custom", words, action: "replace" |
   "flag", threshold (%)}: the words close to a target of the list (c2dmp-hsm through XN.search) are replaced or only flagged.
   apply(text, rules) -> {text, hits, errors}; rewrite(text, {mode: "correct" | "style" | "both", rules, speech}) adds the rules of a
   way of speaking; diff(a, b); category(type), sortRules(rules), example(rule) -> {before, after, flag} | null.
   A set is {id, name, group, rules}; groups(sets), newSet, duplicateSet, removeSet, moveGroup. The sets are kept across reloads:
   loadSets(storage), saveSets(storage, sets), clearSets(storage). */
(function () {
    "use strict";

    const XN = window.XN;
    const pr = XN.profiler = XN.profiler || {};
    const tx = pr.textLib = {};

    tx.LIMIT = 5000;
    /* the rules by category, in the order they run */
    tx.CATEGORIES = [{ key: "correct", types: ["spelling", "fuzzy", "punctuation"] }, { key: "words", types: ["word", "regex"] },
        { key: "style", types: ["tone", "length", "emoji"] }, { key: "message", types: ["greeting", "paragraphs", "hashtags", "final", "signature"] }];
    tx.TYPES = tx.CATEGORIES.reduce(function (all, c) { return all.concat(c.types); }, []);
    tx.THRESHOLD = 38;
    tx.LISTS = {
        business: ["address", "attachment", "available", "confirm", "consignment", "definitely", "delivery", "document", "invoice", "meeting", "necessary", "paperwork", "receive", "schedule", "separate", "shipment", "signature", "timetable", "warehouse"],
        names: ["Carvalho", "Elena", "Heron", "Lindqvist", "Logistics", "Marlowe", "Northgate", "Tidewater"],
    };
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

    /* "word" or "target => replacement", one per line or separated by commas */
    function parseTargets(text) {
        return String(text || "").split(/[\n,;]+/).map(function (line) {
            const parts = line.split(/=>|=/);
            const word = parts[0].trim();
            return { word: word, to: parts.length > 1 ? parts.slice(1).join("=").trim() : word };
        }).filter(function (t) { return t.word && !/\s/.test(t.word) && t.to; });
    }
    tx.targets = function (rule) {
        if (rule.list === "custom") { return parseTargets(rule.words); }
        return (tx.LISTS[rule.list] || tx.LISTS.business).map(function (w) { return { word: w, to: w }; });
    };
    function plural(a, b) { return a === b + "s" || a === b + "es" || b === a + "s" || b === a + "es"; }
    /* the target a word is close to: {target, to, score 0..1, distance} | null. A word of the list is never "close" to another; a
       typo keeps its first letter, about its length, and a plural is not a typo */
    tx.near = function (word, targets, threshold) {
        const low = word.toLowerCase();
        const same = targets.filter(function (t) { return t.word.toLowerCase() === low; })[0];
        if (same) { return same.to.toLowerCase() === low ? null : { target: same.word, to: same.to, score: 1, distance: XN.c2dmp.distance(word, same.word) }; }
        if (word.length < 4 || /\d/.test(word)) { return null; }
        const norm = XN.search.normalize(word);
        const min = (Number(threshold) || tx.THRESHOLD) / 100;
        let best = null;
        targets.forEach(function (t) {
            const goal = XN.search.normalize(t.word);
            if (Math.abs(goal.length - norm.length) > 2 || goal.charAt(0) !== norm.charAt(0) || plural(norm, goal)) { return; }
            const score = norm === goal ? 1 : XN.search.similarity(word, t.word);
            if (score >= min && (!best || score > best.score)) { best = { target: t.word, to: t.to, score: score, distance: XN.c2dmp.distance(word, t.word) }; }
        });
        return best;
    };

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
        fuzzy: function (text, rule, hit) {
            const targets = tx.targets(rule);
            /* addresses, links, tags and file names are left alone */
            return text.replace(/\S+/g, function (chunk) {
                if (/@|:\/\/|[\p{L}\p{N}]\.[\p{L}\p{N}]|^[#\/]/u.test(chunk)) { return chunk; }
                return chunk.replace(/[\p{L}\p{N}_]+/gu, function (word) {
                    const found = tx.near(word, targets, rule.threshold);
                    if (!found) { return word; }
                    const next = like(word, found.to);
                    const extra = { target: found.target, score: found.score, distance: found.distance };
                    if (rule.action === "flag") { hit(word, next, Object.assign({ flag: true }, extra)); return word; }
                    if (next !== word) { hit(word, next, extra); }
                    return next;
                });
            });
        },
        /* a blank line every `value` sentences, in the lines holding more */
        paragraphs: function (text, rule, hit) {
            const size = Math.max(1, Number(rule.value) || 2);
            return text.split("\n").map(function (line) {
                /* what follows the last sentence without a letter (an emoji) stays with it */
                const sentences = (line.match(/.+?(?:[.!?]+(?=\s|$)|$)\s*/g) || []).reduce(function (all, part) {
                    if (all.length && !/[\p{L}\p{N}]/u.test(part)) { all[all.length - 1] += part; } else { all.push(part); }
                    return all;
                }, []);
                if (sentences.length <= size) { return line; }
                const blocks = [];
                for (let i = 0; i < sentences.length; i += size) { blocks.push(sentences.slice(i, i + size).join("").trim()); }
                for (let i = 1; i < blocks.length; i += 1) { hit(" ", "\n\n"); }
                return blocks.join("\n\n");
            }).join("\n");
        },
        hashtags: function (text, rule, hit) {
            const tags = String(rule.value || "").trim();
            if (!tags || !text.trim() || /(^|\s)#\p{L}/u.test(text)) { return text; }
            hit("", tags);
            return text.replace(/\s+$/, "") + "\n\n" + tags;
        },
        final: function (text, rule, hit) { return sub(text, /([^.\n])\.(?=[\s\p{Extended_Pictographic}\uFE0F]*$)/gu, function (all, c) { return c; }, hit); },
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
            const list = rule.list || ["🙂"];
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
                text = APPLY[rule.type](text, rule, function (before, after, extra) { hits.push(Object.assign({ rule: rule.id, type: rule.type, before: before, after: after, own: !!rule.own }, extra)); });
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

    tx.category = function (type) { return (tx.CATEGORIES.filter(function (c) { return c.types.indexOf(type) >= 0; })[0] || tx.CATEGORIES[0]).key; };
    /* by category, in their own order inside one */
    tx.sortRules = function (rules) {
        const order = tx.CATEGORIES.map(function (c) { return c.key; });
        return rules.map(function (r, i) { return { r: r, i: i }; }).sort(function (a, b) { return order.indexOf(tx.category(a.r.type)) - order.indexOf(tx.category(b.r.type)) || a.i - b.i; })
            .map(function (x) { return x.r; });
    };
    const EXAMPLES = { spelling: "teh adress", punctuation: "ok  , thanks!!", tone: "we can't come", length: "We came to the dock early this morning, and the vessel had already left the berth.", emoji: "See you 🙂",
        greeting: "See you soon.", signature: "See you soon.", hashtags: "Big day.", paragraphs: "One. Two. Three. Four.", final: "see you." };
    const FUZZY_EXAMPLES = { business: "the shipmnet", names: "ask Lindqivst" };
    /* what a rule does, shown on a short sample: {before, after, flag} or null when no sample is changed */
    tx.example = function (rule) {
        let samples = [EXAMPLES[rule.type] || ""];
        if (rule.type === "word") { samples = [String(rule.from || "")]; }
        if (rule.type === "regex") { samples = ["18h30", "2026-12-02", "555-0117", tx.SAMPLE]; }
        if (rule.type === "emoji" && rule.value !== "none") { samples = ["See you"]; }
        if (rule.type === "tone" && rule.value === "casual") { samples = ["we cannot come"]; }
        if (rule.type === "length") { samples = [EXAMPLES.length]; }
        if (rule.type === "fuzzy") {
            samples = FUZZY_EXAMPLES[rule.list || "business"] ? [FUZZY_EXAMPLES[rule.list || "business"]] : tx.targets(rule).map(function (t) {
                const w = t.word;
                return t.to !== w || w.length < 5 ? w : w.slice(0, 2) + w.charAt(3) + w.charAt(2) + w.slice(4);
            });
        }
        for (let i = 0; i < samples.length; i += 1) {
            const res = tx.apply(samples[i], [Object.assign({}, rule, { on: true }, rule.type === "length" ? { value: 8 } : null)]);
            const first = res.hits[0];
            if (!first) { continue; }
            if (rule.type === "regex") { return { before: first.before, after: first.after }; }
            if (first.flag) { return { before: first.before, after: first.target, flag: true }; }
            return { before: samples[i], after: res.text };
        }
        return null;
    };

    /* ---------- sets and groups ---------- */
    tx.GROUPS = ["general", "social", "letters", "mine"];
    function make(id, en, fr, group, rules) {
        return { id: id, name: { en: en, fr: fr }, group: group, rules: tx.sortRules(rules.map(function (r, i) { return Object.assign({ id: "r" + (i + 1), on: true }, r); })) };
    }
    tx.defaultSets = function () {
        const spelling = function () { return { type: "spelling" }; };
        const marks = function () { return { type: "punctuation" }; };
        const near = function (action) { return { type: "fuzzy", list: "business", action: action, threshold: tx.THRESHOLD }; };
        return [
            make("cleanup", "Clean up a note", "Nettoyer une note", "general", [spelling(), marks(), { type: "word", from: "asap", to: "as soon as possible" },
                { type: "regex", from: "(\\d{1,2})h(\\d{2})", to: "$1:$2" }, { type: "length", on: false, value: 20 }]),
            make("formal", "Formal message", "Message soutenu", "general", [spelling(), { type: "tone", value: "formal" }, marks(), { type: "length", value: 18 }, { type: "signature", value: "Kind regards" }]),
            make("email", "Email", "E-mail", "letters", [spelling(), near("replace"), marks(), { type: "length", value: 22 }, { type: "greeting", value: "Hello," }, { type: "signature", value: "Best regards" }]),
            make("letter", "Formal letter", "Lettre formelle", "letters", [spelling(), near("replace"), marks(), { type: "tone", value: "formal" }, { type: "emoji", value: "none" }, { type: "length", value: 25 },
                { type: "greeting", value: "Dear Sir or Madam," }, { type: "signature", value: "Yours faithfully," }]),
            make("instagram", "Instagram", "Instagram", "social", [spelling(), marks(), { type: "tone", value: "casual" }, { type: "length", value: 12 }, { type: "emoji", value: "often", list: ["✨"] },
                { type: "paragraphs", value: 1 }, { type: "hashtags", value: "#behindthescenes #update" }]),
            make("linkedin", "LinkedIn", "LinkedIn", "social", [spelling(), near("flag"), marks(), { type: "tone", value: "formal" }, { type: "emoji", value: "none" }, { type: "length", value: 18 },
                { type: "paragraphs", value: 2 }, { type: "hashtags", value: "#logistics #trade" }]),
            make("chat", "Chat", "Discussion", "social", [spelling(), { type: "tone", value: "casual" }, { type: "word", from: "as soon as possible", to: "asap" }, { type: "emoji", value: "often", list: ["🙂"] }, { type: "final" }]),
        ];
    };
    /* the groups in use, the built-in ones first: [{key, sets}] */
    tx.groups = function (sets) {
        const keys = tx.GROUPS.slice();
        sets.forEach(function (x) { if (keys.indexOf(x.group) < 0) { keys.push(x.group); } });
        return keys.map(function (k) { return { key: k, sets: sets.filter(function (x) { return x.group === k; }) }; }).filter(function (g) { return g.sets.length; });
    };
    function copyRules(rules) { return rules.map(function (r) { return Object.assign({}, r, r.list && typeof r.list !== "string" ? { list: r.list.slice() } : null); }); }
    /* an empty set, or a copy of `from` (set id); -> the new set */
    tx.newSet = function (sets, name, group, from) {
        const model = sets.filter(function (x) { return x.id === from; })[0];
        const set = { id: XN.util.uid("set"), name: name, group: group || "mine", rules: model ? copyRules(model.rules) : [] };
        sets.push(set);
        return set;
    };
    tx.duplicateSet = function (sets, id, name) {
        const model = sets.filter(function (x) { return x.id === id; })[0];
        return model ? tx.newSet(sets, name, model.group, id) : null;
    };
    /* the last set stays; -> the set to show next, or null */
    tx.removeSet = function (sets, id) {
        const at = sets.map(function (x) { return x.id; }).indexOf(id);
        if (at < 0 || sets.length < 2) { return null; }
        sets.splice(at, 1);
        return sets[Math.max(0, at - 1)];
    };
    /* every set of a group moves to another name */
    tx.renameGroup = function (sets, from, to) { if (to) { sets.forEach(function (x) { if (x.group === from) { x.group = to; } }); } };

    /* in localStorage like the preferences (try / catch: file:// may refuse it); anything unreadable gives the default sets */
    tx.STORE = "xnote-poc-text-rules";
    function validSet(set) {
        return !!set && typeof set.id === "string" && !!set.name && Array.isArray(set.rules)
            && set.rules.every(function (r) { return !!r && typeof r.id === "string" && tx.TYPES.indexOf(r.type) >= 0; });
    }
    /* sets saved before the groups existed: theirs are kept, the new presets are added */
    function migrate(saved) {
        if (saved.some(function (x) { return x.group; })) {
            saved.forEach(function (x) { x.group = x.group || "mine"; });
            return saved;
        }
        const presets = tx.defaultSets();
        saved.forEach(function (x) { const preset = presets.filter(function (p) { return p.id === x.id; })[0]; x.group = preset ? preset.group : "mine"; });
        return saved.concat(presets.filter(function (p) { return !saved.some(function (x) { return x.id === p.id; }); }));
    }
    tx.loadSets = function (storage) {
        try {
            const saved = JSON.parse(storage.getItem(tx.STORE) || "null");
            if (Array.isArray(saved) && saved.length && saved.every(validSet)) { return migrate(saved); }
        } catch (e) { /* no storage, or not ours */ }
        return tx.defaultSets();
    };
    tx.saveSets = function (storage, sets) { try { storage.setItem(tx.STORE, JSON.stringify(sets)); } catch (e) { /* kept in memory only */ } };
    tx.clearSets = function (storage) { try { storage.removeItem(tx.STORE); } catch (e) { /* nothing stored */ } };
    tx.SAMPLE = "the shipment documents arent ready , i can't recieve teh papers before 18h30!!  we will check the timetable asap and it is seperate from the other file.";
})();
