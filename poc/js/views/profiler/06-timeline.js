/* xnote POC - Profiler > Timeline: zoom decade / year / month, the age of the current person at each date, and a "go to" box
   ("18 ans" / "18 years", "2019", "mars 2021" / "March 2021": lib.parseGoto, pure and tested). Events of the current person are
   highlighted; the birth and the 18th birthday are shown as milestones. Route: #/profiler/timeline[/<event id>]. View id: profiler.timeline */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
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

    function eventRow(d, row, person, selected) {
        const age = person.born ? lib.ageAt(person.born, row.date) : null;
        const ageNode = age !== null ? h("span.pr-age", { title: XN.t("pr.tl.age_of", { name: person.name }) }, XN.t("pr.age", { n: age })) : null;
        if (row.mile) {
            return h("li.pr-tl-row.mile", h("span.pr-tl-date", pr.date(row.date)), h("span.pr-tl-body", XN.icon(row.mile === "born" ? "star" : "flag"), " ", h("b", XN.t("pr.tl.mile." + row.mile, { name: person.name }))), ageNode);
        }
        const t = row.event;
        const mine = t.entities.indexOf(person.id) >= 0;
        return h("li.pr-tl-row" + (mine ? ".mine" : "") + (selected === t.id ? ".sel" : ""), { id: "pr-ev-" + t.id },
            h("span.pr-tl-date", pr.date(t.date), t.time ? h("span.muted.xs", " " + t.time) : null),
            h("span.pr-tl-body", h("span.badge.pr-kind." + t.kind, XN.t("profiler.kind." + t.kind)), " ", h("span.pr-tl-title", pr.pick(t.title)),
                h("span.pr-tl-ents", t.entities.slice(0, 4).map(function (id) { const e = pr.entity(id); return e ? pr.entityLink(e) : null; }))),
            ageNode, h("span.pr-tl-src", pr.relBadge(lib.reliabilityOfSource(d, t.source), false), pr.sourceChip(t.source)));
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
            const levels = XN.ui.seg(LEVELS.map(function (l) { return { value: l, label: XN.t("pr.tl.level." + l) }; }), tl.level, function (v) { setCursor(v, tl.cursor); }, XN.t("pr.tl.zoom"));
            const nav = h("div.cluster",
                h("button.icon-btn", { type: "button", "aria-label": XN.t("pr.tl.prev"), disabled: tl.level === "decade", onclick: function () { setCursor(tl.level, shiftCursor(tl.level, tl.cursor, -1)); } }, XN.icon("left")),
                h("span.pr-tl-range", tl.level === "decade" ? XN.t("pr.tl.all") : (tl.level === "year" ? model.range.from.slice(0, 4) + "s" : model.range.from.slice(0, 4))),
                h("button.icon-btn", { type: "button", "aria-label": XN.t("pr.tl.next"), disabled: tl.level === "decade", onclick: function () { setCursor(tl.level, shiftCursor(tl.level, tl.cursor, 1)); } }, XN.icon("right")));

            /* go to box */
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
            const gotoBox = h("div.pr-goto", h("div.cluster", XN.icon("search"), input, h("button.btn.primary", { type: "button", onclick: function () { go(input.value); } }, XN.t("pr.tl.go"))),
                h("div.cluster", h("span.muted.xs", XN.t("pr.tl.examples")), examples.map(function (x) { return h("button.chip", { type: "button", onclick: function () { input.value = x; go(x); } }, x); })), msg);

            const only = h("label.small.nowrap", h("input", { type: "checkbox", checked: !!st.only, onchange: function (ev) { st.only = ev.target.checked; ctx.refresh(); } }), " " + XN.t("pr.tl.only", { name: person.name }));

            /* strip: one bar per bucket, click to zoom in */
            const strip = h("div.pr-strip", { role: "group", "aria-label": XN.t("pr.tl.strip") }, model.buckets.map(function (b) {
                const n = b.events.length;
                const cls = "pr-bucket" + (cursorBucket === b ? " cur" : "") + (n ? "" : " empty");
                return h("button", { type: "button", class: cls, title: bucketLabel(b) + ": " + n, onclick: function () { if (tl.level === "month") { setCursor("month", b.from); } else { setCursor(zoomIn(tl.level), b.from); } } },
                    h("span.pr-bar-wrap", h("span.pr-bar-fill", { style: { height: Math.max(n ? 6 : 0, Math.round((n / maxCount) * 100)) + "%" } })), h("span.pr-bucket-n", String(n)), h("span.pr-bucket-l", bucketLabel(b)));
            }));

            const groups = model.buckets.map(function (b) { return { b: b, rows: bucketRows(b, person, st.only) }; }).filter(function (g) { return g.rows.length; });
            const list = groups.length ? groups.map(function (g) {
                return h("section.pr-tl-group", h("h3", bucketLabel(g.b) + (g.b.level === "month" ? " " + g.b.y : ""), " ", h("span.badge", String(g.rows.length))), h("ul.pr-tl-list", g.rows.map(function (r) { return eventRow(d, r, person, tl.selected); })));
            }) : XN.ui.empty(XN.t("pr.tl.none"), "clock");

            const born = person.born ? h("div.small", XN.icon("user"), " ", h("b", person.name), " - " + XN.t("pr.tl.born_line", { date: pr.date(person.born), age: lib.ageAt(person.born, pr.today()) }), " ", pr.sourceChip(person.bornSource)) : h("div.small.muted", XN.t("pr.tl.no_born", { name: person.name }));

            const root = h("div", pr.head({ title: XN.t("pr.nav.timeline"), lead: XN.t("pr.tl.lead") }),
                XN.ui.card("", h("div.stack-l", h("div.toolbar", levels, nav, h("span.grow"), only), gotoBox, born, strip)), list);
            if (st.scroll) { st.scroll = false; setTimeout(function () { const el = document.getElementById("pr-ev-" + tl.selected); if (el) { el.scrollIntoView({ block: "center" }); } }, 0); }
            return root;
        },
    });
})();
