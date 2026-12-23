/* xnote POC - search engine (plain JS, no dependency, DOM-free: tests/core/search.test.js runs it under node).
   Pipeline: French accent folding -> tokens -> inverted index per field (BM25-like, per-field weights) ->
   query expansion: exact, prefix completion, Damerau-Levenshtein (candidates from a trigram index),
   French phonetic key, glued words split / joined -> AND of the query words (OR fallback) -> bonuses -> facets,
   snippets, spelling suggestion, completion, related items, section classification.
   Providers register per mode: XN.search.register("notebook", (data) => [doc, ...]) with
   doc = {id, section, title, fields: {name: text | [texts]}, tags?: [], route, icon?, meta?} . */
(function () {
    "use strict";

    const root = typeof window !== "undefined" ? window : global;
    const XN = (root.XN = root.XN || {});

    const K1 = 1.2; // BM25 term frequency saturation
    const B = 0.75; // BM25 length normalisation
    const DEFAULT_WEIGHTS = { title: 3, alias: 2.5, tags: 2, subtitle: 1.5, heading: 1.5, body: 1 };

    /* ---------- Text tools ---------- */
    function fold(text) {
        return String(text).toLowerCase().replace(/ç/g, "c").replace(/œ/g, "oe").replace(/æ/g, "ae").replace(/ß/g, "ss")
            .normalize("NFD").replace(/[̀-ͯ]/g, "");
    }
    function tokens(text) { return fold(text).match(/[a-z0-9]+/g) || []; }

    /* simple French phonetic key: same key = sounds alike ("bonjour" ~ "bonjoure", "fotograf" ~ "photograph") */
    function phonetic(word) {
        let w = String(word).toLowerCase().replace(/ç/g, "s");
        w = fold(w).replace(/[^a-z]/g, "");
        if (w.length < 2) { return w; }
        w = w.replace(/^h/, "").replace(/ph/g, "f").replace(/th/g, "t").replace(/[cs]h/g, "S").replace(/h/g, "")
            .replace(/gu(?=[eiy])/g, "g").replace(/g(?=[eiy])/g, "j").replace(/gn/g, "n")
            .replace(/qu?/g, "k").replace(/c(?=[eiy])/g, "s").replace(/c/g, "k")
            .replace(/x/g, "ks").replace(/w/g, "v").replace(/z/g, "s").replace(/y/g, "i")
            .replace(/eau|au/g, "o").replace(/ou/g, "u").replace(/oi/g, "wa").replace(/ai|ei|ay/g, "e")
            .replace(/oeu|eu/g, "2")
            .replace(/(ain|ein|in|im|un|um)(?![aeiouhnm])/g, "I").replace(/(an|am|en|em)(?![aeiouhnm])/g, "A").replace(/(on|om)(?![aeiouhnm])/g, "O")
            .replace(/(er|ez)$/, "e")
            .replace(/([aeiouAIO2])s(?=[aeiouAIO2])/g, "$1z")
            .replace(/(.)\1+/g, "$1");
        if (w.length > 2) { w = w.replace(/[stdxpe]+$/, ""); }
        return w;
    }

    /* Damerau-Levenshtein (optimal string alignment), cut at `max`: returns max + 1 when farther */
    function damerau(a, b, max) {
        const la = a.length;
        const lb = b.length;
        if (Math.abs(la - lb) > max) { return max + 1; }
        let prev2 = null;
        let prev = [];
        for (let j = 0; j <= lb; j += 1) { prev.push(j); }
        for (let i = 1; i <= la; i += 1) {
            const cur = [i];
            let best = i;
            for (let j = 1; j <= lb; j += 1) {
                const cost = a.charCodeAt(i - 1) === b.charCodeAt(j - 1) ? 0 : 1;
                let v = Math.min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + cost);
                if (prev2 && i > 1 && j > 1 && a[i - 1] === b[j - 2] && a[i - 2] === b[j - 1]) { v = Math.min(v, prev2[j - 2] + 1); }
                cur.push(v);
                if (v < best) { best = v; }
            }
            if (best > max) { return max + 1; }
            prev2 = prev;
            prev = cur;
        }
        return prev[lb];
    }
    function trigrams(word) {
        const p = "^" + word + "$";
        const out = [];
        for (let i = 0; i + 3 <= p.length; i += 1) { out.push(p.substr(i, 3)); }
        return out;
    }
    function maxDist(len) { return len <= 3 ? 0 : (len <= 6 ? 1 : 2); }

    /* ---------- Index ---------- */
    function fieldText(value) { return Array.isArray(value) ? value.join(" ") : String(value === undefined || value === null ? "" : value); }

    function createIndex(docs, opts) {
        opts = opts || {};
        const weights = Object.assign({}, DEFAULT_WEIGHTS, opts.weights || {});
        const post = new Map(); // term -> [{d, f, tf}]
        const lens = {}; // field -> [len per doc]
        const secCounts = {}; // section -> {term: count}
        const secTotals = {};
        const docFold = [];
        docs.forEach(function (doc, d) {
            const section = doc.section || "other";
            secCounts[section] = secCounts[section] || {};
            secTotals[section] = secTotals[section] || 0;
            const fields = Object.assign({}, doc.fields || {});
            if (fields.title === undefined) { fields.title = doc.title; }
            if (doc.tags && fields.tags === undefined) { fields.tags = doc.tags; }
            doc._fields = fields;
            docFold[d] = fold(doc.title || "");
            Object.keys(fields).forEach(function (f) {
                const toks = tokens(fieldText(fields[f]));
                (lens[f] = lens[f] || [])[d] = toks.length;
                const tf = {};
                toks.forEach(function (t) { tf[t] = (tf[t] || 0) + 1; secCounts[section][t] = (secCounts[section][t] || 0) + 1; secTotals[section] += 1; });
                Object.keys(tf).forEach(function (t) {
                    if (!post.has(t)) { post.set(t, []); }
                    post.get(t).push({ d: d, f: f, tf: tf[t] });
                });
            });
        });
        const avg = {};
        Object.keys(lens).forEach(function (f) {
            let sum = 0;
            let n = 0;
            lens[f].forEach(function (l) { if (l) { sum += l; n += 1; } });
            avg[f] = n ? sum / n : 1;
        });
        const vocab = Array.from(post.keys()).sort();
        const dfs = new Map();
        post.forEach(function (list, t) { dfs.set(t, new Set(list.map(function (p) { return p.d; })).size); });
        const tri = new Map();
        const pho = new Map();
        vocab.forEach(function (t) {
            trigrams(t).forEach(function (g) { if (!tri.has(g)) { tri.set(g, []); } tri.get(g).push(t); });
            const k = phonetic(t);
            if (k) { if (!pho.has(k)) { pho.set(k, []); } pho.get(k).push(t); }
        });
        return { docs: docs, weights: weights, post: post, lens: lens, avg: avg, vocab: vocab, dfs: dfs, tri: tri, pho: pho, N: docs.length, secCounts: secCounts, secTotals: secTotals, docFold: docFold };
    }

    /* ---------- Query expansion ---------- */
    function prefixTerms(ix, prefix, limit) {
        let lo = 0;
        let hi = ix.vocab.length;
        while (lo < hi) { const mid = (lo + hi) >> 1; if (ix.vocab[mid] < prefix) { lo = mid + 1; } else { hi = mid; } }
        const out = [];
        while (lo < ix.vocab.length && ix.vocab[lo].indexOf(prefix) === 0 && out.length < 400) { out.push(ix.vocab[lo]); lo += 1; }
        out.sort(function (a, b) { return ix.dfs.get(b) - ix.dfs.get(a); });
        return out.slice(0, limit);
    }
    function fuzzyTerms(ix, tok) {
        const max = maxDist(tok.length);
        if (!max) { return []; }
        const grams = trigrams(tok);
        const count = new Map();
        grams.forEach(function (g) { (ix.tri.get(g) || []).forEach(function (t) { count.set(t, (count.get(t) || 0) + 1); }); });
        const need = Math.max(1, Math.floor(grams.length * 0.25));
        const out = [];
        count.forEach(function (n, t) {
            if (n < need || Math.abs(t.length - tok.length) > max) { return; }
            const d = damerau(tok, t, max);
            if (d <= max) { out.push({ term: t, w: 1 - 0.3 * d, kind: "fuzzy", d: d }); }
        });
        out.sort(function (a, b) { return a.d - b.d || ix.dfs.get(b.term) - ix.dfs.get(a.term); });
        return out.slice(0, 8);
    }
    function expand(ix, tok, isLast) {
        const cands = [];
        const seen = new Set();
        function add(c) { if (!seen.has(c.term)) { seen.add(c.term); cands.push(c); } }
        if (ix.post.has(tok)) { add({ term: tok, w: 1, kind: "exact" }); }
        if (isLast || tok.length >= 4) {
            prefixTerms(ix, tok, 24).forEach(function (t) { if (t !== tok) { add({ term: t, w: (isLast ? 0.85 : 0.6) * (0.5 + 0.5 * tok.length / t.length), kind: "prefix" }); } });
        }
        if (!ix.post.has(tok) && tok.length > 3) { fuzzyTerms(ix, tok).forEach(add); }
        if (tok.length >= 3) {
            const key = phonetic(tok);
            (ix.pho.get(key) || []).slice(0, 6).forEach(function (t) { add({ term: t, w: 0.55, kind: "phonetic" }); });
        }
        return cands;
    }
    /* split a glued word ("darkroomlog" -> darkroom + log): best split where both parts are indexed terms */
    function splitGlued(ix, tok) {
        let best = null;
        for (let k = 2; k <= tok.length - 2; k += 1) {
            const l = tok.slice(0, k);
            const r = tok.slice(k);
            if (ix.post.has(l) && ix.post.has(r)) {
                const sc = Math.min(l.length, r.length) + Math.log(1 + ix.dfs.get(l) + ix.dfs.get(r));
                if (!best || sc > best.sc) { best = { parts: [l, r], sc: sc }; }
            }
        }
        return best ? best.parts : null;
    }

    function parseQuery(raw) {
        const out = { words: [], tags: [], section: null, partial: !/\s$/.test(raw) };
        raw.split(/\s+/).filter(Boolean).forEach(function (part) {
            let m;
            if ((m = /^(?:section|in):(\S+)$/i.exec(part))) { out.section = fold(m[1]); }
            else if (part.length > 1 && part[0] === "#") { out.tags.push(fold(part.slice(1))); }
            else { tokens(part).forEach(function (t) { out.words.push(t); }); }
        });
        if (/^\s*(?:#\S+|(?:section|in):\S+)$/i.test(raw.split(/\s+/).pop() || "") ) { out.partial = false; }
        return out;
    }

    function buildGroups(ix, words, partial) {
        const groups = [];
        let i = 0;
        const corrected = [];
        while (i < words.length) {
            const tok = words[i];
            const isLast = partial && i === words.length - 1;
            let cands = expand(ix, tok, isLast);
            const hasExact = cands.some(function (c) { return c.kind === "exact"; });
            if (!hasExact && i + 1 < words.length && ix.post.has(tok + words[i + 1])) {
                groups.push({ tok: tok + words[i + 1], cands: [{ term: tok + words[i + 1], w: 0.95, kind: "joined" }], isLast: false });
                corrected.push(tok + words[i + 1]);
                i += 2;
                continue;
            }
            if (!cands.length && tok.length >= 5) {
                const parts = splitGlued(ix, tok);
                if (parts) {
                    parts.forEach(function (p, n) { groups.push({ tok: p, cands: expand(ix, p, isLast && n === 1).slice(0, 12), isLast: false, glued: true }); corrected.push(p); });
                    i += 1;
                    continue;
                }
            }
            const exactish = cands.filter(function (c) { return c.kind === "exact" || c.kind === "prefix"; });
            if (!hasExact && !exactish.length && cands.length) {
                const best = cands.slice().sort(function (a, b) { return b.w - a.w || ix.dfs.get(b.term) - ix.dfs.get(a.term); })[0];
                corrected.push(best.term);
            } else { corrected.push(tok); }
            groups.push({ tok: tok, cands: cands, isLast: isLast });
            i += 1;
        }
        return { groups: groups, corrected: corrected };
    }

    function bm25(ix, term, p) {
        const df = ix.dfs.get(term);
        const idf = Math.log(1 + (ix.N - df + 0.5) / (df + 0.5));
        const len = ix.lens[p.f][p.d] || 1;
        const norm = (p.tf * (K1 + 1)) / (p.tf + K1 * (1 - B + B * len / ix.avg[p.f]));
        return (ix.weights[p.f] !== undefined ? ix.weights[p.f] : 1) * idf * norm;
    }

    /* ---------- Query ---------- */
    function search(ix, raw, opts) {
        opts = opts || {};
        const q = parseQuery(raw);
        const res = { raw: raw, query: q, results: [], facets: {}, tagFacets: {}, suggestion: null, completion: "", partial: false, terms: new Set(), total: 0 };
        if (!q.words.length && !q.tags.length && !q.section) { return res; }
        const built = buildGroups(ix, q.words, q.partial);
        const groups = built.groups;
        const scores = new Map(); // doc -> {s, hits}
        groups.forEach(function (g, gi) {
            const best = new Map();
            g.cands.forEach(function (c) {
                const perDoc = new Map();
                ix.post.get(c.term).forEach(function (p) { perDoc.set(p.d, (perDoc.get(p.d) || 0) + bm25(ix, c.term, p) * c.w); });
                res.terms.add(c.term);
                perDoc.forEach(function (v, d) { if (!best.has(d) || best.get(d) < v) { best.set(d, v); } });
            });
            best.forEach(function (v, d) {
                const e = scores.get(d) || { s: 0, hits: 0 };
                e.s += v;
                e.hits += 1;
                scores.set(d, e);
            });
            g.index = gi;
        });
        let list = [];
        const need = groups.length;
        scores.forEach(function (e, d) { if (e.hits === need) { list.push({ d: d, s: e.s, partial: false }); } });
        if (!list.length && need > 1) {
            scores.forEach(function (e, d) { list.push({ d: d, s: e.s * Math.pow(e.hits / need, 2) * 0.5, partial: true }); });
            res.partial = list.length > 0;
        }
        if (!groups.length) { list = ix.docs.map(function (doc, d) { return { d: d, s: 1, partial: false }; }); }
        const joined = built.corrected.join(" ");
        const qfold = q.words.join(" ");
        list.forEach(function (r) {
            const t = ix.docFold[r.d];
            if (qfold && t === qfold) { r.s += 15; }
            else if (qfold && t.indexOf(qfold) === 0) { r.s += 7; }
            else if (qfold && t.indexOf(qfold) >= 0) { r.s += 3; }
            else if (joined && t.indexOf(joined) >= 0) { r.s += 2; }
        });
        /* tag / section filters + facets */
        if (q.tags.length) {
            list = list.filter(function (r) {
                const tags = (ix.docs[r.d].tags || []).map(fold);
                return q.tags.every(function (t) { return tags.indexOf(t) >= 0; });
            });
        }
        list.forEach(function (r) {
            const sec = ix.docs[r.d].section || "other";
            res.facets[sec] = (res.facets[sec] || 0) + 1;
            (ix.docs[r.d].tags || []).forEach(function (t) { res.tagFacets[t] = (res.tagFacets[t] || 0) + 1; });
        });
        const secFilter = opts.section || q.section;
        if (secFilter) { list = list.filter(function (r) { return fold(ix.docs[r.d].section || "") === fold(secFilter); }); }
        list.sort(function (a, b) { return b.s - a.s || (ix.docs[a.d].title || "").localeCompare(ix.docs[b.d].title || ""); });
        res.total = list.length;
        res.results = list.slice(0, opts.limit || 60).map(function (r) {
            const doc = ix.docs[r.d];
            return { doc: doc, score: r.s, partial: r.partial, snippet: snippet(doc, res.terms), titleHtml: highlight(doc.title || "", res.terms) };
        });
        /* spelling suggestion + completion */
        if (built.corrected.join(" ") !== q.words.join(" ") && q.words.length) { res.suggestion = built.corrected.join(" "); }
        if (q.partial && q.words.length) {
            const last = q.words[q.words.length - 1];
            const best = prefixTerms(ix, last, 3).filter(function (t) { return t.length > last.length; })[0];
            if (best) { res.completion = best.slice(last.length); }
        }
        return res;
    }

    /* ---------- Snippets / highlight ---------- */
    function highlight(text, termSet) {
        const src = String(text);
        let out = "";
        let last = 0;
        const re = /[\p{L}\p{N}]+/gu;
        let m;
        while ((m = re.exec(src))) {
            if (termSet.has(fold(m[0]))) {
                out += XN.util.esc(src.slice(last, m.index)) + "<mark>" + XN.util.esc(m[0]) + "</mark>";
                last = m.index + m[0].length;
            }
        }
        return out + XN.util.esc(src.slice(last));
    }
    function snippet(doc, termSet) {
        const fields = doc._fields || {};
        const order = Object.keys(fields).filter(function (f) { return f !== "title"; });
        for (let i = 0; i < order.length; i += 1) {
            const text = fieldText(fields[order[i]]).replace(/\s+/g, " ");
            const re = /[\p{L}\p{N}]+/gu;
            let m;
            while ((m = re.exec(text))) {
                if (termSet.has(fold(m[0]))) {
                    const from = Math.max(0, m.index - 48);
                    const part = text.slice(from, from + 130);
                    return { field: order[i], html: (from > 0 ? "… " : "") + highlight(part, termSet) + (from + 130 < text.length ? " …" : "") };
                }
            }
        }
        const first = order.length ? fieldText(fields[order[0]]).replace(/\s+/g, " ").slice(0, 110) : "";
        return { field: order[0] || "", html: XN.util.esc(first) };
    }

    /* ---------- Related items / classification ---------- */
    function related(ix, docIndex, n) {
        const mine = new Map();
        ix.post.forEach(function (list, t) {
            list.forEach(function (p) { if (p.d === docIndex) { mine.set(t, (mine.get(t) || 0) + p.tf * (ix.weights[p.f] || 1)); } });
        });
        const top = Array.from(mine.entries()).map(function (e) {
            const df = ix.dfs.get(e[0]);
            return { t: e[0], w: e[1] * Math.log(1 + ix.N / df) };
        }).sort(function (a, b) { return b.w - a.w; }).slice(0, 14);
        const score = new Map();
        top.forEach(function (it) {
            ix.post.get(it.t).forEach(function (p) { if (p.d !== docIndex) { score.set(p.d, (score.get(p.d) || 0) + it.w * 0.3); } });
        });
        const myTags = (ix.docs[docIndex].tags || []).map(fold);
        score.forEach(function (v, d) {
            const tags = (ix.docs[d].tags || []).map(fold);
            const shared = tags.filter(function (t) { return myTags.indexOf(t) >= 0; }).length;
            score.set(d, v + shared * 3);
        });
        return Array.from(score.entries()).sort(function (a, b) { return b[1] - a[1]; }).slice(0, n || 5).map(function (e) { return { doc: ix.docs[e[0]], score: e[1] }; });
    }
    /* naive Bayes on the section vocabularies: which section would this new text belong to? */
    function classify(ix, text) {
        const toks = tokens(text);
        const secs = Object.keys(ix.secCounts);
        if (!toks.length || !secs.length) { return null; }
        const V = ix.vocab.length || 1;
        const totalAll = secs.reduce(function (a, s) { return a + ix.secTotals[s]; }, 0);
        const logs = secs.map(function (s) {
            let l = Math.log((ix.secTotals[s] + 1) / (totalAll + secs.length));
            toks.forEach(function (t) { l += Math.log(((ix.secCounts[s][t] || 0) + 0.1) / (ix.secTotals[s] + 0.1 * V)); });
            return { section: s, l: l };
        }).sort(function (a, b) { return b.l - a.l; });
        const known = toks.filter(function (t) { return ix.post.has(t); }).length;
        if (!known) { return null; }
        const expSum = logs.reduce(function (a, e) { return a + Math.exp(e.l - logs[0].l); }, 0);
        return { section: logs[0].section, confidence: 1 / expSum, known: known };
    }

    /* ---------- Public registry / engine per mode ---------- */
    const providers = {};
    const cache = {};
    const api = (XN.search = {
        core: { fold: fold, tokens: tokens, phonetic: phonetic, damerau: damerau, trigrams: trigrams, createIndex: createIndex, search: search, related: related, classify: classify, highlight: highlight },
        /* register(mode, fn(data) -> docs): one provider per mode; calling again replaces it */
        register: function (mode, fn) { providers[mode] = fn; delete cache[mode]; },
        invalidate: function (mode) { if (mode) { delete cache[mode]; } else { Object.keys(cache).forEach(function (k) { delete cache[k]; }); } },
        /* docs of a mode: provider docs + one "actions" doc per navigable view */
        docs: function (mode) {
            const data = XN.data ? XN.data.get(mode) : null;
            let docs = providers[mode] && data ? providers[mode](data) : [];
            if (XN.views && XN.t) {
                XN.views.sections(mode).forEach(function (sec) {
                    sec.views.forEach(function (v) {
                        const title = XN.t(v.titleKey);
                        docs.push({ id: "cmd:" + v.id, section: "actions", title: title, fields: { title: title, keywords: (v.keywords || "") }, route: XN.router.href(v.id), icon: v.icon, meta: XN.t("search.go_to") });
                    });
                });
            }
            return docs;
        },
        engine: function (mode) {
            if (!cache[mode]) {
                const ix = createIndex(api.docs(mode));
                cache[mode] = {
                    ix: ix,
                    query: function (raw, opts) { return search(ix, raw, opts); },
                    related: function (docId, n) { const i = ix.docs.findIndex(function (d) { return d.id === docId; }); return i < 0 ? [] : related(ix, i, n); },
                    classify: function (text) { return classify(ix, text); },
                    size: ix.docs.length,
                    vocabSize: ix.vocab.length,
                };
            }
            return cache[mode];
        },
    });
    if (XN.bus) { XN.bus.on("pref:lang", function () { api.invalidate(); }); }
    if (typeof module !== "undefined" && module.exports) { module.exports = api; }
})();
