/* xnote - FAKE BACKEND of the JSON API, M5 part: the search routes of docs/dev/api/M5-5A.md (GET /b/{b}/search) and M5-5B.md
   (complete, related, classify, palette recents, GET /search across the bases), in memory, so the demo and the node tests run the
   palette and the list filters on the same shapes as the server. The ranking is the client matcher (10a-match.js: the tiers that the
   C++ engine ported), not FTS5: the order can differ from the server on big bases, never the shapes, limits and error codes.
   fake-api.js calls XN.fakeApi.m5(env) once per fake server; the handler answers a request or returns null.
     handler.base(req, parts, query) -> Promise | null    parts = ["b", base, "search" | "complete" | "palette", ...]
     handler.global(req, parts, query) -> Promise | null  GET /search */
(function () {
    "use strict";

    const XN = window.XN;
    const fakeApi = XN.fakeApi || (XN.fakeApi = {});
    const TIERS = ["exact", "prefix", "word", "substring", "fuzzy"]; // Best first (the order of the server)
    const KIND_RE = /^[a-z0-9_]{1,32}$/;
    const LANG_RE = /^[a-z]{2,3}$/;
    const CTRL_RE = /[\u0000-\u001f\u007f]/;
    const MAX_Q = 256; // Bytes of a query
    const MAX_RECENTS = 8;
    const SNIPPET = 130; // Characters of a body snippet
    const SKIP = { settings: true, blobs: true, trash: true, purge: true, graph: true, history: true, palette: true }; // Lists that are not records

    /* ---------- Text of a record ---------- */
    function pick(value) {
        if (value && typeof value === "object" && !Array.isArray(value)) { return String(value[XN.state.get("lang")] || value.en || value[Object.keys(value)[0]] || ""); }
        return value === undefined || value === null ? "" : String(value);
    }
    function titleOf(kind, rec) {
        const d = rec.data || {};
        if (kind === "journal") { return String(d.date || rec.id); }
        if (kind === "rows" && d.cells) { const k = Object.keys(d.cells)[0]; return k ? pick(d.cells[k]) : rec.id; }
        return pick(d.title || d.name || d.label) || rec.id;
    }
    function bodyOf(rec) {
        const d = rec.data || {};
        const out = [];
        ["body", "desc", "excerpt", "caption", "code", "note", "text", "site", "page"].forEach(function (k) { if (d[k]) { out.push(pick(d[k])); } });
        if (d.cells) { Object.keys(d.cells).forEach(function (k) { out.push([].concat(d.cells[k]).map(pick).join(" ")); }); }
        return out.join(" ").replace(/\s+/g, " ").trim();
    }
    function tagsOf(rec) { return Array.isArray(rec.data && rec.data.tags) ? rec.data.tags.map(String) : []; }
    function utf8(text) { return unescape(encodeURIComponent(text)).length; }

    fakeApi.m5 = function (env) {
        const bases = env.bases;
        const reply = env.reply;
        const fail = env.fail;
        const bad = env.bad;
        const recents = {}; // base -> [key]: RAM of the "server" only
        const indexes = {}; // base -> {state, pending, progress}: set by the tests to play the fill of migration 3 (default: ready)

        function docsOf(base, kinds) {
            const out = [];
            Object.keys(bases[base].kinds).filter(function (k) { return !SKIP[k] && (!kinds.length || kinds.indexOf(k) >= 0); }).forEach(function (kind) {
                bases[base].kinds[kind].forEach(function (rec) {
                    out.push({ kind: kind, rec: rec, title: titleOf(kind, rec), tags: tagsOf(rec), body: bodyOf(rec) });
                });
            });
            return out;
        }
        /* q, kinds, lang, limit of 5.A section 5.1; an Error answer or the parsed query */
        function parse(query, maxLimit, defLimit) {
            const q = String(query.q || "").trim();
            if (utf8(q) > MAX_Q || CTRL_RE.test(q)) { return { error: fail(400, "search.invalid_query", "Invalid query", { detail: utf8(q) > MAX_Q ? "q: over 256 bytes" : "q: control character" }) }; }
            const words = q.split(/\s+/).filter(Boolean);
            const tags = words.filter(function (w) { return w.charAt(0) === "#" && w.length > 1; }).map(function (w) { return XN.search.normalize(w.slice(1)); });
            const kinds = query.kinds ? String(query.kinds).split(",").filter(Boolean) : [];
            words.forEach(function (w) { const m = /^(?:in|section):(.+)$/i.exec(w); if (m) { kinds.push(m[1].toLowerCase()); } });
            if (words.length > 16 || tags.length > 8) { return { error: fail(400, "search.invalid_query", "Invalid query", { detail: "q: too many words" }) }; }
            if (kinds.some(function (k) { return !KIND_RE.test(k); }) || kinds.length > 16) { return { error: fail(400, "storage.invalid_kind", "Invalid kind") }; }
            if (query.lang !== undefined && !LANG_RE.test(query.lang)) { return { error: bad("lang") }; }
            let limit = defLimit;
            if (query.limit !== undefined) {
                if (!/^\d+$/.test(query.limit)) { return { error: bad("limit") }; }
                limit = Number(query.limit);
                if (limit === 0 || limit > maxLimit) { limit = maxLimit; }
            }
            const plain = words.filter(function (w) { return !(w.charAt(0) === "#" && w.length > 1) && !/^(?:in|section):./i.test(w); });
            return { q: q, text: plain.join(" "), words: plain.map(XN.search.normalize), tags: tags, kinds: kinds, lang: query.lang || XN.state.get("lang") || "en", limit: limit, partial: !/\s$/.test(String(query.q || "")) };
        }
        function snippet(text, ranges) {
            if (text.length <= SNIPPET) { return { text: text, ranges: ranges, cut: [false, false] }; }
            const from = Math.max(0, (ranges[0] ? ranges[0][0] : 0) - 40);
            const to = Math.min(text.length, from + SNIPPET);
            const kept = ranges.filter(function (r) { return r[0] >= from && r[1] <= to; }).map(function (r) { return [r[0] - from, r[1] - from]; });
            return { text: text.slice(from, to), ranges: kept, cut: [from > 0, to < text.length] };
        }
        /* every match of one base, ranked: [{kind, rec, doc, tier, score, ranges}] */
        function matches(base, p) {
            const docs = docsOf(base, p.kinds).filter(function (d) {
                const folded = d.tags.map(XN.search.normalize);
                return p.tags.every(function (t) { return folded.indexOf(t) >= 0; });
            });
            if (!p.text) { return p.tags.length ? docs.map(function (d) { return { doc: d, tier: "exact", score: 1, ranges: {} }; }) : []; }
            const ranked = XN.search.rank(docs, p.text, { fields: [{ key: "title", weight: 1 }, { key: "tags", weight: 0.85, get: function (d) { return d.tags.join(" "); } }, { key: "body", weight: 0.62 }] });
            const out = ranked.map(function (r) { return { doc: r.item, tier: r.tier, score: Math.round(r.score * 1000) / 1000, ranges: r.ranges, updated: r.item.rec.updated }; });
            out.sort(function (a, b) { return TIERS.indexOf(a.tier) - TIERS.indexOf(b.tier) || b.score - a.score || String(b.updated).localeCompare(String(a.updated)); });
            return out;
        }
        function result(m, lang, base) {
            const d = m.doc;
            const highlights = [];
            if (m.ranges.tags && m.ranges.tags.length) { highlights.push({ field: "tags", text: d.tags.join(" "), ranges: m.ranges.tags, cut: [false, false] }); }
            if (m.ranges.body && m.ranges.body.length) { highlights.push(Object.assign({ field: "body" }, snippet(d.body, m.ranges.body))); }
            const out = { kind: d.kind, id: d.rec.id, rev: d.rec.rev, updated: d.rec.updated, lang: lang, tier: m.tier, score: m.score,
                title: { field: "title", text: d.title, ranges: m.ranges.title || [], cut: [false, false] }, highlights: highlights.slice(0, 2), tags: d.tags.slice() };
            if (base !== undefined) { out.base = base; }
            return out;
        }
        function facets(found) {
            const kinds = {};
            const tags = {};
            found.forEach(function (m) {
                kinds[m.doc.kind] = (kinds[m.doc.kind] || 0) + 1;
                m.doc.tags.forEach(function (t) { tags[t] = (tags[t] || 0) + 1; });
            });
            return { kinds: kinds, tags: Object.keys(tags).map(function (t) { return { tag: t, count: tags[t] }; }).sort(function (a, b) { return b.count - a.count; }).slice(0, 20) };
        }
        /* "did you mean" and the ghost completion, from the words of the base */
        function vocabulary(base) {
            const count = {};
            docsOf(base, []).forEach(function (d) { (d.title + " " + d.body + " " + d.tags.join(" ")).split(/[^0-9A-Za-zÀ-ÿ]+/).forEach(function (w) { const f = XN.search.normalize(w); if (f.length > 1) { count[f] = (count[f] || 0) + 1; } }); });
            return count;
        }
        function completion(base, p) {
            if (!p.partial || !p.words.length) { return ""; }
            const last = p.words[p.words.length - 1];
            const voc = vocabulary(base);
            const best = Object.keys(voc).filter(function (w) { return w.length > last.length && w.indexOf(last) === 0; }).sort(function (a, b) { return voc[b] - voc[a] || a.localeCompare(b); })[0];
            return best ? best.slice(last.length) : "";
        }
        function suggestion(base, p) {
            const voc = Object.keys(vocabulary(base));
            let changed = false;
            const words = p.words.map(function (w) {
                if (voc.indexOf(w) >= 0 || w.length < 3) { return w; }
                let best = null;
                voc.forEach(function (v) { const m = XN.search.match(w, v); if (m && m.tier === "fuzzy" && (!best || m.score > best.score)) { best = { score: m.score, text: v }; } });
                if (best) { changed = true; return best.text; }
                return w;
            });
            return changed ? words.join(" ") : null;
        }

        /* GET /b/{b}/search */
        function search(base, query) {
            const p = parse(query, 100, 20);
            if (p.error) { return p.error; }
            if (query.group !== undefined && query.group !== "kind") { return bad("group"); }
            const index = indexes[base] || { state: "ready", pending: 0, progress: 100 };
            const empty = { query: { words: p.words, tags: p.tags, kinds: p.kinds, lang: p.lang, partial: p.partial }, results: [], groups: [], facets: { kinds: {}, tags: [] }, total: 0, approx: false, orFallback: false, suggestion: null, completion: "", index: index };
            if (!p.text && !p.tags.length) { return reply(200, { data: empty, rev: bases[base].changes || 0, next: null }); }
            let found = matches(base, p);
            let orFallback = false;
            if (!found.length && p.words.length > 1) {
                const any = {};
                p.words.forEach(function (w) { matches(base, Object.assign({}, p, { text: w, words: [w] })).forEach(function (m) { const k = m.doc.kind + "/" + m.doc.rec.id; if (!any[k]) { any[k] = Object.assign({}, m, { hits: 0 }); } any[k].hits += 1; }); });
                found = Object.keys(any).map(function (k) { return any[k]; }).sort(function (a, b) { return b.hits - a.hits || b.score - a.score; });
                orFallback = found.length > 0;
            }
            const every = p.kinds.length ? matches(base, Object.assign({}, p, { kinds: [] })) : found; // facets.kinds of every kind (the tabs)
            const data = Object.assign(empty, { facets: { kinds: facets(every).kinds, tags: facets(found).tags }, total: found.length, orFallback: orFallback, completion: completion(base, p), suggestion: found.length ? null : suggestion(base, p) });
            if (query.group === "kind") {
                const per = Math.min(20, Math.max(1, query.limit ? Number(query.limit) || 6 : 6));
                const by = {};
                const order = [];
                found.forEach(function (m) { if (!by[m.doc.kind]) { by[m.doc.kind] = []; order.push(m.doc.kind); } by[m.doc.kind].push(m); });
                data.groups = order.map(function (k) { return { kind: k, count: by[k].length, results: by[k].slice(0, per).map(function (m) { return result(m, p.lang); }) }; });
                return reply(200, { data: data, rev: bases[base].changes || 0, next: null });
            }
            const offset = query.cursor ? Number(String(query.cursor).replace(/^o/, "")) : 0;
            if (query.cursor && !/^o\d+$/.test(query.cursor)) { return fail(400, "search.invalid_cursor", "Invalid cursor"); }
            const page = found.slice(offset, offset + p.limit);
            data.results = page.map(function (m) { return result(m, p.lang); });
            const end = offset + page.length;
            return reply(200, { data: data, rev: bases[base].changes || 0, next: end < found.length && end < 1000 ? "o" + end : null });
        }

        /* GET /b/{b}/complete */
        function complete(base, query) {
            const field = query.field || "word";
            if (["word", "title", "tag", "person", "section", "value"].indexOf(field) < 0) { return bad("field"); }
            const p = parse(query, 50, 10);
            if (p.error) { return p.error; }
            const q = XN.search.normalize(p.q);
            const items = [];
            function prefixRange(text) { const at = XN.search.normalize(text).indexOf(q); return q && at === 0 ? [[0, Math.min(text.length, q.length)]] : []; }
            function counted(map) {
                return Object.keys(map).filter(function (t) { return !q || XN.search.normalize(t).indexOf(q) === 0; }).sort(function (a, b) { return map[b] - map[a] || a.localeCompare(b); })
                    .map(function (t) { return { text: t, count: map[t], ranges: prefixRange(t), kind: null, id: null, tier: null }; });
            }
            if (field === "word") {
                const words = p.q.split(/\s+/);
                const last = XN.search.normalize(words[words.length - 1] || "");
                const voc = vocabulary(base);
                if (last) { Object.keys(voc).filter(function (w) { return w.indexOf(last) === 0; }).sort(function (a, b) { return voc[b] - voc[a] || a.localeCompare(b); }).forEach(function (w) { items.push({ text: w, count: voc[w], ranges: [[0, last.length]], kind: null, id: null, tier: null }); }); }
            } else if (field === "title") {
                if (q) { matches(base, Object.assign({}, p, { text: p.q })).filter(function (m) { return m.ranges.title && m.ranges.title.length && (m.tier === "exact" || m.tier === "prefix" || m.tier === "word"); }).forEach(function (m) { items.push({ text: m.doc.title, count: null, ranges: m.ranges.title, kind: m.doc.kind, id: m.doc.rec.id, tier: m.tier }); }); }
            } else if (field === "tag" || field === "section") {
                const map = {};
                docsOf(base, []).forEach(function (d) { if (field === "tag") { d.tags.forEach(function (t) { map[t] = (map[t] || 0) + 1; }); } else { map[d.kind] = (map[d.kind] || 0) + 1; } });
                items.push.apply(items, counted(map));
            } else if (field === "person") {
                const map = {};
                docsOf(base, []).forEach(function (d) { [].concat(d.rec.data.authors || d.rec.data.author || []).forEach(function (a) { if (typeof a === "string" && a) { map[a] = (map[a] || 0) + 1; } }); });
                items.push.apply(items, counted(map));
            } else {
                if (p.kinds.length !== 1 || !/^[A-Za-z0-9_-]{1,64}(\.[A-Za-z0-9_-]{1,64}){0,3}$/.test(query.prop || "")) { return bad(p.kinds.length !== 1 ? "kinds" : "prop"); }
                if (p.kinds[0] === "rows" && !query.table) { return bad("table"); }
                const map = {};
                docsOf(base, p.kinds).forEach(function (d) {
                    if (query.table && d.rec.data.table !== query.table) { return; }
                    let v = d.rec.data;
                    String(query.prop).split(".").forEach(function (k) { v = v && typeof v === "object" ? v[k] : undefined; });
                    [].concat(v === undefined || v === null ? [] : v).forEach(function (x) { if (typeof x !== "object" && String(x).length <= 200) { map[String(x)] = (map[String(x)] || 0) + 1; } });
                });
                items.push.apply(items, counted(map));
            }
            return reply(200, { data: { field: field, q: p.q, items: items.slice(0, p.limit) }, rev: bases[base].changes || 0 });
        }

        /* GET /b/{b}/search/related: shared words of the title and tags, shared tags */
        function related(base, query) {
            if (!KIND_RE.test(query.kind || "")) { return fail(400, "storage.invalid_kind", "Invalid kind"); }
            const list = bases[base].kinds[query.kind] || [];
            const self = list.filter(function (r) { return r.id === query.id; })[0];
            if (!self) { return fail(404, "storage.not_found", "No such record"); }
            const limit = Math.min(20, Math.max(1, Number(query.limit) || 5));
            const me = { title: titleOf(query.kind, self), tags: tagsOf(self) };
            const terms = Array.from(new Set(me.title.split(/\s+/).map(XN.search.normalize).filter(function (w) { return w.length > 2; }).concat(me.tags.map(XN.search.normalize))));
            const out = [];
            docsOf(base, []).forEach(function (d) {
                if (d.kind === query.kind && d.rec.id === self.id) { return; }
                const text = XN.search.normalize(d.title + " " + d.tags.join(" ") + " " + d.body);
                const shared = terms.filter(function (t) { return text.indexOf(t) >= 0; });
                if (!shared.length) { return; }
                const common = d.tags.filter(function (t) { return me.tags.indexOf(t) >= 0; }).length;
                out.push({ kind: d.kind, id: d.rec.id, rev: d.rec.rev, updated: d.rec.updated, title: d.title, tags: d.tags.slice(), score: Math.round((0.75 * shared.length / terms.length + 0.25 * Math.min(1, common / 3)) * 1000) / 1000, shared: shared });
            });
            out.sort(function (a, b) { return b.score - a.score; });
            return reply(200, { data: { results: out.slice(0, limit), terms: terms }, rev: bases[base].changes || 0 });
        }

        /* POST /b/{b}/search/classify: the kinds of the records that share the most words with the text */
        function classify(base, body) {
            if (!body || typeof body.text !== "string" || (body.title !== undefined && typeof body.title !== "string")) { return bad("text"); }
            if (utf8(body.text) > 65536) { return fail(413, "server.payload_too_large", "Text over 64 KiB"); }
            const words = Array.from(new Set(((body.title || "") + " " + body.text).split(/\s+/).map(XN.search.normalize).filter(function (w) { return w.length > 2; })));
            const votes = {};
            const tagVotes = {};
            let known = 0;
            docsOf(base, []).forEach(function (d) {
                const text = XN.search.normalize(d.title + " " + d.tags.join(" ") + " " + d.body);
                const n = words.filter(function (w) { return text.indexOf(w) >= 0; }).length;
                if (!n) { return; }
                known += 1;
                votes[d.kind] = (votes[d.kind] || 0) + n;
                d.tags.forEach(function (t) { tagVotes[t] = (tagVotes[t] || 0) + n; });
            });
            const total = Object.keys(votes).reduce(function (a, k) { return a + votes[k]; }, 0);
            const sections = Object.keys(votes).map(function (k) { return { section: k, score: Math.round(votes[k] / total * 1000) / 1000 }; }).sort(function (a, b) { return b.score - a.score; });
            const tagTotal = Object.keys(tagVotes).reduce(function (a, k) { return a + tagVotes[k]; }, 0);
            const tags = Object.keys(tagVotes).map(function (t) { return { tag: t, score: Math.round(tagVotes[t] / tagTotal * 1000) / 1000 }; }).sort(function (a, b) { return b.score - a.score; }).slice(0, 5);
            return reply(200, { data: { section: sections.length ? sections[0].section : null, confidence: sections.length ? sections[0].score : 0, known: known, sections: sections, tags: tags }, rev: bases[base].changes || 0 });
        }

        /* GET / PUT /b/{b}/palette/recents */
        function paletteRecents(base, req) {
            if (req.method === "GET") { return reply(200, { data: { items: (recents[base] || []).slice() }, rev: bases[base].changes || 0 }); }
            const items = req.body && req.body.items;
            if (!Array.isArray(items) || items.length > MAX_RECENTS || items.some(function (k) { return typeof k !== "string" || !k || utf8(k) > 160 || CTRL_RE.test(k); })) { return bad("items"); }
            recents[base] = items.filter(function (k, i) { return items.indexOf(k) === i; });
            return reply(200, { data: { items: recents[base].slice() }, rev: bases[base].changes || 0 });
        }

        const handler = {};
        handler.base = function (req, parts, query) {
            const base = parts[1];
            const what = parts[2];
            if (what === "search" && parts.length === 3 && req.method === "GET") { return search(base, query); }
            if (what === "search" && parts[3] === "related" && parts.length === 4 && req.method === "GET") { return related(base, query); }
            if (what === "search" && parts[3] === "classify" && parts.length === 4 && req.method === "POST") { return classify(base, req.body); }
            if (what === "search" && parts[3] === "status" && parts.length === 4 && req.method === "GET") { return reply(200, { data: { state: "ready", pending: 0, progress: 100, job: null }, rev: bases[base].changes || 0 }); }
            if (what === "complete" && parts.length === 3 && req.method === "GET") { return complete(base, query); }
            if (what === "palette" && parts[3] === "recents" && parts.length === 4 && (req.method === "GET" || req.method === "PUT")) { return paletteRecents(base, req); }
            if (what === "search" || what === "complete" || what === "palette") { return fail(405, "server.method_not_allowed", req.method + " is not allowed here"); }
            return null;
        };
        /* GET /search: the bases the window of `from` may see (an Open base sees only the Open ones), merged by tier, score, base order */
        handler.global = function (req, parts, query) {
            if (parts.length !== 1 || req.method !== "GET") { return fail(405, "server.method_not_allowed", req.method + " is not allowed here"); }
            if (!query.from) { return bad("from"); }
            const from = bases[query.from];
            if (!from) { return fail(404, "api.base_not_found", "Unknown base"); }
            if (from.info.locked) { return fail(423, "api.base_locked", "The base is locked"); }
            const p = parse(query, 50, 20);
            if (p.error) { return p.error; }
            const sensitive = function (info) { return info.kind !== "open" || info.level > 0 || !!info.sensitive || !!info.encrypted; };
            const order = [query.from].concat(Object.keys(bases).filter(function (id) { return id !== query.from; }).sort(function (a, b) { return bases[a].info.alias.localeCompare(bases[b].info.alias); }));
            const scope = order.filter(function (id) { return sensitive(from.info) || !sensitive(bases[id].info); });
            const merged = [];
            const searched = [];
            const skipped = [];
            scope.forEach(function (id, rank) {
                if (bases[id].info.locked) { skipped.push({ base: id, alias: bases[id].info.alias, reason: "locked" }); return; }
                const found = p.text || p.tags.length ? matches(id, p) : [];
                searched.push({ base: id, total: found.length, approx: false, index: { state: "ready", pending: 0, progress: 100 } });
                found.forEach(function (m) { merged.push({ m: m, base: id, rank: rank }); });
            });
            merged.sort(function (a, b) { return TIERS.indexOf(a.m.tier) - TIERS.indexOf(b.m.tier) || b.m.score - a.m.score || a.rank - b.rank; });
            const total = searched.reduce(function (a, s) { return a + s.total; }, 0);
            return reply(200, { data: { query: { words: p.words, tags: p.tags, kinds: p.kinds, lang: p.lang, partial: p.partial }, results: merged.slice(0, p.limit).map(function (x) { return result(x.m, p.lang, x.base); }), bases: searched, skipped: skipped, total: total }, rev: null });
        };
        handler.recents = recents;
        handler.indexes = indexes;
        return handler;
    };
})();
