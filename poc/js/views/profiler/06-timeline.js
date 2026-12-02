/* xnote POC - Profiler > Timeline: zoom decade / year / month, the age of the current person at each date, and a "go to" box
   ("18 ans" / "18 years", "2019", "mars 2021" / "March 2021": lib.parseGoto, pure and tested). Events of the current person are
   highlighted; the birth and the 18th birthday are shown as milestones. Route: #/profiler/timeline[/<event id>]. View id: profiler.timeline */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const lib = pr.lib;
    const LEVELS = ["decade", "year", "month"];

    function bucketLabel(b) {
        if (b.level === "decade") { return b.y + "s"; }
        if (b.level === "year") { return String(b.y); }
        return XN.i18n.date(b.from, "month").replace(/\s?\d{4}$/, "");
    }
    function zoomIn(level) { return level === "decade" ? "year" : "month"; }
    function shiftCursor(level, cursor, delta) {
        const p = cursor.split("-").map(Number);
        const years = level === "year" ? 10 : 1;
        return lib.isoOf(p[0] + delta * years, level === "month" ? p[1] : 1, 1);
    }

    /* rows of one bucket: real events plus the milestones of the current person that fall in the bucket */
    function bucketRows(b, person, only) {
        const rows = b.events.filter(function (t) { return !only || t.entities.indexOf(person.id) >= 0; }).map(function (t) { return { date: t.date, time: t.time || "", event: t }; });
        if (person.born) {
            const eighteen = lib.addYears(person.born, 18);
            if (person.born >= b.from && person.born <= b.to) { rows.push({ date: person.born, time: "", mile: "born" }); }
            if (eighteen >= b.from && eighteen <= b.to) { rows.push({ date: eighteen, time: "", mile: "adult" }); }
        }
        rows.sort(function (a, c) { const ka = a.date + a.time; const kc = c.date + c.time; return ka < kc ? -1 : ka > kc ? 1 : 0; });
        return rows;
    }

    /* one table per bucket: date, event (kind + title), people / things involved, age of the current person, reliability and source */
    function bucketTable(d, rows, person, selected) {
        return ui.table({
            caption: XN.t("pr.nav.timeline"), rows: rows, selected: selected, fixed: true, rowClass: function (r) { return r.mile ? "is-mark" : ""; }, rowId: function (r) { return r.event ? r.event.id : "mile-" + r.mile; },
            cols: [
                { key: "date", label: XN.t("pr.sheet.date"), width: "130px", render: function (r) {
                    const mine = r.event && r.event.entities.indexOf(person.id) >= 0;
                    return h("span.nowrap", mine ? ui.dot("accent", "") : null, mine ? " " : null, pr.date(r.date), r.time ? h("span.muted.xs", " " + r.time) : null);
                } },
                { key: "event", label: XN.t("pr.tl.col.event"), render: function (r) {
                    if (r.mile) { return h("span", XN.icon(r.mile === "born" ? "star" : "flag"), " ", h("b", XN.t("pr.tl.mile." + r.mile, { name: person.name }))); }
                    return h("span", ui.tag(XN.t("profiler.kind." + r.event.kind)), " ", h("b", pr.pick(r.event.title)));
                } },
                { key: "ents", label: XN.t("pr.tl.col.entities"), width: "24%", render: function (r) {
                    return r.event ? h("span.pr-tl-ents", r.event.entities.slice(0, 4).map(function (id) { const e = pr.entity(id); return e ? pr.entityLink(e) : null; })) : "";
                } },
                { key: "age", label: XN.t("pr.tl.col.age"), align: "num", width: "72px", render: function (r) {
                    const age = person.born ? lib.ageAt(person.born, r.date) : null;
                    return age !== null ? h("span.pr-age", { title: XN.t("pr.tl.age_of", { name: person.name }) }, XN.t("pr.age", { n: age })) : "";
                } },
                { key: "src", label: XN.t("pr.sheet.source"), width: "224px", render: function (r) { return r.event ? h("span.cluster", pr.relBadge(lib.reliabilityOfSource(d, r.event.source), false), pr.sourceChip(r.event.source)) : ""; } },
            ],
        });
    }

    XN.views.register("profiler.timeline", {
        titleKey: "pr.nav.timeline", icon: "clock", section: "main", order: 30, count: function (ctx) { return ctx.data.timeline.length; },
        render: function (ctx) {
            const d = ctx.data;
            const st = ctx.local;
            const tl = pr.tl;
            const person = pr.person();
            if (ctx.params[0] !== st.appliedParam) {
                st.appliedParam = ctx.params[0];
                const ev = ctx.params[0] ? lib.byId(d.timeline, ctx.params[0]) : null;
                if (ev) { tl.selected = ev.id; tl.cursor = ev.date; tl.level = "month"; st.scroll = true; }
            }
            const model = lib.timelineModel(d.timeline, tl.level, tl.cursor);
            const maxCount = Math.max(1, Math.max.apply(null, model.buckets.map(function (b) { return b.events.length; })));
            const cursorBucket = model.buckets.filter(function (b) { return tl.cursor >= b.from && tl.cursor <= b.to; })[0];

            function setCursor(level, date) { tl.level = level; tl.cursor = date; tl.selected = ""; ctx.refresh(); }
            const levels = ui.seg(LEVELS.map(function (l) { return { value: l, label: XN.t("pr.tl.level." + l) }; }), tl.level, function (v) { setCursor(v, tl.cursor); }, XN.t("pr.tl.zoom"));
            const nav = h("div.cluster",
                h("button.icon-btn", { type: "button", "aria-label": XN.t("pr.tl.prev"), disabled: tl.level === "decade", onclick: function () { setCursor(tl.level, shiftCursor(tl.level, tl.cursor, -1)); } }, XN.icon("left")),
                h("span.pr-tl-range", tl.level === "decade" ? XN.t("pr.tl.all") : (tl.level === "year" ? model.range.from.slice(0, 4) + "s" : model.range.from.slice(0, 4))),
                h("button.icon-btn", { type: "button", "aria-label": XN.t("pr.tl.next"), disabled: tl.level === "decade", onclick: function () { setCursor(tl.level, shiftCursor(tl.level, tl.cursor, 1)); } }, XN.icon("right")));

            /* go to: a date, a year or an age typed in the toolbar */
            const msg = h("div.small.pr-goto-msg", { role: "status" });
            const input = h("input", { type: "text", class: "pr-goto-input", "aria-label": XN.t("pr.tl.goto"), placeholder: XN.t("pr.tl.goto_ph"), autocomplete: "off", spellcheck: "false" });
            function go(text) {
                const g = pr.parseGoto(text);
                if (!g.ok) { msg.textContent = XN.t("pr.tl.goto_err." + g.reason, { name: person.name }); msg.className = "small pr-goto-msg bad"; return; }
                tl.level = g.level; tl.cursor = g.date; tl.selected = "";
                st.flash = g;
                ctx.refresh();
            }
            input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); go(input.value); } });
            if (st.flash) { msg.textContent = XN.t("pr.tl.goto_ok", { label: pr.gotoLabel(st.flash) }); msg.className = "small pr-goto-msg ok"; st.flash = null; }
            const examples = [XN.t("pr.tl.ex.age"), XN.t("pr.tl.ex.year"), XN.t("pr.tl.ex.month"), XN.t("pr.tl.ex.decade")];
            const gotoBox = h("div.pr-goto", XN.icon("search"), input, h("button.btn.sm", { type: "button", onclick: function () { go(input.value); } }, XN.t("pr.tl.go")));
            const only = h("label.small.nowrap", h("input", { type: "checkbox", checked: !!st.only, onchange: function (ev) { st.only = ev.target.checked; ctx.refresh(); } }), " " + XN.t("pr.tl.only", { name: person.name }));
            const groups = model.buckets.map(function (b) { return { b: b, rows: bucketRows(b, person, st.only) }; }).filter(function (g) { return g.rows.length; });
            const total = groups.reduce(function (n, g) { return n + g.rows.length; }, 0);
            const bar = ui.toolbar({ seg: levels, filters: [nav, gotoBox, only], count: pr.plural("pr.tl.count", total) });

            /* strip: one bar per bucket, click to zoom in */
            const strip = h("div.pr-strip", { role: "group", "aria-label": XN.t("pr.tl.strip") }, model.buckets.map(function (b) {
                const n = b.events.length;
                const cls = "pr-bucket" + (cursorBucket === b ? " cur" : "") + (n ? "" : " empty");
                return h("button", { type: "button", class: cls, title: bucketLabel(b) + ": " + n, onclick: function () { if (tl.level === "month") { setCursor("month", b.from); } else { setCursor(zoomIn(tl.level), b.from); } } },
                    h("span.pr-bar-wrap", h("span.pr-bar-fill", { style: { height: Math.max(n ? 6 : 0, Math.round((n / maxCount) * 100)) + "%" } })), h("span.pr-bucket-n", String(n)), h("span.pr-bucket-l", bucketLabel(b)));
            }));
            const born = person.born ? h("div.small", XN.icon("user"), " ", h("b", person.name), " - " + XN.t("pr.tl.born_line", { date: pr.date(person.born), age: lib.ageAt(person.born, pr.today()) }), " ", pr.sourceChip(person.bornSource)) : h("div.small.muted", XN.t("pr.tl.no_born", { name: person.name }));
            const overview = ui.panel({ title: XN.t("pr.tl.overview"), icon: "clock", footer: h("span", h("span.muted.xs", XN.t("pr.tl.examples") + " "), examples.map(function (x) { return h("button.chip", { type: "button", onclick: function () { input.value = x; go(x); } }, x); }), msg) }, h("div.stack-l", born, strip));

            const list = groups.length ? groups.map(function (g) {
                return ui.panel({ title: bucketLabel(g.b) + (g.b.level === "month" ? " " + g.b.y : ""), icon: "list", flush: true, count: g.rows.length }, bucketTable(d, g.rows, person, tl.selected));
            }) : ui.state({ kind: "empty", icon: "clock", title: XN.t("pr.tl.none"), action: st.only ? { label: XN.t("ui.reset"), icon: "refresh", onClick: function () { st.only = false; ctx.refresh(); } } : null });

            const root = pr.page({ title: XN.t("pr.nav.timeline"), lead: XN.t("pr.tl.lead") }, bar, overview, list);
            if (st.scroll) { st.scroll = false; setTimeout(function () { const el = document.querySelector(".pr-tl .sel, .page tr.sel"); if (el && el.scrollIntoView) { el.scrollIntoView({ block: "center" }); } }, 0); }
            return root;
        },
    });
})();
