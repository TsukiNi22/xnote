/* xnote POC - XN.search.match / rank / filter: the ONE matcher of every search bar, list and table filter (DOM-free but markNodes,
   tested by tests/core/match.test.js). Case, accents and separators are normalised ("Wi-Fi", "wifi" and "wi fi" are the same), then each
   word of the query is scored against each field in tiers: exact > prefix > word prefix > substring > c2dmp-hsm fuzzy (typos).
   The score of a record (0..1) is what its fields give times their weight; below the threshold the record is hidden. Every word of the
   query must be found (AND). The ranking is stable: score first, then the original order. Ranges are positions in the ORIGINAL text.
     XN.search.match(query, text)                      -> {score, tier, ranges: [[start, end]]} | null
     XN.search.rank(items, query, opts)                -> [{item, score, tier, field, ranges: {field: [[s, e]]}, index}]
     XN.search.filter(items, query, opts)              -> items (ranked; opts.keepOrder keeps the original order); no query = a copy
     XN.search.ranges(query, text) / XN.search.markHtml(text, ranges) / XN.search.markNodes(text, ranges)
   opts: {fields: ["title", "tags"] | [{key, weight, get(item)}], threshold (0.3), limit, keepOrder}; items may be plain strings.
   Without opts.fields every string (and list of strings) of the item is searched, the title / label / name first. */
(function () {
    "use strict";

    const XN = window.XN;
    const C = XN.c2dmp;
    const api = XN.search;

    const THRESHOLD = 0.3;
    const FUZZY_MIN = 0.38;   // c2dmp similarity under which two words are not "a typo of each other"
    const COMMON_MIN = 0.75;  // share of the characters of the query that must exist in the word
    const FUZZY_WORDS = 80;   // a light field (weight < 0.65: bodies) longer than this is only searched literally
    const TIERS = ["fuzzy", "substring", "word", "prefix", "exact"];
    const WEIGHTS = { title: 1, label: 1, name: 1, alias: 0.92, tags: 0.85, keywords: 0.85, sub: 0.8, subtitle: 0.8, heading: 0.75, meta: 0.7, body: 0.62 };

    /* ---------- Normalisation ---------- */
    const MARKS = /[̀-ͯ]/g;
    const LIGATURES = { "œ": "oe", "æ": "ae", "ß": "ss" };
    const cache = new Map();

    /* "Éléphant_blanc.v2" -> {text: "elephant blanc v2", map: [original index of each character], words: [{s, e}]} */
    function prepare(source) {
        const raw = String(source === null || source === undefined ? "" : source);
        let out = cache.get(raw);
        if (out) { return out; }
        let text = "";
        const map = [];
        let gap = false;
        for (let i = 0; i < raw.length; i += 1) {
            const low = raw[i].toLowerCase();
            const folded = LIGATURES[low] || low.normalize("NFD").replace(MARKS, "");
            if (!folded) { continue; } // a combining mark of an already decomposed text
            if (!/[\p{L}\p{N}]/u.test(folded)) { gap = text.length > 0; continue; }
            if (gap) { text += " "; map.push(i); gap = false; }
            for (let k = 0; k < folded.length; k += 1) { text += folded[k]; map.push(i); }
        }
        const words = [];
        const re = /[^ ]+/g;
        let m;
        while ((m = re.exec(text))) { words.push({ s: m.index, e: m.index + m[0].length, w: m[0] }); }
        let compact = "";
        const cmap = [];
        for (let i = 0; i < text.length; i += 1) { if (text[i] !== " ") { compact += text[i]; cmap.push(i); } }
        out = { text: text, map: map, words: words, compact: compact, cmap: cmap };
        if (cache.size > 6000) { cache.clear(); }
        if (raw.length < 4000) { cache.set(raw, out); }
        return out;
    }
    function normalize(text) { return prepare(text).text; }

    /* positions of the normalised text -> positions of the original one */
    function original(p, start, end) { return [p.map[start], p.map[end - 1] + 1]; }
    function merge(ranges) {
        const sorted = ranges.slice().sort(function (a, b) { return a[0] - b[0] || a[1] - b[1]; });
        const out = [];
        sorted.forEach(function (r) {
            const last = out[out.length - 1];
            if (last && r[0] <= last[1]) { last[1] = Math.max(last[1], r[1]); } else { out.push(r.slice()); }
        });
        return out;
    }

    /* ---------- c2dmp-hsm ---------- */
    function reverse(s) { return s.split("").reverse().join(""); }
    function commonShare(q, w) {
        const bag = {};
        for (let i = 0; i < w.length; i += 1) { bag[w[i]] = (bag[w[i]] || 0) + 1; }
        let n = 0;
        for (let i = 0; i < q.length; i += 1) { if (bag[q[i]] > 0) { bag[q[i]] -= 1; n += 1; } }
        return n / q.length;
    }
    function nearness(q, w) { return (q.length - C.distance(q, w)) / (3 * q.length); }
    /* 0..1: how much `q` looks like a typo of `w` (or of the start of `w`, while typing). c2dmp counts from the first character, so a
       missing letter shifts everything after it: the comparison of the reversed words (from the end) catches those. */
    function similarity(q, w) {
        if (!C || q.length < 3 || q.length > w.length + 2) { return 0; }
        let best = 0;
        if (w.length <= q.length + Math.max(2, Math.floor(q.length / 3)) && commonShare(q, w) >= (q.length === 3 ? 1 : COMMON_MIN)) {
            const ahead = nearness(q, w);
            const back = nearness(reverse(q), reverse(w));
            best = Math.max(ahead, back, (ahead + back) / 2);
        }
        if (q.length >= 4 && w.length > q.length + 1) { // typing in progress: against the start of a longer word
            [q.length, q.length + 1].forEach(function (n) {
                const head = w.slice(0, n);
                if (commonShare(q, head) >= COMMON_MIN) { best = Math.max(best, nearness(q, head) * 0.9); }
            });
        }
        return Math.min(1, best);
    }
    /* the characters of the word that the query has, in order (longest common subsequence), for the highlight */
    function subsequence(q, p, word) {
        const w = word.w;
        const table = [];
        for (let i = 0; i <= q.length; i += 1) { table.push(new Array(w.length + 1).fill(0)); }
        for (let i = q.length - 1; i >= 0; i -= 1) {
            for (let j = w.length - 1; j >= 0; j -= 1) { table[i][j] = q[i] === w[j] ? table[i + 1][j + 1] + 1 : Math.max(table[i + 1][j], table[i][j + 1]); }
        }
        const out = [];
        let i = 0;
        let j = 0;
        while (i < q.length && j < w.length) {
            if (q[i] === w[j] && table[i][j] === table[i + 1][j + 1] + 1) { out.push(original(p, word.s + j, word.s + j + 1)); i += 1; j += 1; }
            else if (table[i + 1][j] >= table[i][j + 1]) { i += 1; } else { j += 1; }
        }
        return out;
    }

    /* ---------- One query part against one text ---------- */
    function hit(tier, score, ranges) { return { tier: tier, score: score, ranges: merge(ranges) }; }
    function literal(q, p) {
        if (!q || !p.text) { return null; }
        const cov = Math.min(1, q.length / p.text.length);
        const qc = q.replace(/ /g, "");
        if (p.text === q) { return hit("exact", 1, [original(p, 0, p.text.length)]); }
        if (p.compact === qc) { return hit("exact", 0.98, [original(p, 0, p.text.length)]); }
        if (p.text.indexOf(q) === 0) { return hit("prefix", 0.9 + 0.05 * cov, [original(p, 0, q.length)]); }
        for (let i = 1; i < p.words.length; i += 1) {
            const at = p.words[i].s;
            if (p.text.substr(at, q.length) === q) { return hit("word", 0.8 + 0.05 * cov, [original(p, at, at + q.length)]); }
        }
        const at = p.text.indexOf(q);
        if (at >= 0) { return hit("substring", 0.62 + 0.05 * cov, [original(p, at, at + q.length)]); }
        if (qc.length >= 3) { // glued or split words: "wifi" in "Wi-Fi", "wi fi" in "wifi"
            const c = p.compact.indexOf(qc);
            if (c >= 0) {
                const start = p.cmap[c];
                const end = p.cmap[c + qc.length - 1] + 1;
                const first = start === 0 || p.text[start - 1] === " ";
                return hit(c === 0 ? "prefix" : first ? "word" : "substring", (c === 0 ? 0.88 : first ? 0.76 : 0.6) + 0.04 * cov, [original(p, start, end)]);
            }
        }
        return null;
    }
    function fuzzy(q, p) {
        if (q.length < 3 || q.indexOf(" ") >= 0 || /^\d+$/.test(q)) { return null; } // a number is never "a typo" of another
        let best = null;
        let bestSim = FUZZY_MIN;
        for (let i = 0; i < p.words.length; i += 1) {
            const sim = similarity(q, p.words[i].w);
            if (sim >= bestSim) { bestSim = sim + 1e-9; best = { sim: sim, word: p.words[i] }; }
        }
        return best ? hit("fuzzy", 0.2 + 0.35 * best.sim, subsequence(q, p, best.word)) : null;
    }
    function part(q, p, weight) { return literal(q, p) || (weight < 0.65 && p.words.length > FUZZY_WORDS ? null : fuzzy(q, p)); }

    /* ---------- Records ---------- */
    function textOf(value) {
        if (value === null || value === undefined) { return ""; }
        if (Array.isArray(value)) { return value.map(textOf).join(", "); }
        if (typeof value === "object") { return value.en !== undefined ? textOf(XN.i18n ? XN.i18n.pick(value) : value.en) : ""; }
        return typeof value === "function" || typeof value === "boolean" ? "" : String(value);
    }
    function weightOf(key) { return WEIGHTS[key] !== undefined ? WEIGHTS[key] : 0.7; }
    function fieldsOf(item, spec) {
        if (typeof item !== "object" || item === null) { return [{ key: "text", weight: 1, text: textOf(item) }]; }
        if (spec) {
            return spec.map(function (f) {
                f = typeof f === "string" ? { key: f } : f;
                return { key: f.key, weight: f.weight !== undefined ? f.weight : weightOf(f.key), text: textOf(f.get ? f.get(item) : item[f.key]) };
            });
        }
        return Object.keys(item).filter(function (k) { return k.charAt(0) !== "_" && !/^(id|icon|href|route|class|type|kind)$/.test(k) && item[k] !== null && (typeof item[k] === "string" || typeof item[k] === "number" || Array.isArray(item[k])); })
            .map(function (k) { return { key: k, weight: weightOf(k), text: textOf(item[k]) }; });
    }
    function parseQuery(query) {
        const full = normalize(query);
        return { full: full, words: full ? full.split(" ") : [] };
    }
    /* score of one record: {score, tier, field, ranges} or null when it is under the threshold */
    function record(q, fields, threshold) {
        const prepared = fields.map(function (f) { return { key: f.key, weight: f.weight, p: prepare(f.text) }; });
        const ranges = {};
        function mark(key, list) { ranges[key] = merge((ranges[key] || []).concat(list)); }
        /* the whole query in one field (a phrase) */
        let phrase = null;
        prepared.forEach(function (f) {
            const m = literal(q.full, f.p);
            if (m && (!phrase || m.score * f.weight > phrase.score)) { phrase = { score: m.score * f.weight, tier: m.tier, field: f.key, ranges: m.ranges }; }
        });
        /* every word somewhere */
        let sum = 0;
        let weakest = TIERS.length - 1;
        let lead = null;
        let complete = true;
        const parts = [];
        for (let i = 0; i < q.words.length && complete; i += 1) {
            let best = null;
            prepared.forEach(function (f) {
                const m = part(q.words[i], f.p, f.weight);
                if (!m || m.score * f.weight < threshold) { return; }
                if (!best || m.score * f.weight > best.score) { best = { score: m.score * f.weight, tier: m.tier, field: f.key }; }
                parts.push({ key: f.key, ranges: m.ranges });
            });
            if (!best) { complete = false; break; }
            sum += best.score;
            weakest = Math.min(weakest, TIERS.indexOf(best.tier));
            if (!lead || best.score > lead.score) { lead = best; }
        }
        const words = complete && q.words.length ? sum / q.words.length * (q.words.length > 1 ? 0.97 : 1) : 0;
        const score = Math.max(words, phrase ? phrase.score : 0);
        if (score < threshold) { return null; }
        if (phrase && phrase.score >= words) { mark(phrase.field, phrase.ranges); }
        parts.forEach(function (x) { mark(x.key, x.ranges); });
        const byPhrase = phrase && phrase.score >= words;
        return { score: score, tier: byPhrase ? phrase.tier : TIERS[weakest], field: byPhrase ? phrase.field : lead.field, ranges: ranges };
    }

    function rank(items, query, opts) {
        opts = opts || {};
        const q = parseQuery(query);
        const threshold = opts.threshold !== undefined ? opts.threshold : THRESHOLD;
        const out = [];
        for (let i = 0; i < items.length; i += 1) {
            if (!q.full) { out.push({ item: items[i], score: 0, tier: null, field: null, ranges: {}, index: i }); continue; }
            const r = record(q, fieldsOf(items[i], opts.fields), threshold);
            if (r) { r.item = items[i]; r.index = i; out.push(r); }
        }
        if (!opts.keepOrder) { out.sort(function (a, b) { return b.score - a.score || a.index - b.index; }); }
        return opts.limit ? out.slice(0, opts.limit) : out;
    }

    api.THRESHOLD = THRESHOLD;
    api.normalize = normalize;
    api.similarity = function (a, b) { return similarity(normalize(a), normalize(b)); };
    api.rank = rank;
    api.filter = function (items, query, opts) { return rank(items, query, opts).map(function (r) { return r.item; }); };
    api.match = function (query, text, opts) {
        const r = rank([String(text === null || text === undefined ? "" : text)], query, opts)[0];
        return r && r.tier ? { score: r.score, tier: r.tier, ranges: r.ranges.text || [] } : null;
    };
    api.ranges = function (query, text) {
        const m = api.match(query, text);
        return m ? m.ranges : [];
    };
    api.markHtml = function (text, ranges) {
        const src = String(text);
        let out = "";
        let at = 0;
        (ranges || []).forEach(function (r) {
            out += XN.util.esc(src.slice(at, r[0])) + "<mark>" + XN.util.esc(src.slice(r[0], r[1])) + "</mark>";
            at = r[1];
        });
        return out + XN.util.esc(src.slice(at));
    };
    api.markNodes = function (text, ranges) {
        const src = String(text);
        const out = [];
        let at = 0;
        (ranges || []).forEach(function (r) {
            if (r[0] > at) { out.push(document.createTextNode(src.slice(at, r[0]))); }
            out.push(XN.h("mark", src.slice(r[0], r[1])));
            at = r[1];
        });
        if (at < src.length) { out.push(document.createTextNode(src.slice(at))); }
        return out;
    };
})();
