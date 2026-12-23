/* xnote POC - Profiler profile library: PURE functions (no DOM, no XN.* call), tested by tests/profiler/profile.test.js.
   What is known about a person beyond the entity fields: life events, photos, links, accounts, passwords, API keys, way of
   speaking, custom fields and the display options of the sheet. Every function takes the dataset `d` ({profiles, ...}). */
(function () {
    "use strict";

    const root = typeof window !== "undefined" ? window : globalThis;
    const XN = (root.XN = root.XN || {});
    const pr = (XN.profiler = XN.profiler || {});
    const prof = (pr.profile = {});

    const SECTIONS = ["life", "photos", "links", "accounts", "passwords", "apikeys", "speech", "custom"];
    const LIFE_KINDS = ["birth", "school", "diploma", "job", "move", "family", "other"];
    const LISTS = { life: "life", photos: "photos", links: "links", accounts: "accounts", passwords: "passwords", apikeys: "apiKeys", custom: "custom" };
    prof.SECTIONS = SECTIONS;
    prof.LIFE_KINDS = LIFE_KINDS;
    prof.ACCOUNT_STATUS = ["active", "private", "closed", "unknown"];

    function emptySpeech() {
        return { tone: "neutral", formality: 3, vocabulary: [], expressions: [], sentence: "medium", languages: [], emoji: "none", emojiList: [], typos: [], greeting: "", signature: "", description: "" };
    }
    prof.empty = function () {
        return { life: [], photos: [], links: [], accounts: [], passwords: [], apiKeys: [], speech: emptySpeech(), custom: [], display: { order: SECTIONS.slice(), hidden: {}, density: "comfortable" } };
    };
    /* the profile of a person, created empty on first use */
    prof.of = function (d, id) {
        d.profiles = d.profiles || {};
        if (!d.profiles[id]) { d.profiles[id] = prof.empty(); }
        const p = d.profiles[id];
        p.speech = Object.assign(emptySpeech(), p.speech);
        return p;
    };
    prof.listOf = function (p, section) { return p[LISTS[section]] || []; };
    prof.count = function (p, section) {
        if (section === "speech") { return p.speech.expressions.length + p.speech.vocabulary.length + p.speech.typos.length; }
        return prof.listOf(p, section).length;
    };

    /* ---------- editing: items carry the author and the date of the last change ---------- */
    function nextId(list, prefix) {
        let n = list.length + 1;
        while (list.some(function (x) { return x.id === prefix + n; })) { n += 1; }
        return prefix + n;
    }
    prof.save = function (p, section, values, stamp) {
        const list = p[LISTS[section]];
        const meta = { author: (stamp && stamp.author) || "", changed: (stamp && stamp.date) || "" };
        const old = values.id ? list.filter(function (x) { return x.id === values.id; })[0] : null;
        if (old) { Object.assign(old, values, meta); return old; }
        const item = Object.assign({}, values, meta, { id: nextId(list, section.charAt(0)) });
        list.push(item);
        if (section === "photos" && list.length === 1) { item.main = true; }
        return item;
    };
    prof.remove = function (p, section, id) {
        const list = p[LISTS[section]];
        const at = list.findIndex(function (x) { return x.id === id; });
        if (at < 0) { return false; }
        const gone = list.splice(at, 1)[0];
        if (section === "photos" && gone.main && list.length) { list[0].main = true; }
        return true;
    };
    prof.mainPhoto = function (p) { return p.photos.filter(function (x) { return x.main; })[0] || p.photos[0] || null; };
    prof.setMainPhoto = function (p, id) {
        if (!p.photos.some(function (x) { return x.id === id; })) { return false; }
        p.photos.forEach(function (x) { x.main = x.id === id; });
        return true;
    };

    /* ---------- display options ---------- */
    /* every known section once, in the saved order first */
    prof.order = function (p) {
        const seen = {};
        return (p.display.order || []).concat(SECTIONS).filter(function (s) {
            if (SECTIONS.indexOf(s) < 0 || seen[s]) { return false; }
            seen[s] = true;
            return true;
        });
    };
    prof.visible = function (p) { return prof.order(p).filter(function (s) { return !p.display.hidden[s]; }); };
    prof.move = function (p, section, delta) {
        const order = prof.order(p);
        const at = order.indexOf(section);
        const to = Math.max(0, Math.min(order.length - 1, at + delta));
        if (at < 0 || to === at) { return false; }
        order.splice(at, 1);
        order.splice(to, 0, section);
        p.display.order = order;
        return true;
    };
    prof.toggle = function (p, section) { p.display.hidden[section] = !p.display.hidden[section]; };

    /* ---------- events: the case timeline and the life events of every profile, in one shape ----------
       {id, date, time, kind, sub, title, who[], whereId, where, source, origin: "case" | "life"} */
    prof.events = function (d) {
        const placeIds = {};
        (d.entities || []).forEach(function (e) { if (e.type === "place") { placeIds[e.id] = true; } });
        const out = (d.timeline || []).map(function (t) {
            return { id: t.id, date: t.date, time: t.time || "", kind: t.kind, sub: "", title: t.title, who: t.entities.filter(function (id) { return !placeIds[id]; }),
                whereId: t.entities.filter(function (id) { return placeIds[id]; })[0] || "", where: "", source: t.source, origin: "case" };
        });
        Object.keys(d.profiles || {}).forEach(function (person) {
            d.profiles[person].life.forEach(function (ev) {
                out.push({ id: "life." + person + "." + ev.id, date: ev.date, time: "", kind: "life", sub: ev.kind, title: ev.title, who: [person].concat(ev.who || []),
                    whereId: ev.whereId || "", where: ev.where || "", source: ev.source || "", origin: "life" });
            });
        });
        return out.sort(function (a, b) {
            const ka = a.date + " " + a.time;
            const kb = b.date + " " + b.time;
            return ka < kb ? -1 : ka > kb ? 1 : 0;
        });
    };
    prof.eventsOf = function (d, id) { return prof.events(d).filter(function (e) { return e.who.indexOf(id) >= 0 || e.whereId === id; }); };
})();
