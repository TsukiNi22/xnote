/* xnote POC - Profiler model: the DOM-side helpers shared by the Profiler views (current person, labels, badges, links,
   page wrapper with the quick person switch, search provider, palette actions). Namespace: XN.profiler (the pure functions
   live in XN.profiler.lib, see 00-lib.js). Edits are kept in memory only: a reload restores the fake data. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const pr = XN.profiler;
    const lib = pr.lib;
    const DEFAULT_PERSON = "elena-voss";
    let currentId = DEFAULT_PERSON;

    /* state shared by the timeline view and the palette ("go to a date"): zoom level, cursor day, selected event */
    pr.tl = { level: "year", cursor: "2024-10-17", selected: "", window: null };

    pr.data = function () { return XN.data.get("profiler"); };
    pr.entity = function (id) { return lib.byId(pr.data().entities, id); };
    pr.source = function (id) { return lib.byId(pr.data().sources, id); };
    pr.people = function () { return pr.data().entities.filter(function (e) { return e.type === "person"; }).sort(function (a, b) { return a.name < b.name ? -1 : 1; }); };
    const NOBODY = { id: "", type: "person", name: "", aliases: [], tags: [], attrs: [] }; // a base without any person yet
    pr.person = function () { return pr.entity(currentId) || pr.entity(DEFAULT_PERSON) || pr.people()[0] || NOBODY; };
    pr.flags = function () { return XN.state.flags(); };
    pr.today = function () { return XN.util.today(); };
    pr.touch = function () { XN.search.invalidate("profiler"); XN.bus.emit("data", { mode: "profiler" }); };

    /* ---------- labels ---------- */
    pr.typeIcon = function (type) { return (pr.data().typeIcon || {})[type] || "user"; };
    pr.typeLabel = function (type) { return XN.t("profiler.type." + type); };
    pr.relLabel = function (type) { return XN.i18n.has("profiler.rel." + type) ? XN.t("profiler.rel." + type) : type.replace(/_/g, " "); };
    pr.keyLabel = function (key) { return XN.i18n.has("pr.key." + key) ? XN.t("pr.key." + key) : key.replace(/[-_]/g, " "); };
    /* a text of the case or of a profile in the interface language (XN.content); pr.text(value) -> what to show, with the greyed
       "not translated" tag when it is missing; pr.langTag(value) -> that tag alone, or null */
    pr.pick = function (value) { return XN.content.text(value); };
    pr.langTag = function (value) { return XN.ui.langTag(XN.content.pick(value)); };
    pr.text = function (value) {
        if (XN.content.isMulti(value)) { return XN.ui.content(value); }
        const plain = XN.content.text(value);
        return plain === undefined || plain === null ? "" : String(plain);
    };
    lib.setLangSource(function () { return XN.i18n.lang; });
    /* the phone icon (the core set has none): the phone entities used the speaker icon */
    if (!XN.icons.has("phone")) { XN.icons.add("phone", "<path d='M5 4h4l2 5-2.5 1.5a11 11 0 0 0 5 5L15 13l5 2v4a2 2 0 0 1-2 2A16 16 0 0 1 3 6a2 2 0 0 1 2-2z'/>"); }
    pr.date = function (iso) { return XN.i18n.date(iso, "short"); };
    pr.ageText = function (born, iso) {
        const age = lib.ageAt(born, iso);
        return age === null ? "" : XN.t("pr.age", { n: age });
    };
    /* plural key pair: pr.plural("pr.x", n) uses "pr.x.one" / "pr.x.other" (not a literal XN.tn call, so tests/core/check.test.js reads the pair as a prefix) */
    pr.plural = function (key, n, params) { return XN.tn(key, n, params); };
    pr.fmtSize = function (bytes) { return XN.util.fmtSize(bytes); };
    /* the ISO date of a goto result described for a human ("18 years old: 14 Jun 1999") */
    pr.gotoLabel = function (g) {
        if (g.kind === "age") { return XN.t("pr.goto.age", { n: g.value, date: pr.date(g.date) }); }
        if (g.level === "decade") { return XN.t("pr.goto.decade", { y: g.date.slice(0, 4) }); }
        if (g.level === "year") { return XN.t("pr.goto.year", { y: g.date.slice(0, 4) }); }
        if (g.kind === "month") { return XN.i18n.date(g.date, "month"); }
        return pr.date(g.date);
    };

    /* ---------- small components ---------- */
    pr.relBadge = function (reliability, withIcon) {
        const icon = { verified: "shield", probable: "info", rumor: "alert" }[reliability] || "info";
        const kind = { verified: "ok", probable: "accent", rumor: "warn" }[reliability] || "";
        return h("span.tag.pr-rel." + reliability + (kind ? "." + kind : ""), { title: XN.t("pr.rel.hint." + reliability) }, withIcon === false ? null : XN.icon(icon), XN.t("profiler.reliability." + reliability));
    };
    /* reliability of a whole entity: the lowest value, plus a "mixed" mark when its fields disagree */
    pr.entRel = function (e) {
        const d = pr.data();
        const counts = lib.reliabilityCounts(d, e);
        const mixed = lib.entityMixed(d, e) ? h("span.tag.pr-mixed", { title: XN.t("pr.rel.mixed_hint", counts) }, XN.icon("sort"), XN.t("pr.rel.mixed")) : null;
        return h("span.pr-relgroup", pr.relBadge(lib.entityReliability(d, e)), mixed);
    };
    pr.sourceChip = function (id) {
        const src = pr.source(id);
        if (!src) { return null; }
        return h("a.chip.pr-src." + src.reliability, { href: XN.router.href("profiler.sources", id), title: pr.pick(src.title) + " - " + XN.t("profiler.reliability." + src.reliability) }, XN.icon("archive"), id);
    };
    pr.entityLink = function (entity, opts) {
        opts = opts || {};
        return h("a.pr-ent", { href: XN.router.href("profiler.entity", entity.id), title: pr.typeLabel(entity.type) }, XN.icon(pr.typeIcon(entity.type)), h("span", opts.text || entity.name));
    };
    pr.sensMark = function (title) {
        if (!pr.flags().sensitive) { return null; }
        return h("span.pr-sens", { title: title || XN.t("pr.sens.mark") }, XN.icon("fingerprint"));
    };
    pr.sensBanner = function () {
        if (!pr.flags().sensitive) { return null; }
        return h("div.callout.warn.pr-sensbanner", XN.icon("fingerprint"), h("span", XN.t("pr.sens.banner")));
    };

    /* ---------- the quick person switch (in the top bar on every Profiler view) ---------- */
    /* switchTo(id): change the current person and stay on the same view (entity / graph follow in the URL) */
    pr.switchTo = function (id) {
        if (!pr.entity(id)) { return; }
        currentId = id;
        const route = XN.router.current;
        XN.bus.emit("profiler:person", id);
        if (route && route.mode === "profiler" && (route.name === "entity" || route.name === "graph")) { XN.router.go(XN.router.href(route.viewId, id)); } else if (XN.shell && XN.shell.renderView) { XN.shell.renderView(); }
    };
    pr.setPerson = function (id) { if (pr.entity(id)) { currentId = id; } };
    pr.step = function (delta) {
        const people = pr.people();
        const at = people.findIndex(function (p) { return p.id === pr.person().id; });
        pr.switchTo(people[(at + delta + people.length) % people.length].id);
    };
    /* a Profiler screen: XN.ui.page with the eyebrow and the sensitive banner first; the quick person switch
       (00a-person-switch.js) goes to the top bar slot, or stands in for the eyebrow when the shell has no slot.
       opts = {title, lead, eyebrow, primary, secondary[], tabs, noSwitch, noSensBanner, wide}; the children follow. */
    pr.page = function (opts) {
        const kids = Array.prototype.slice.call(arguments, 1);
        const spec = Object.assign({}, opts, { eyebrow: opts.eyebrow || XN.t("mode.profiler") });
        const slot = !!(XN.shell && XN.shell.setTopbarSlot);
        const who = opts.noSwitch || !pr.personSwitch ? null : pr.personSwitch();
        if (slot) { XN.shell.setTopbarSlot(who); } else if (who) { spec.eyebrow = who; }
        return XN.ui.page.apply(null, [spec, opts.noSensBanner ? null : pr.sensBanner()].concat(kids));
    };

    /* [ and ] jump to the previous / next person from anywhere in the Profiler (not while typing) */
    document.addEventListener("keydown", function (ev) {
        const tag = (ev.target && ev.target.tagName) || "";
        if (tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT" || ev.ctrlKey || ev.metaKey || ev.altKey || XN.paletteOpen) { return; }
        const route = XN.router.current;
        if (!route || route.mode !== "profiler" || !XN.data.get("profiler")) { return; }
        if (ev.key === "[") { pr.step(-1); } else if (ev.key === "]") { pr.step(1); }
    });

    /* ---------- go to a date (shared by the timeline box and the palette) ---------- */
    pr.gotoDate = function (g) {
        pr.tl.level = g.level;
        pr.tl.cursor = g.date;
        pr.tl.selected = "";
        pr.tl.window = null;
        XN.router.go(XN.router.href("profiler.timeline"));
    };
    pr.parseGoto = function (text) { return lib.parseGoto(text, { born: pr.person().born, today: pr.today() }); };

    /* ---------- search provider (entities, events, sources, media): nothing secret, aliases and current values indexed ---------- */
    XN.search.register("profiler", function (data) {
        const docs = [];
        data.entities.forEach(function (e) {
            const typeLabel = XN.t("profiler.type." + e.type);
            docs.push({ id: "entity:" + e.id, section: "entities", title: e.name, tags: e.tags.concat([e.type]), route: XN.router.href("profiler.entity", e.id), icon: pr.typeIcon(e.type), meta: typeLabel,
                fields: { alias: e.aliases.join(" "), subtitle: typeLabel, body: pr.pick(e.summary) + " " + lib.fields(data, e).map(function (f) { return f.key + " " + f.current.value; }).join(" ") } });
        });
        pr.profile.events(data).forEach(function (t) {
            const names = t.who.concat(t.whereId ? [t.whereId] : []).map(function (id) { const e = lib.byId(data.entities, id); return e ? e.name : id; });
            docs.push({ id: "event:" + t.id, section: "timeline", title: pr.pick(t.title), tags: [t.kind], route: XN.router.href("profiler.timeline", t.id), icon: "clock", meta: t.date, fields: { alias: t.date, body: names.join(" ") } });
        });
        data.sources.forEach(function (s) {
            docs.push({ id: "source:" + s.id, section: "sources", title: pr.pick(s.title), tags: [s.kind, s.reliability], route: XN.router.href("profiler.sources", s.id), icon: "archive", meta: XN.t("profiler.reliability." + s.reliability),
                fields: { alias: s.id, body: pr.pick(s.note) + " " + s.date + " " + (s.url || s.file) } });
        });
        (data.media || []).forEach(function (m) {
            docs.push({ id: "media:" + m.id, section: "media", title: m.title, tags: m.tags, route: XN.router.href("profiler.entity", m.entities[0]), icon: XN.viewers.icon(m.type), meta: XN.t("media.type." + m.type), fields: { body: m.caption + " " + m.type } });
        });
        return docs.concat(pr.findingDocs ? pr.findingDocs(data) : []);
    });

    /* ---------- palette actions: go to a person, go to a date, answer, export ---------- */
    XN.palette.addAction("profiler", function (query) {
        const q = lib.fold(query).trim();
        const rows = [];
        if (q.length < 2) { return rows; }
        if (pr.lookupRows) { pr.lookupRows(query).forEach(function (r) { rows.push(r); }); }
        XN.search.filter(pr.people(), query, { fields: ["name", "aliases"] }).slice(0, 3).forEach(function (p) {
            rows.push({ title: XN.t("pr.palette.person", { name: p.name }), icon: "user", meta: XN.t("pr.palette.person_meta"), run: function () { pr.setPerson(p.id); XN.router.go(XN.router.href("profiler.entity", p.id)); } });
        });
        const g = pr.parseGoto(query);
        if (g.ok) { rows.push({ title: XN.t("pr.palette.goto", { label: pr.gotoLabel(g) }), icon: "clock", meta: XN.t("pr.palette.goto_meta", { name: pr.person().name }), run: function () { pr.gotoDate(g); } }); }
        const ans = lib.answer(pr.data(), pr.person(), query, { today: pr.today() });
        if (ans.kinds.length && ans.items.length) {
            rows.push({ title: XN.t("pr.palette.answer", { name: pr.person().name, value: ans.items[0].value }), icon: "bolt", meta: XN.t("pr.palette.answer_meta"), run: function () { XN.router.go(XN.router.href("profiler.answer", query)); } });
        }
        if (/export|pdf|markdown|compact|print|imprim/.test(q)) {
            ["compact", "markdown", "pdf"].forEach(function (f) {
                rows.push({ title: XN.t("pr.palette.export", { format: XN.t("pr.export.fmt." + f), name: pr.person().name }), icon: "download", meta: XN.t("pr.palette.export_meta"), run: function () { XN.router.go(XN.router.href("profiler.export", f)); } });
            });
        }
        return rows;
    });
})();
