/* xnote POC - Profiler library: PURE functions (no DOM, no XN.* call), tested under node by tests/profiler/profiler.test.js.
   goto parser ("18 ans", "2019", "mars 2021"), age, timeline buckets, entity fields / reliability / last change,
   relations, citations, "answer" engine, fake sha256 fingerprint, AI-compact and Markdown exports.
   Every function takes the dataset `d` ({entities, relations, timeline, sources, media}) as its first argument. */
(function () {
    "use strict";

    const root = typeof window !== "undefined" ? window : globalThis;
    const XN = (root.XN = root.XN || {});
    const pr = (XN.profiler = XN.profiler || {});
    const lib = (pr.lib = {});

    const DEMO_TODAY = "2026-12-02";
    const SCORE = { verified: 2, probable: 1, rumor: 0 };
    const REL_ORDER = ["verified", "probable", "rumor"];

    /* ---------- small helpers ---------- */
    function pad2(n) { return (n < 10 ? "0" : "") + n; }
    function fold(text) { return String(text).normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase(); }
    function parts(iso) { return String(iso).split("-").map(Number); }
    function daysIn(y, m) { return new Date(Date.UTC(y, m, 0)).getUTCDate(); }
    function isoOf(y, m, d) { return String(y).padStart(4, "0") + "-" + pad2(m) + "-" + pad2(d); }
    function validDate(y, m, d) { return y >= 1000 && y <= 2999 && m >= 1 && m <= 12 && d >= 1 && d <= daysIn(y, m); }
    function pick(value, lang) {
        if (value && typeof value === "object" && !Array.isArray(value)) { return value[lang] !== undefined ? value[lang] : value.en; }
        return value;
    }
    function byId(list, id) {
        for (let i = 0; i < list.length; i += 1) { if (list[i].id === id) { return list[i]; } }
        return null;
    }
    lib.fold = fold;
    lib.pad2 = pad2;
    lib.isoOf = isoOf;
    lib.byId = byId;
    lib.pick = pick;
    /* language used to resolve bilingual {en, fr} values: the interface language (set by the model), forced during an export */
    let langOf = function () { return "en"; };
    let forcedLang = "";
    function L() { return forcedLang || langOf(); }
    lib.setLangSource = function (fn) { langOf = fn; };
    lib.text = function (value) { return pick(value, L()); };
    function withLang(lang, fn) {
        const before = forcedLang;
        forcedLang = lang || before;
        try { return fn(); } finally { forcedLang = before; }
    }
    lib.REL_ORDER = REL_ORDER;

    /* ---------- dates and ages ---------- */
    lib.ageAt = function (born, iso) {
        if (!born || !iso) { return null; }
        const b = parts(born);
        const t = parts(iso);
        let age = t[0] - b[0];
        if (t[1] < b[1] || (t[1] === b[1] && t[2] < b[2])) { age -= 1; }
        return age < 0 ? null : age;
    };
    lib.addYears = function (iso, n) {
        const p = parts(iso);
        const y = p[0] + n;
        return isoOf(y, p[1], Math.min(p[2], daysIn(y, p[1])));
    };
    /* range [from, to] (ISO, inclusive) of the decade / year / month containing `iso` */
    lib.rangeOf = function (level, iso) {
        const p = parts(iso);
        if (level === "decade") { const y = Math.floor(p[0] / 10) * 10; return { from: isoOf(y, 1, 1), to: isoOf(y + 9, 12, 31) }; }
        if (level === "year") { return { from: isoOf(p[0], 1, 1), to: isoOf(p[0], 12, 31) }; }
        return { from: isoOf(p[0], p[1], 1), to: isoOf(p[0], p[1], daysIn(p[0], p[1])) };
    };

    /* ---------- goto parser (pure) ---------- */
    const MONTHS = {
        january: 1, february: 2, march: 3, april: 4, may: 5, june: 6, july: 7, august: 8, september: 9, october: 10, november: 11, december: 12,
        jan: 1, feb: 2, mar: 3, apr: 4, jun: 6, jul: 7, aug: 8, sep: 9, sept: 9, oct: 10, nov: 11, dec: 12,
        janvier: 1, fevrier: 2, mars: 3, avril: 4, mai: 5, juin: 6, juillet: 7, aout: 8, septembre: 9, octobre: 10, novembre: 11, decembre: 12,
        janv: 1, fev: 2, avr: 4, juil: 7,
    };
    lib.monthIndex = function (word) { return MONTHS[fold(word).replace(/\.$/, "")] || 0; };
    function ok(kind, date, level, value) { return { ok: true, kind: kind, date: date, level: level, value: value === undefined ? null : value }; }
    function fail(reason) { return { ok: false, reason: reason }; }
    /* parseGoto("18 ans", {born, today}) -> {ok, kind: age|date|month|year|decade|today|birth, date, level, value} | {ok: false, reason: empty|no-born|unknown} */
    lib.parseGoto = function (text, opts) {
        opts = opts || {};
        const today = opts.today || DEMO_TODAY;
        const q = fold(text).replace(/'/g, "").replace(/[.,]/g, " ").replace(/\s+/g, " ").trim();
        let m;
        if (!q) { return fail("empty"); }
        if (/^(today|now|aujourdhui|maintenant)$/.test(q)) { return ok("today", today, "month"); }
        if (/^(birth|born|birthday|naissance|date de naissance|ne|nee)$/.test(q)) { return opts.born ? ok("birth", opts.born, "month") : fail("no-born"); }
        m = /^(?:(?:a|at|age|a l age de|age de)\s+)?(\d{1,3})\s*(?:ans?|years?(?:\s*old)?|yrs?|yo|y)$/.exec(q);
        if (m) { return opts.born ? ok("age", lib.addYears(opts.born, Number(m[1])), "month", Number(m[1])) : fail("no-born"); }
        m = /^(\d{4})-(\d{1,2})-(\d{1,2})$/.exec(q);
        if (m) { return validDate(+m[1], +m[2], +m[3]) ? ok("date", isoOf(+m[1], +m[2], +m[3]), "month") : fail("unknown"); }
        m = /^(\d{1,2})[/.](\d{1,2})[/.](\d{4})$/.exec(q);
        if (m) { return validDate(+m[3], +m[2], +m[1]) ? ok("date", isoOf(+m[3], +m[2], +m[1]), "month") : fail("unknown"); }
        m = /^(?:le |the |on )?(\d{1,2})(?:er|st|nd|rd|th)?\s+([a-z]+)\s+(\d{4})$/.exec(q);
        if (m && lib.monthIndex(m[2])) { return validDate(+m[3], lib.monthIndex(m[2]), +m[1]) ? ok("date", isoOf(+m[3], lib.monthIndex(m[2]), +m[1]), "month") : fail("unknown"); }
        m = /^([a-z]+)\s+(\d{1,2})(?:st|nd|rd|th)?\s+(\d{4})$/.exec(q);
        if (m && lib.monthIndex(m[1])) { return validDate(+m[3], lib.monthIndex(m[1]), +m[2]) ? ok("date", isoOf(+m[3], lib.monthIndex(m[1]), +m[2]), "month") : fail("unknown"); }
        m = /^([a-z]+)\s+(\d{4})$/.exec(q);
        if (m && lib.monthIndex(m[1])) { return ok("month", isoOf(+m[2], lib.monthIndex(m[1]), 1), "month"); }
        m = /^(\d{1,2})\s*[/-]\s*(\d{4})$/.exec(q);
        if (m && +m[1] >= 1 && +m[1] <= 12) { return ok("month", isoOf(+m[2], +m[1], 1), "month"); }
        m = /^(\d{4})\s*[/-]\s*(\d{1,2})$/.exec(q);
        if (m && +m[2] >= 1 && +m[2] <= 12) { return ok("month", isoOf(+m[1], +m[2], 1), "month"); }
        m = /^(?:(?:the|les)\s+)?(?:(annees|years|decade)\s+)?(\d{3})0\s?(s?)$/.exec(q);
        if (m && (m[1] || m[3])) { return ok("decade", isoOf(+(m[2] + "0"), 1, 1), "decade"); }
        m = /^(?:(?:the|les)\s+)?(?:annees\s+|years\s+)?(\d{2})s$/.exec(q);
        if (m) { const yy = +m[1]; return ok("decade", isoOf(yy >= 30 ? 1900 + yy : 2000 + yy, 1, 1), "decade"); }
        m = /^(\d{4})$/.exec(q);
        if (m && +m[1] >= 1000 && +m[1] <= 2999) { return ok("year", isoOf(+m[1], 1, 1), "year"); }
        return fail("unknown");
    };

    /* ---------- timeline buckets ---------- */
    function byDateTime(a, b) {
        const ka = a.date + " " + (a.time || "");
        const kb = b.date + " " + (b.time || "");
        return ka < kb ? -1 : ka > kb ? 1 : 0;
    }
    lib.sortEvents = function (events) { return events.slice().sort(byDateTime); };
    /* timelineModel(events, "decade"|"year"|"month", cursorIso) -> {level, range, buckets: [{id, level, from, to, y, m, events}]}
       decade: one bucket per decade between the first and the last event; year: the 10 years of the cursor decade;
       month: the 12 months of the cursor year. */
    lib.timelineModel = function (events, level, cursor) {
        const sorted = lib.sortEvents(events);
        const buckets = [];
        let range;
        function add(id, from, to, y, m) {
            buckets.push({ id: id, level: level, from: from, to: to, y: y, m: m, events: sorted.filter(function (e) { return e.date >= from && e.date <= to; }) });
        }
        if (level === "decade") {
            const first = sorted.length ? parts(sorted[0].date)[0] : parts(cursor)[0];
            const last = sorted.length ? parts(sorted[sorted.length - 1].date)[0] : first;
            const lo = Math.floor(Math.min(first, parts(cursor)[0]) / 10) * 10;
            const hi = Math.floor(Math.max(last, parts(cursor)[0]) / 10) * 10;
            for (let y = lo; y <= hi; y += 10) { add("d" + y, isoOf(y, 1, 1), isoOf(y + 9, 12, 31), y, 0); }
            range = { from: isoOf(lo, 1, 1), to: isoOf(hi + 9, 12, 31) };
        } else if (level === "year") {
            range = lib.rangeOf("decade", cursor);
            const y0 = parts(range.from)[0];
            for (let y = y0; y < y0 + 10; y += 1) { add("y" + y, isoOf(y, 1, 1), isoOf(y, 12, 31), y, 0); }
        } else {
            range = lib.rangeOf("year", cursor);
            const y = parts(cursor)[0];
            for (let mo = 1; mo <= 12; mo += 1) { add("m" + y + "-" + pad2(mo), isoOf(y, mo, 1), isoOf(y, mo, daysIn(y, mo)), y, mo); }
        }
        return { level: level, range: range, buckets: buckets };
    };

    /* ---------- fake sha256 (64 hex chars, deterministic from a seed: NOT a real digest) ---------- */
    lib.fingerprint = function (seed) {
        let hsh = 2166136261;
        const text = String(seed);
        for (let i = 0; i < text.length; i += 1) { hsh ^= text.charCodeAt(i); hsh = Math.imul(hsh, 16777619); }
        let a = hsh >>> 0;
        let out = "";
        for (let i = 0; i < 8; i += 1) {
            a = (a + 0x6D2B79F5) >>> 0;
            let t = a;
            t = Math.imul(t ^ (t >>> 15), t | 1);
            t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
            out += ((t ^ (t >>> 14)) >>> 0).toString(16).padStart(8, "0");
        }
        return out;
    };
    lib.shortHash = function (hex) { return hex ? hex.slice(0, 8) + "…" + hex.slice(-6) : ""; };

    /* ---------- sources and reliability ---------- */
    lib.source = function (d, id) { return byId(d.sources, id); };
    lib.reliabilityOfSource = function (d, id) { const s = lib.source(d, id); return s ? s.reliability : "probable"; };
    lib.worst = function (list) {
        let best = "verified";
        list.forEach(function (r) { if (SCORE[r] < SCORE[best]) { best = r; } });
        return best;
    };
    lib.fromScore = function (avg) { return avg >= 1.5 ? "verified" : avg >= 0.75 ? "probable" : "rumor"; };

    /* ---------- entity fields (attribute history) ---------- */
    /* fields(d, e) -> [{key, current: row, rows: [rows, newest first], reliability}] in order of first appearance */
    lib.fields = function (d, e) {
        const order = [];
        const groups = {};
        e.attrs.forEach(function (row, i) {
            if (!groups[row.key]) { groups[row.key] = []; order.push(row.key); }
            groups[row.key].push({ key: row.key, value: lib.text(row.value), date: row.date, author: row.author, source: row.source, index: i });
        });
        return order.map(function (key) {
            const rows = groups[key].sort(function (a, b) { return a.date < b.date ? 1 : a.date > b.date ? -1 : b.index - a.index; });
            return { key: key, current: rows[0], rows: rows, reliability: lib.reliabilityOfSource(d, rows[0].source) };
        });
    };
    lib.current = function (d, e, key) {
        const f = lib.fields(d, e).filter(function (x) { return x.key === key; })[0];
        return f ? f.current : null;
    };
    /* reliability of an entity = the LOWEST reliability of its current fields (never an average: one rumour must show) */
    lib.entityReliability = function (d, e) {
        const f = lib.fields(d, e);
        return f.length ? lib.worst(f.map(function (x) { return x.reliability; })) : "probable";
    };
    /* true when the fields do not all have the same reliability */
    lib.entityMixed = function (d, e) {
        const f = lib.fields(d, e);
        return f.some(function (x) { return x.reliability !== f[0].reliability; });
    };
    lib.reliabilityCounts = function (d, e) {
        const out = { verified: 0, probable: 0, rumor: 0 };
        lib.fields(d, e).forEach(function (x) { out[x.reliability] += 1; });
        return out;
    };
    /* the most recent change of an entity: {date, author, key, value, source} or null */
    lib.lastChange = function (e) {
        let best = null;
        e.attrs.forEach(function (row, i) { if (!best || row.date > best.date || (row.date === best.date && i > best.index)) { best = { date: row.date, author: row.author, key: row.key, value: lib.text(row.value), source: row.source, index: i }; } });
        return best;
    };
    /* the latest changes of the whole case: [{entity, row}], newest first */
    lib.recentChanges = function (d, limit) {
        const out = [];
        d.entities.forEach(function (e) { e.attrs.forEach(function (row, i) { out.push({ entity: e, row: row, index: i }); }); });
        out.sort(function (a, b) { return a.row.date < b.row.date ? 1 : a.row.date > b.row.date ? -1 : b.index - a.index; });
        return out.slice(0, limit || 8);
    };

    /* ---------- relations, events, citations ---------- */
    lib.relationsOf = function (d, id) {
        const out = [];
        d.relations.forEach(function (r) {
            if (r.from === id) { out.push({ rel: r, other: byId(d.entities, r.to), dir: "out" }); }
            else if (r.to === id) { out.push({ rel: r, other: byId(d.entities, r.from), dir: "in" }); }
        });
        out.sort(function (a, b) { return a.rel.since < b.rel.since ? 1 : a.rel.since > b.rel.since ? -1 : 0; });
        return out.filter(function (x) { return x.other; });
    };
    lib.neighbours = function (d, id) {
        const seen = {};
        lib.relationsOf(d, id).forEach(function (x) { seen[x.other.id] = true; });
        return Object.keys(seen);
    };
    lib.eventsOf = function (d, id) { return lib.sortEvents(d.timeline.filter(function (t) { return t.entities.indexOf(id) >= 0; })); };
    lib.mediaOf = function (d, id) { return (d.media || []).filter(function (m) { return m.entities.indexOf(id) >= 0; }); };
    /* what cites a source: {attrs: [{entity, row}], relations: [...], events: [...], media: [...]} */
    lib.citations = function (d, sourceId) {
        const out = { attrs: [], relations: [], events: [], media: [] };
        d.entities.forEach(function (e) {
            e.attrs.forEach(function (row) { if (row.source === sourceId) { out.attrs.push({ entity: e, row: row }); } });
            if (e.bornSource === sourceId && e.born) { out.attrs.push({ entity: e, row: { key: "born", value: e.born, date: e.born, author: "", source: sourceId } }); }
        });
        out.relations = d.relations.filter(function (r) { return r.source === sourceId; });
        out.events = d.timeline.filter(function (t) { return t.source === sourceId; });
        out.media = (d.media || []).filter(function (m) { return m.source === sourceId; });
        return out;
    };
    lib.citationCount = function (d, sourceId) {
        const c = lib.citations(d, sourceId);
        return c.attrs.length + c.relations.length + c.events.length + c.media.length;
    };
    /* sources used by an entity (attrs, relations, events), unique ids in order of first use */
    lib.sourcesOfEntity = function (d, e) {
        const ids = [];
        function add(id) { if (id && ids.indexOf(id) < 0) { ids.push(id); } }
        if (e.bornSource) { add(e.bornSource); }
        e.attrs.forEach(function (row) { add(row.source); });
        lib.relationsOf(d, e.id).forEach(function (x) { add(x.rel.source); });
        lib.eventsOf(d, e.id).forEach(function (t) { add(t.source); });
        return ids;
    };

    /* ---------- answer engine ---------- */
    const KINDS = [
        { id: "birth", words: ["birth", "born", "birthday", "naissance", "ne", "nee", "anniversaire", "dob", "date de naissance"] },
        { id: "age", words: ["age", "ans", "years", "old", "how old", "quel age"] },
        { id: "address", words: ["address", "adresse", "residence", "reside", "live", "lives", "home", "habite", "domicile", "where", "location", "lieu"] },
        { id: "phone", words: ["phone", "telephone", "tel", "mobile", "number", "numero", "portable", "gsm", "call", "appel"] },
        { id: "email", words: ["email", "mail", "e-mail", "courriel", "mel"] },
        { id: "employer", words: ["employer", "employeur", "company", "societe", "entreprise", "works", "work", "travaille", "boss", "organisation", "organization"] },
        { id: "job", words: ["job", "poste", "role", "title", "fonction", "metier", "position", "profession", "occupation"] },
        { id: "accounts", words: ["account", "accounts", "compte", "comptes", "username", "pseudo", "handle", "social", "forum", "login"] },
        { id: "contacts", words: ["contact", "contacts", "knows", "connait", "associates", "associes", "relations", "friends", "amis", "colleague", "colleagues", "collegues"] },
        { id: "web", words: ["domain", "domains", "domaine", "site", "web", "ip", "host", "server"] },
        { id: "last", words: ["last", "dernier", "derniere", "recent", "latest", "event", "evenement", "seen", "vu"] },
    ];
    lib.ANSWER_KINDS = KINDS.map(function (k) { return k.id; });
    /* equal, a prefix typed so far ("addr"), or a plural / short suffix ("phones") */
    function tokenMatches(token, word) {
        return token === word || (token.length >= 3 && word.length > token.length && word.indexOf(token) === 0)
            || (word.length >= 3 && token.length > word.length && token.length - word.length <= 2 && token.indexOf(word) === 0);
    }
    lib.matchKinds = function (query) {
        const q = fold(query).replace(/['’]/g, " ").replace(/[?!.,]/g, " ").replace(/\s+/g, " ").trim();
        if (!q) { return []; }
        const tokens = q.split(" ");
        return KINDS.filter(function (k) {
            return k.words.some(function (w) { return w.indexOf(" ") >= 0 ? q.indexOf(w) >= 0 : tokens.some(function (t) { return tokenMatches(t, w); }); });
        }).map(function (k) { return k.id; });
    };
    function item(d, kind, value, extra) {
        const src = extra && extra.source;
        return Object.assign({ kind: kind, value: value, source: src || "", reliability: src ? lib.reliabilityOfSource(d, src) : "probable" }, extra || {});
    }
    function relatedOfType(d, e, types, relTypes) {
        return lib.relationsOf(d, e.id).filter(function (x) { return types.indexOf(x.other.type) >= 0 && (!relTypes || relTypes.indexOf(x.rel.type) >= 0); });
    }
    function answerKind(d, e, kind, today) {
        const out = [];
        const cur = function (key) { return lib.current(d, e, key); };
        const fieldItems = function (k, key) { lib.fields(d, e).filter(function (f) { return f.key === key; }).forEach(function (f) { out.push(item(d, k, f.current.value, { source: f.current.source, date: f.current.date, author: f.current.author, entityId: e.id })); }); };
        if (kind === "birth" && e.born) { out.push(item(d, kind, e.born, { source: e.bornSource || "", date: e.born, entityId: e.id })); }
        if (kind === "age" && e.born) { out.push(item(d, kind, String(lib.ageAt(e.born, today)), { source: e.bornSource || "", date: e.born, entityId: e.id, note: "born" })); }
        if (kind === "address") {
            fieldItems(kind, "residence");
            fieldItems(kind, "address");
            relatedOfType(d, e, ["place"], ["lives_in"]).forEach(function (x) {
                const addr = lib.current(d, x.other, "address");
                if (addr) { out.push(item(d, kind, addr.value, { source: addr.source, date: addr.date, author: addr.author, entityId: x.other.id })); }
            });
        }
        if (kind === "phone") {
            fieldItems(kind, "phone");
            relatedOfType(d, e, ["phone"], ["uses"]).forEach(function (x) { out.push(item(d, kind, x.other.name, { source: x.rel.source, date: x.rel.since, entityId: x.other.id })); });
            if (e.type === "phone") { out.push(item(d, kind, e.name, { entityId: e.id, source: e.attrs[0] ? e.attrs[0].source : "" })); }
        }
        if (kind === "email") {
            fieldItems(kind, "email");
            relatedOfType(d, e, ["email"], ["uses"]).forEach(function (x) { out.push(item(d, kind, x.other.name, { source: x.rel.source, date: x.rel.since, entityId: x.other.id })); });
            if (e.type === "email") { out.push(item(d, kind, e.name, { entityId: e.id, source: e.attrs[0] ? e.attrs[0].source : "" })); }
        }
        if (kind === "employer") {
            relatedOfType(d, e, ["org"], ["works_for", "contractor_of", "director_of", "client_of"]).filter(function (x) { return x.dir === "out"; }).forEach(function (x) { out.push(item(d, kind, x.other.name, { source: x.rel.source, date: x.rel.since, entityId: x.other.id, note: x.rel.type })); });
            if (e.type === "org") { relatedOfType(d, e, ["person", "org"], ["owns", "director_of"]).filter(function (x) { return x.dir === "in"; }).forEach(function (x) { out.push(item(d, kind, x.other.name, { source: x.rel.source, date: x.rel.since, entityId: x.other.id, note: x.rel.type })); }); }
        }
        if (kind === "job") {
            const f = lib.fields(d, e).filter(function (x) { return x.key === "job"; })[0];
            if (f) { out.push(item(d, kind, f.current.value, { source: f.current.source, date: f.current.date, author: f.current.author, entityId: e.id, note: f.rows.length > 1 ? f.rows[1].value : "" })); }
        }
        if (kind === "accounts") {
            relatedOfType(d, e, ["account"], ["uses"]).forEach(function (x) {
                const platform = lib.current(d, x.other, "platform");
                out.push(item(d, kind, x.other.name, { source: x.rel.source, date: x.rel.since, entityId: x.other.id, note: platform ? platform.value : "" }));
            });
            if (e.type === "account") { const p = cur("platform"); out.push(item(d, kind, e.name, { entityId: e.id, source: p ? p.source : "", note: p ? p.value : "" })); }
        }
        if (kind === "contacts") {
            lib.relationsOf(d, e.id).filter(function (x) { return x.other.type === "person"; }).forEach(function (x) { out.push(item(d, kind, x.other.name, { source: x.rel.source, date: x.rel.since, entityId: x.other.id, note: x.rel.type, dir: x.dir })); });
        }
        if (kind === "web") {
            relatedOfType(d, e, ["domain", "ip"]).forEach(function (x) { out.push(item(d, kind, x.other.name, { source: x.rel.source, date: x.rel.since, entityId: x.other.id, note: x.rel.type })); });
            lib.neighbours(d, e.id).forEach(function (nid) {
                const n = byId(d.entities, nid);
                if (n && n.type === "domain") { relatedOfType(d, n, ["ip"]).forEach(function (x) { out.push(item(d, kind, x.other.name, { source: x.rel.source, date: x.rel.since, entityId: x.other.id, note: "resolves_to" })); }); }
            });
        }
        if (kind === "last") {
            const ev = lib.eventsOf(d, e.id).filter(function (t) { return t.date <= today; });
            const t = ev[ev.length - 1];
            if (t) { out.push(item(d, kind, pick(t.title, L()), { eventId: t.id, source: t.source, date: t.date, entityId: e.id })); }
        }
        return out;
    }
    lib.answerKind = function (d, e, kind, today) { return answerKind(d, e, kind, today || DEMO_TODAY); };
    /* generic fallback: attribute keys / values containing the text */
    function genericMatches(d, e, q) {
        const f = fold(q).trim();
        const out = [];
        if (f.length < 3) { return out; }
        lib.fields(d, e).forEach(function (x) {
            if (fold(x.key).indexOf(f) >= 0 || fold(x.current.value).indexOf(f) >= 0) { out.push(item(d, "field", x.current.value, { source: x.current.source, date: x.current.date, author: x.current.author, entityId: e.id, key: x.key })); }
        });
        return out;
    }
    /* answer(d, entity, query, {today}) -> {kinds: [ids], items: [...]} (items grouped by `kind` in the view) */
    lib.answer = function (d, e, query, opts) {
        const today = (opts && opts.today) || DEMO_TODAY;
        const kinds = lib.matchKinds(query);
        let items = [];
        kinds.forEach(function (k) { items = items.concat(answerKind(d, e, k, today)); });
        if (!items.length) { items = genericMatches(d, e, query); }
        return { kinds: kinds, items: items };
    };
    /* ready answers: the kinds that really have an answer for this entity */
    lib.readyKinds = function (d, e, today) {
        return lib.ANSWER_KINDS.filter(function (k) { return answerKind(d, e, k, today || DEMO_TODAY).length > 0; });
    };

    /* ---------- exports ---------- */
    function labelOf(t, key, fallback) { const s = t ? t(key) : key; return s === undefined || s === key || /^⟦/.test(s) ? fallback : s; }
    function clean(text) { return String(text).replace(/\s+/g, " ").trim(); }
    function entityScope(d, o) {
        if (!o.scope || o.scope === "case") { return { entities: d.entities, focus: null, relations: d.relations, events: lib.sortEvents(d.timeline) }; }
        const focus = byId(d.entities, o.scope);
        const near = lib.neighbours(d, focus.id);
        return {
            entities: [focus].concat(near.map(function (id) { return byId(d.entities, id); })), focus: focus,
            relations: d.relations.filter(function (r) { return r.from === focus.id || r.to === focus.id; }), events: lib.eventsOf(d, focus.id),
        };
    }
    function scopeSources(d, sc) {
        const ids = [];
        function add(id) { if (id && ids.indexOf(id) < 0) { ids.push(id); } }
        sc.entities.forEach(function (e) { if (!sc.focus || e === sc.focus) { if (e.bornSource) { add(e.bornSource); } e.attrs.forEach(function (row) { add(row.source); }); } });
        sc.relations.forEach(function (r) { add(r.source); });
        sc.events.forEach(function (t) { add(t.source); });
        return d.sources.filter(function (s) { return ids.indexOf(s.id) >= 0; });
    }
    lib.scopeSources = function (d, o) { return scopeSources(d, entityScope(d, o || {})); };

    /* AI compact (rtk-like): one line per fact, prefixes E / R / T / S, no decoration. */
    lib.exportCompact = function (d, o) { o = o || {}; return withLang(o.lang || "en", function () { return exportCompact(d, o); }); };
    function exportCompact(d, o) {
        o = o || {};
        const lang = o.lang || "en";
        const today = o.today || DEMO_TODAY;
        const sc = entityScope(d, o);
        const lines = [];
        lines.push("case " + d.base.name + " | compact | " + today + " | scope " + (sc.focus ? sc.focus.id : "case") + " | lang " + lang);
        lines.push("# E entity, R relation, T event, S source; key=value @date source reliability");
        sc.entities.forEach(function (e) {
            const full = !sc.focus || e === sc.focus;
            const head = ["E " + e.id, e.name, e.type];
            if (e.born) { head.push("b" + e.born + " (" + lib.ageAt(e.born, today) + "y)"); }
            if (full) {
                head.push("rel " + lib.entityReliability(d, e) + (lib.entityMixed(d, e) ? " mixed" : ""));
                const lc = lib.lastChange(e);
                if (lc) { head.push("last " + lc.date + " " + lc.author); }
            } else { head.unshift("~"); }
            lines.push(head.join(" | "));
            if (!full) { return; }
            if (e.aliases.length) { lines.push(" aka " + e.aliases.join("; ")); }
            if (e.tags.length) { lines.push(" tags " + e.tags.join(",")); }
            lib.fields(d, e).forEach(function (f) {
                const prev = f.rows.slice(1).map(function (r) { return r.value + " @" + r.date; });
                lines.push(" " + f.key + "=" + f.current.value + " @" + f.current.date + " " + f.current.source + " " + f.reliability + (prev.length ? " (was " + prev.join("; ") + ")" : ""));
            });
        });
        sc.relations.forEach(function (r) { lines.push("R " + r.from + " " + r.type + " " + r.to + " " + r.since + (r.until ? ".." + r.until : "") + " " + r.source + " " + lib.reliabilityOfSource(d, r.source) + (r.note ? " \"" + clean(pick(r.note, lang)) + "\"" : "")); });
        sc.events.forEach(function (t) { lines.push("T " + t.date + (t.time ? " " + t.time : "") + " " + t.kind + " " + clean(pick(t.title, lang)) + " | " + t.entities.join(",") + " | " + t.source); });
        if (o.sources !== false) {
            scopeSources(d, sc).forEach(function (s) { lines.push("S " + s.id + " " + s.reliability + " " + s.kind + " " + s.date + " " + clean(pick(s.title, lang)) + (s.url ? " " + s.url : s.file ? " file:" + s.file : "") + (s.sha256 ? " sha256:" + s.sha256.slice(0, 16) + "…" : "")); });
        }
        return lines.join("\n") + "\n";
    };

    function mdCell(text) { return String(text).replace(/\|/g, "\\|").replace(/\n/g, " "); }
    function entityMarkdown(d, e, o, lines, level) {
        const t = o.t;
        const lang = o.lang || "en";
        const today = o.today || DEMO_TODAY;
        const h = level === 1 ? "#" : "##";
        const h2 = level === 1 ? "##" : "###";
        lines.push(h + " " + e.name);
        const meta = [labelOf(t, "profiler.type." + e.type, e.type), labelOf(t, "profiler.reliability." + lib.entityReliability(d, e), lib.entityReliability(d, e))];
        if (e.born) { meta.push(e.born + " (" + lib.ageAt(e.born, today) + ")"); }
        lines.push("", "_" + meta.join(" · ") + "_", "");
        lines.push(clean(pick(e.summary, lang)), "");
        if (e.aliases.length) { lines.push("**" + labelOf(t, "pr.md.aliases", "Aliases") + ":** " + e.aliases.join(", "), ""); }
        const lc = lib.lastChange(e);
        if (lc) { lines.push("**" + labelOf(t, "pr.md.last_change", "Last change") + ":** " + lc.date + " · " + lc.author, ""); }
        const fields = lib.fields(d, e);
        if (fields.length) {
            lines.push(h2 + " " + labelOf(t, "pr.md.fields", "Fields"), "");
            lines.push("| " + [labelOf(t, "pr.md.field", "Field"), labelOf(t, "pr.md.value", "Value"), labelOf(t, "pr.md.source", "Source"), labelOf(t, "pr.md.reliability", "Reliability"), labelOf(t, "pr.md.date", "Date"), labelOf(t, "pr.md.author", "Author")].join(" | ") + " |");
            lines.push("|---|---|---|---|---|---|");
            fields.forEach(function (f) {
                lines.push("| " + [labelOf(t, "pr.key." + f.key, f.key), mdCell(f.current.value), f.current.source, labelOf(t, "profiler.reliability." + f.reliability, f.reliability), f.current.date, f.current.author].join(" | ") + " |");
            });
            lines.push("");
        }
        const rels = lib.relationsOf(d, e.id);
        if (rels.length) {
            lines.push(h2 + " " + labelOf(t, "pr.md.relations", "Relations"), "");
            rels.forEach(function (x) {
                const label = labelOf(t, "profiler.rel." + x.rel.type, x.rel.type.replace(/_/g, " "));
                const text = x.dir === "out" ? label + " **" + x.other.name + "**" : "**" + x.other.name + "** " + label + " " + e.name;
                lines.push("- " + text + " (" + x.rel.since + (x.rel.until ? " → " + x.rel.until : "") + ", " + x.rel.source + ")" + (x.rel.note ? " — " + clean(pick(x.rel.note, lang)) : ""));
            });
            lines.push("");
        }
        const events = lib.eventsOf(d, e.id);
        if (events.length) {
            lines.push(h2 + " " + labelOf(t, "pr.md.events", "Events"), "");
            events.forEach(function (ev) {
                const age = e.born ? lib.ageAt(e.born, ev.date) : null;
                lines.push("- **" + ev.date + "**" + (ev.time ? " " + ev.time : "") + " — " + clean(pick(ev.title, lang)) + " (" + ev.source + (age !== null ? ", " + age + " " + labelOf(t, "pr.md.years", "y") : "") + ")");
            });
            lines.push("");
        }
    }
    lib.exportMarkdown = function (d, o) { o = o || {}; return withLang(o.lang || "en", function () { return exportMarkdown(d, o); }); };
    function exportMarkdown(d, o) {
        o = o || {};
        const t = o.t;
        const lang = o.lang || "en";
        const today = o.today || DEMO_TODAY;
        const sc = entityScope(d, o);
        const lines = [];
        if (sc.focus) {
            lines.push("# " + d.base.name + " — " + sc.focus.name, "", "> " + labelOf(t, "pr.md.generated", "Generated") + " " + today, "");
            entityMarkdown(d, sc.focus, o, lines, 2);
        } else {
            lines.push("# " + d.base.name, "", "> " + labelOf(t, "pr.md.generated", "Generated") + " " + today + " · " + d.entities.length + " " + labelOf(t, "pr.md.entities", "entities") + " · " + d.relations.length + " " + labelOf(t, "pr.md.relations", "relations") + " · " + d.timeline.length + " " + labelOf(t, "pr.md.events", "events"), "");
            d.entities.forEach(function (e) { entityMarkdown(d, e, o, lines, 2); });
        }
        if (o.sources !== false) {
            lines.push("## " + labelOf(t, "pr.md.sources", "Sources"), "");
            lines.push("| " + ["id", labelOf(t, "pr.md.title", "Title"), labelOf(t, "pr.md.reliability", "Reliability"), labelOf(t, "pr.md.date", "Date"), labelOf(t, "pr.md.reference", "Reference"), "sha256"].join(" | ") + " |");
            lines.push("|---|---|---|---|---|---|");
            scopeSources(d, sc).forEach(function (s) {
                lines.push("| " + [s.id, mdCell(pick(s.title, lang)), labelOf(t, "profiler.reliability." + s.reliability, s.reliability), s.date, s.url ? "<" + s.url + ">" : s.file ? "`" + s.file + "`" : "", s.sha256 ? "`" + s.sha256.slice(0, 16) + "…`" : ""].join(" | ") + " |");
            });
            lines.push("");
        }
        return lines.join("\n");
    };
})();
