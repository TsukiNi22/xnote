/* xnote POC - Vault password audit engine: compares ONE password against the leaked / common lists, locally, and gives a 0-100 score.
   No DOM, no XN dependency beyond the pure modules: it loads in the browser (window.XN.vaultLeaks) and in node (tests/vault/vault.test.js).
   Nothing is real network: the HIBP range answer is simulated from the demo list, the SHA-1 is real (the k-anonymity step is shown as it is).

   check(password, ctx) -> result
     ctx: {lists: [list with .enabled], hibp: bool (range API allowed and on), reused: n other entries with the same password, ageDays}
     result: {score 0-100, level critical|weak|fair|strong, leaked, leakCount, common, matches[], penalties[], hibp, near}
     match: {word, list, rank, kind exact|normalized|embedded|near, tf [{t, v?}], dist (c2dmp, lower = nearer), sim 0..1, count}
   The password itself is never stored in a result: only the words of the lists that matched. */
(function () {
    "use strict";

    const hasModule = typeof module !== "undefined" && module.exports;
    const root = typeof window !== "undefined" ? window : global;
    const XN = root.XN || {};
    const L = XN.vaultLogic || (hasModule ? require("./00-logic.js") : null);
    const C = XN.c2dmp || (hasModule ? require("./00-c2dmp.js") : null);
    const DATA = XN.vaultLists || (hasModule ? require("../../../../demo/vault-lists.js") : null);
    const K = {};

    /* ---------- SHA-1 (real, over the UTF-8 bytes): only its first 5 hex characters would leave the device ---------- */
    function rotl(x, n) { return ((x << n) | (x >>> (32 - n))) >>> 0; }
    K.sha1Hex = function (text) {
        const bytes = L.toBytes(text);
        const words = [];
        for (let i = 0; i < bytes.length; i += 1) { words[i >> 2] = (words[i >> 2] || 0) | (bytes[i] << (24 - (i % 4) * 8)); }
        words[bytes.length >> 2] = (words[bytes.length >> 2] || 0) | (0x80 << (24 - (bytes.length % 4) * 8));
        const total = (((bytes.length + 8) >> 6) + 1) * 16;
        for (let i = 0; i < total; i += 1) { if (words[i] === undefined) { words[i] = 0; } }
        words[total - 1] = bytes.length * 8;
        let h0 = 0x67452301, h1 = 0xEFCDAB89, h2 = 0x98BADCFE, h3 = 0x10325476, h4 = 0xC3D2E1F0;
        for (let off = 0; off < total; off += 16) {
            const w = words.slice(off, off + 16);
            for (let t = 16; t < 80; t += 1) { w[t] = rotl(w[t - 3] ^ w[t - 8] ^ w[t - 14] ^ w[t - 16], 1); }
            let a = h0, b = h1, c = h2, d = h3, e = h4;
            for (let t = 0; t < 80; t += 1) {
                let f, k;
                if (t < 20) { f = (b & c) | (~b & d); k = 0x5A827999; } else if (t < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; } else if (t < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; } else { f = b ^ c ^ d; k = 0xCA62C1D6; }
                const tmp = (rotl(a, 5) + f + e + k + w[t]) >>> 0;
                e = d; d = c; c = rotl(b, 30); b = a; a = tmp;
            }
            h0 = (h0 + a) >>> 0; h1 = (h1 + b) >>> 0; h2 = (h2 + c) >>> 0; h3 = (h3 + d) >>> 0; h4 = (h4 + e) >>> 0;
        }
        return [h0, h1, h2, h3, h4].map(function (n) { return ("00000000" + n.toString(16)).slice(-8); }).join("").toUpperCase();
    };

    /* ---------- Fake counts and the simulated range API ---------- */
    /* how many times a leaked word was seen (deterministic, falls with the rank like the real distribution) */
    K.fakeCount = function (word, rank) {
        const r = L.rng("count:" + word)();
        return Math.max(2, Math.round((38000000 / Math.pow(Math.max(1, rank), 0.92)) * (0.55 + r * 0.9)));
    };
    const rangeCache = {};
    /* the answer of GET /range/<prefix>: the suffixes (35 hex) of every hash of the range, with a count (the demo holds a few per range) */
    K.hibpRange = function (prefix, list) {
        const key = prefix;
        if (rangeCache[key]) { return rangeCache[key]; }
        if (!rangeCache.table) {
            rangeCache.table = {};
            list.words.forEach(function (word, i) {
                const hash = K.sha1Hex(word);
                const p = hash.slice(0, 5);
                (rangeCache.table[p] = rangeCache.table[p] || []).push({ suffix: hash.slice(5), count: K.fakeCount(word, i + 1) });
            });
        }
        const out = (rangeCache.table[prefix] || []).slice();
        const rnd = L.rng("range:" + prefix);
        const decoys = 4 + Math.floor(rnd() * 5); // the real service returns about 800 suffixes per range: the demo returns a handful
        for (let i = 0; i < decoys; i += 1) {
            let s = "";
            for (let j = 0; j < 35; j += 1) { s += Math.floor(rnd() * 16).toString(16).toUpperCase(); }
            out.push({ suffix: s, count: 1 + Math.floor(rnd() * 900) });
        }
        out.sort(function (a, b) { return a.suffix < b.suffix ? -1 : 1; });
        rangeCache[key] = out;
        return out;
    };
    /* what the audit sends and learns for one password: {prefix, returned, found, count}; the full hash never leaves this function */
    K.hibpCheck = function (password, list) {
        const hash = K.sha1Hex(password);
        const prefix = hash.slice(0, 5);
        const suffix = hash.slice(5);
        const range = K.hibpRange(prefix, list);
        const hit = range.filter(function (r) { return r.suffix === suffix; })[0];
        return { prefix: prefix, returned: range.length, found: !!hit, count: hit ? hit.count : 0 };
    };

    /* ---------- Normalized forms: case, leet, trailing digits / years / symbols, reversed ---------- */
    const LEET = { "0": "o", "@": "a", "$": "s", "3": "e", "4": "a", "5": "s", "7": "t" };
    function unleet(text, one) {
        let out = "";
        for (let i = 0; i < text.length; i += 1) { const c = text[i]; out += c === "1" ? one : (LEET[c] || c); }
        return out;
    }
    function reverse(text) { return text.split("").reverse().join(""); }
    const SUFFIX_RE = /^(.*?[a-zA-Z@$].*?)([\d!@#$%^&*()_+\-=.,?~]+)$/;
    K.stripSuffix = function (text) {
        const m = SUFFIX_RE.exec(text);
        return m && m[1].length >= 3 ? { core: m[1], suffix: m[2] } : null;
    };
    /* every form worth comparing, each with the transformations that led to it (the raw password comes first) */
    K.variants = function (password) {
        const out = [];
        const seen = {};
        function add(text, tf) {
            if (text.length < 3 || seen[text] !== undefined) { return; }
            seen[text] = out.length;
            out.push({ text: text, tf: tf });
        }
        add(password, []);
        const lower = password.toLowerCase();
        const lowerTf = lower !== password ? [{ t: "case" }] : [];
        add(lower, lowerTf);
        ["l", "i"].forEach(function (one) {
            const un = unleet(lower, one);
            if (un !== lower) { add(un, lowerTf.concat([{ t: "leet" }])); }
        });
        out.slice().forEach(function (v) {
            const s = K.stripSuffix(v.text);
            if (s) {
                add(s.core, v.tf.concat([{ t: "suffix", v: s.suffix }]));
                ["l", "i"].forEach(function (one) {
                    const un = unleet(s.core, one);
                    if (un !== s.core) { add(un, v.tf.concat([{ t: "suffix", v: s.suffix }, { t: "leet" }])); }
                });
            }
        });
        out.slice().forEach(function (v) { if (v.text.length >= 4) { add(reverse(v.text), v.tf.concat([{ t: "reversed" }])); } });
        return out.slice(0, 16);
    };

    /* ---------- Comparison against the lists ---------- */
    function wordIndex(lists) {
        const index = {};
        lists.forEach(function (list) {
            if (list.kind === "range") { return; } // hashes only: never compared word by word
            list.words.forEach(function (word, i) {
                const key = word.toLowerCase();
                (index[key] = index[key] || []).push({ list: list.id, word: word, rank: i + 1 });
            });
        });
        return index;
    }
    function nearness(match) {
        if (match.kind === "exact") { return 1; }
        if (match.kind === "normalized") { return Math.max(0.6, 0.95 - 0.05 * match.tf.length); }
        return match.sim;
    }
    K.NEAR_MIN = 0.4; // below this a c2dmp distance is noise, not a near match
    /* c2dmp is order dependent (source -> target) and position based: the best of both directions and of the full variant is kept */
    K.nearness = function (word, text) {
        let best = null;
        [[word, text], [text, word]].forEach(function (pair) {
            [false, true].forEach(function (full) {
                const dist = C.distance(pair[0], pair[1], { full: full });
                const sim = C.similarity(dist, pair[0]);
                if (!best || sim > best.sim) { best = { dist: dist, sim: sim }; }
            });
        });
        return best;
    };
    K.compare = function (password, lists, opts) {
        opts = opts || {};
        const active = lists.filter(function (l) { return l.enabled !== false; });
        const index = wordIndex(active);
        const matches = [];
        const seenKey = {};
        function push(m) {
            const key = [m.list, m.word, m.kind].join("|") + (m.kind === "normalized" ? JSON.stringify(m.tf) : "");
            if (seenKey[key]) { return; }
            seenKey[key] = true;
            m.count = m.count || K.fakeCount(m.word, m.rank);
            matches.push(m);
        }
        const variants = K.variants(password);
        /* exact and normalized: the form is a word of a list */
        variants.forEach(function (v, vi) {
            (index[v.text.toLowerCase()] || []).forEach(function (hit) {
                const exact = vi === 0 && password === hit.word;
                let tf = exact ? [] : v.tf.length ? v.tf.slice() : [{ t: "case" }];
                if (!exact && v.text !== hit.word && !tf.some(function (t) { return t.t === "case"; })) { tf = [{ t: "case" }].concat(tf); }
                push({ word: hit.word, list: hit.list, rank: hit.rank, kind: exact ? "exact" : "normalized", tf: tf, dist: null, sim: 0 });
            });
        });
        /* dates and years used as a password (the "patterns" list is on) */
        const patterns = active.filter(function (l) { return l.kind === "patterns"; })[0];
        if (patterns) {
            const digits = password;
            if (DATA.DATE_RES.some(function (re) { return re.test(digits); })) { push({ word: password.length <= 4 ? "year" : "date", list: patterns.id, rank: 40, kind: "exact", tf: [], dist: null, sim: 1, count: 0, pattern: "date" }); }
        }
        /* c2dmp near matches and embedded words (a list word inside the password) */
        const words = [];
        active.forEach(function (l) { if (l.kind !== "range") { l.words.forEach(function (w, i) { words.push({ list: l.id, word: w, rank: i + 1 }); }); } });
        const known = {};
        matches.forEach(function (m) { known[m.list + "|" + m.word] = true; });
        const forms = variants.filter(function (v) { return v.tf.every(function (t) { return t.t !== "reversed"; }); });
        words.forEach(function (w) {
            if (known[w.list + "|" + w.word]) { return; }
            const target = w.word.toLowerCase();
            let best = null;
            forms.forEach(function (v) {
                const n = K.nearness(target, v.text.toLowerCase());
                if (!best || n.sim > best.sim) { best = { dist: n.dist, sim: n.sim, tf: v.tf, text: v.text.toLowerCase() }; }
            });
            if (target.length >= 5 && best && best.text.indexOf(target) >= 0 && best.text !== target) { // embedded: "ilovesummer99" holds "summer"
                push({ word: w.word, list: w.list, rank: w.rank, kind: "embedded", tf: best.tf, dist: best.dist, sim: Math.min(0.8, target.length / best.text.length) });
            } else if (target.length >= 5 && best && best.sim >= K.NEAR_MIN) { // a 4 letter word matches too many things
                push({ word: w.word, list: w.list, rank: w.rank, kind: "near", tf: best.tf, dist: best.dist, sim: best.sim });
            }
        });
        matches.forEach(function (m) {
            if (m.dist === null) { // the c2dmp distance of the list word to what was typed (exact: identical, so the lowest possible)
                const n = K.nearness(m.word.toLowerCase(), password.toLowerCase());
                m.dist = n.dist;
                m.sim = n.sim;
            }
            m.near = nearness(m);
        });
        matches.sort(function (a, b) { return b.near - a.near || a.rank - b.rank; });
        return matches;
    };

    /* ---------- Score ---------- */
    K.LEVELS = ["critical", "weak", "fair", "strong"];
    K.charset = function (password) {
        return [/[a-z]/, /[A-Z]/, /\d/, /[^A-Za-z0-9]/].filter(function (re) { return re.test(password); }).length;
    };
    K.levelOf = function (score, leaked) { return leaked || score < 30 ? "critical" : score < 55 ? "weak" : score < 78 ? "fair" : "strong"; };
    K.check = function (password, ctx) {
        ctx = ctx || {};
        const lists = ctx.lists || [];
        const matches = K.compare(password, lists, ctx);
        const result = { score: 100, level: "strong", leaked: false, leakCount: 0, common: false, near: 0, matches: matches.slice(0, 12), matchCount: matches.length, penalties: [], hibp: null, reused: ctx.reused || 0 };
        const penalties = result.penalties;
        function pen(id, points, p) { penalties.push({ id: id, points: points, p: p || {} }); }
        /* the range API: only the prefix is sent */
        const hibpList = lists.filter(function (l) { return l.kind === "range" && l.enabled !== false; })[0];
        if (ctx.hibp && hibpList) {
            result.hibp = K.hibpCheck(password, hibpList);
            if (result.hibp.found) { result.leaked = true; result.leakCount = result.hibp.count; }
        }
        const exact = matches.filter(function (m) { return m.kind === "exact"; });
        exact.forEach(function (m) {
            const list = lists.filter(function (l) { return l.id === m.list; })[0];
            if (list && list.leak) { result.leaked = true; result.leakCount = Math.max(result.leakCount, m.count); }
            if (list && list.common) { result.common = true; }
        });
        const norm = matches.filter(function (m) { return m.kind === "normalized"; });
        const emb = matches.filter(function (m) { return m.kind === "embedded"; });
        const near = matches.filter(function (m) { return m.kind === "near"; });
        result.near = near.length ? near[0].sim : 0;
        const normHit = norm.length > 0;
        pen("leaked", result.leaked ? -70 : 0, { count: result.leakCount });
        pen("common", !result.leaked && result.common ? -55 : 0, {});
        const topRank = norm.length ? Math.min.apply(null, norm.map(function (m) { return m.rank; })) : 0;
        pen("normalized", !result.leaked && !result.common && normHit ? (topRank <= 50 ? -55 : -45) : 0, { word: norm[0] ? norm[0].word : "" }); // a top-50 word with leet / a year is still guessed at once
        pen("embedded", !result.leaked && !result.common && !normHit && emb.length ? -20 : 0, { word: emb[0] ? emb[0].word : "" });
        const nearPoints = !result.leaked && !result.common && !normHit && near.length ? -Math.round(30 * near[0].sim) : 0;
        pen("near", nearPoints, { word: near[0] ? near[0].word : "", sim: near[0] ? Math.round(near[0].sim * 100) : 0 });
        const len = password.length;
        pen("length", len < 6 ? -30 : len < 8 ? -22 : len < 10 ? -12 : len < 12 ? -6 : 0, { n: len });
        const classes = K.charset(password);
        pen("charset", classes <= 1 ? -15 : classes === 2 ? -7 : classes === 3 ? -2 : 0, { n: classes });
        const bits = L.strength(password).bits;
        pen("entropy", bits < 28 ? -15 : bits < 40 ? -10 : bits < 60 ? -4 : 0, { bits: bits });
        pen("reuse", ctx.reused ? -15 : 0, { n: ctx.reused || 0 });
        pen("age", ctx.ageDays > 365 ? -5 : 0, { days: ctx.ageDays || 0 });
        const total = penalties.reduce(function (sum, p) { return sum + p.points; }, 0);
        result.score = Math.max(0, Math.min(100, 100 + total));
        if (result.leaked) { result.score = Math.min(result.score, 15); }
        result.level = K.levelOf(result.score, result.leaked);
        return result;
    };

    /* a stored result must not hold the password: the list words that matched are masked (first letter + bullets), the live "Check" keeps them */
    K.maskWord = function (word) { return word.charAt(0) + new Array(word.length).join("\u2022"); };
    K.redact = function (result) {
        const out = Object.assign({}, result);
        out.matches = result.matches.map(function (m) { return Object.assign({}, m, { word: K.maskWord(m.word), masked: true }); });
        out.penalties = result.penalties.map(function (p) { return Object.assign({}, p, { p: Object.assign({}, p.p, p.p.word ? { word: K.maskWord(p.p.word) } : {}) }); });
        return out;
    };

    if (typeof window !== "undefined" && window.XN) { window.XN.vaultLeaks = K; }
    if (typeof module !== "undefined" && module.exports) { module.exports = K; }
})();
