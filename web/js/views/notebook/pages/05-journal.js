/* xnote POC - Notebook > Journal, day by day: week strip and mini calendar to move, the editor of the chosen day on top (mood,
   text, tags, linked tasks and events, quick add, templates), then the earlier days under their date, with search, filters and
   "on this day". Route: #/notebook/journal[/<YYYY-MM-DD>]. View id: notebook.journal. Also defines nb.weekdayNames and
   nb.dayGrid (the mini month shared with the calendar). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const nb = XN.notebook;
    const t = XN.t;
    const jr = nb.jr;
    const cal = nb.cal;
    const U = XN.util;
    const PAGE = 7; // earlier days shown before "Show more"
    const TEMPLATES = ["daily", "meeting", "field", "week"];

    nb.weekdayNames = function (style) {
        const out = [];
        for (let i = 0; i < 7; i += 1) { out.push(new Intl.DateTimeFormat(XN.i18n.locale(), { weekday: style || "short" }).format(new Date(2024, 0, 1 + i))); }
        return out;
    };
    nb.monthTitle = function (iso) { const d = U.parseISO(iso); return new Intl.DateTimeFormat(XN.i18n.locale(), { month: "long", year: "numeric" }).format(d); };

    /* arrows / Home / End / PageUp / PageDown over day buttons (data-day): opts {box, draw(iso) -> void, shown(iso) -> bool} */
    function dayKeys(box, show) {
        box.addEventListener("keydown", function (ev) {
            const from = ev.target.getAttribute ? ev.target.getAttribute("data-day") : null;
            if (!from || ev.altKey || ev.ctrlKey || ev.metaKey) { return; }
            const to = cal.keyMove(from, ev.key, ev.shiftKey);
            if (!to) { return; }
            ev.preventDefault();
            show(to);
        });
    }
    function focusDay(box, iso) {
        let found = null;
        Array.prototype.slice.call(box.querySelectorAll("[data-day]")).forEach(function (el) {
            const on = el.getAttribute("data-day") === iso;
            el.setAttribute("tabindex", on ? "0" : "-1");
            if (on) { found = el; }
        });
        if (found) { found.focus(); }
    }

    /* the mini month: opts {selected, marks(iso) -> bool, onPick(iso), label} -> node */
    nb.dayGrid = function (opts) {
        let month = opts.selected;
        let cursor = opts.selected;
        const title = h("span.nb-mini-title", { "aria-live": "polite" });
        const grid = h("div.nb-mini-grid", { role: "grid", "aria-label": opts.label });
        function draw() {
            title.textContent = nb.monthTitle(month);
            XN.clear(grid);
            grid.appendChild(h("div.nb-mini-row", { role: "row" }, nb.weekdayNames("narrow").map(function (n) { return h("span.nb-mini-wd", { role: "columnheader" }, n); })));
            cal.monthWeeks(month).forEach(function (week) {
                grid.appendChild(h("div.nb-mini-row", { role: "row" }, week.map(function (iso) {
                    const outside = iso.slice(0, 7) !== month.slice(0, 7);
                    const marked = opts.marks && opts.marks(iso);
                    return h("button.nb-mini-day" + (outside ? ".outside" : "") + (iso === U.today() ? ".today" : "") + (iso === opts.selected ? ".sel" : "") + (marked ? ".has" : ""), {
                        type: "button", role: "gridcell", "data-day": iso, tabindex: iso === cursor ? "0" : "-1", "aria-selected": String(iso === opts.selected), "aria-current": iso === U.today() ? "date" : null,
                        "aria-label": XN.i18n.date(iso, "long"), onclick: function () { opts.onPick(iso); },
                    }, String(Number(iso.slice(8))));
                })));
            });
            if (!grid.querySelector("[tabindex=\"0\"]")) {
                const first = grid.querySelector("[data-day=\"" + month.slice(0, 7) + "-01\"]");
                if (first) { first.setAttribute("tabindex", "0"); }
            }
        }
        function step(n) { month = cal.addMonths(month, n); cursor = month; draw(); }
        dayKeys(grid, function (iso) { cursor = iso; if (iso.slice(0, 7) !== month.slice(0, 7)) { month = iso; draw(); } focusDay(grid, iso); });
        draw();
        return h("div.nb-mini",
            h("div.nb-mini-head", h("button.icon-btn.sq", { type: "button", title: t("nb.cal.prev"), "aria-label": t("nb.cal.prev"), onclick: function () { step(-1); } }, XN.icon("left")), title,
                h("button.icon-btn.sq", { type: "button", title: t("nb.cal.next"), "aria-label": t("nb.cal.next"), onclick: function () { step(1); } }, XN.icon("right"))),
            grid);
    };

    function weekStrip(ctx, date, entries) {
        let shown = date;
        const names = nb.weekdayNames("short");
        const box = h("div.nb-week", { role: "group", "aria-label": t("nb.journal.week") });
        const label = h("span.nb-week-label", { "aria-live": "polite" });
        function draw() {
            XN.clear(box);
            const week = cal.week(shown);
            label.textContent = nb.monthTitle(week[3]) + " - " + t("nb.cal.week_n", { n: cal.weekNumber(shown) });
            week.forEach(function (iso, i) {
                const entry = entries[iso];
                box.appendChild(h("button.nb-week-day" + (iso === date ? ".sel" : "") + (iso === U.today() ? ".today" : "") + (entry ? ".has" : ""), {
                    type: "button", "data-day": iso, "data-fk": "week:" + iso, tabindex: iso === shown ? "0" : "-1", "aria-pressed": String(iso === date), "aria-current": iso === U.today() ? "date" : null,
                    "aria-label": XN.i18n.date(iso, "long") + ", " + t(entry ? "nb.journal.has_entry" : "nb.journal.no_entry"), onclick: function () { pick(ctx, iso, "week:" + iso); },
                }, h("span.nb-week-name", names[i]), h("span.nb-week-num", String(Number(iso.slice(8)))), h("span.nb-week-mark" + (entry ? ".m" + entry.mood : ""), { "aria-hidden": "true" })));
            });
        }
        function step(days) { shown = U.addDays(shown, days); draw(); }
        dayKeys(box, function (iso) { shown = iso; draw(); focusDay(box, iso); });
        draw();
        const nav = function (icon, key, days) { return h("button.icon-btn.sq", { type: "button", title: t(key), "aria-label": t(key), onclick: function () { step(days); } }, XN.icon(icon)); };
        return h("section.nb-weekbar", h("div.nb-weekbar-head", label,
            date === U.today() ? null : h("a.btn.sm", { href: XN.router.href("notebook.journal", U.today()) }, t("ui.today"))),
        h("div.nb-weekbar-row", nav("left", "nb.journal.week_prev", -7), box, nav("right", "nb.journal.week_next", 7)));
    }

    function pick(ctx, iso, fk) {
        ctx.local.focus = fk || null;
        ctx.go(XN.router.href("notebook.journal", iso));
    }

    /* the text of the day being written, kept when the view redraws or another day is visited */
    function draftOf(ctx, date, entry) {
        const st = ctx.local;
        st.drafts = st.drafts || {};
        const kept = st.drafts[date];
        if (!kept || !(kept.dirty || kept.waiting)) { // an untouched draft follows the entry, which may change elsewhere
            st.drafts[date] = { body: entry ? entry.body : "", mood: entry ? entry.mood : 3, tags: entry ? (entry.tags || []).join(" ") : "", tasks: entry ? (entry.tasks || []).slice() : [], events: entry ? (entry.events || []).slice() : [], dirty: false };
        }
        return st.drafts[date];
    }

    /* save a draft into the journal; false when there is nothing to write */
    jr.save = function (data, date, draft) {
        const body = draft.body.trim();
        if (!body) { return false; }
        let entry = jr.byDate(data.journal)[date];
        if (!entry) { entry = { date: date }; data.journal.push(entry); data.journal.sort(function (a, b) { return a.date < b.date ? 1 : -1; }); }
        entry.body = body;
        entry.mood = draft.mood;
        entry.tags = draft.tags.split(/[\s,]+/).map(function (x) { return x.replace(/^#/, ""); }).filter(function (x, i, all) { return x && all.indexOf(x) === i; });
        entry.tasks = draft.tasks.slice();
        entry.events = draft.events.slice();
        jr.mergeTags(entry, body);
        return true;
    };

    function linker(ctx, draft, kind, list, onChange) {
        const data = ctx.data;
        const find = function (id) { return U.byId(kind === "tasks" ? data.tasks : data.events, id); };
        const free = (kind === "tasks" ? data.tasks.filter(function (x) { return !x.done; }) : data.events).filter(function (x) { return draft[kind].indexOf(x.id) < 0; });
        const key = kind === "tasks" ? "nb.journal.link_task" : "nb.journal.link_event";
        const select = h("select.nb-link-select", { "aria-label": t(key), "data-fk": "link:" + kind },
            h("option", { value: "" }, t(key) + "..."), free.map(function (x) { return h("option", { value: x.id }, (x.date ? XN.i18n.date(x.date, "day") + " - " : "") + x.title); }));
        select.addEventListener("change", function () { if (select.value) { draft[kind].push(select.value); onChange("link:" + kind); } });
        return h("div.nb-linked",
            h("span.nb-linked-title", XN.icon(kind === "tasks" ? "tasks" : "calendar"), t("nb.journal." + kind)),
            list.length ? h("ul.nb-chips-list", list.map(function (id) {
                const x = find(id);
                if (!x) { return null; }
                return h("li.nb-chip", h("a", { href: kind === "tasks" ? XN.router.href("notebook.tasks", x.id) : XN.router.href("notebook.calendar", x.date) }, x.title),
                    h("button.icon-btn", { type: "button", "aria-label": t("nb.journal.unlink", { title: x.title }), onclick: function () { draft[kind].splice(draft[kind].indexOf(id), 1); onChange("link:" + kind); } }, XN.icon("close")));
            })) : h("span.muted.small", t("nb.journal.none_linked")),
            select);
    }

    function editor(ctx, date, entry) {
        const draft = draftOf(ctx, date, entry);
        const status = h("span.nb-status", { role: "status" });
        function mark() { status.textContent = draft.dirty ? t("nb.journal.unsaved") : (entry ? t("nb.journal.written") : ""); status.classList.toggle("dirty", draft.dirty); }
        const area = h("textarea.nb-journal-text", { rows: 10, placeholder: t("nb.journal.placeholder"), "aria-label": t("nb.journal.entry_for", { date: XN.i18n.date(date, "long") }), "data-fk": "jtext" });
        area.value = draft.body;
        area.addEventListener("input", function () { draft.body = area.value; draft.dirty = true; mark(); });
        const tags = h("input", { type: "text", value: draft.tags, "data-fk": "jtags" });
        tags.addEventListener("input", function () { draft.tags = tags.value; draft.dirty = true; mark(); });
        function redraw(key) { draft.dirty = true; nb.kit.redraw(ctx.refresh, key); }

        const moods = h("div.nb-moods", { role: "radiogroup", "aria-label": t("nb.journal.mood") }, [1, 2, 3, 4, 5].map(function (n) {
            return h("button.nb-mood.m" + n + (draft.mood === n ? ".on" : ""), { type: "button", role: "radio", "aria-checked": String(draft.mood === n), tabindex: draft.mood === n ? "0" : "-1", "data-fk": "mood:" + n,
                onclick: function () { draft.mood = n; redraw("mood:" + n); } }, h("i", { "aria-hidden": "true" }), t("nb.journal.mood." + n));
        }));
        moods.addEventListener("keydown", function (ev) {
            const step = { ArrowLeft: -1, ArrowUp: -1, ArrowRight: 1, ArrowDown: 1 }[ev.key];
            const to = ev.key === "Home" ? 1 : ev.key === "End" ? 5 : step ? Math.min(5, Math.max(1, draft.mood + step)) : null;
            if (!to) { return; }
            ev.preventDefault();
            draft.mood = to;
            redraw("mood:" + to);
        });

        const quick = h("input", { type: "text", placeholder: t("nb.journal.quick_ph"), "aria-label": t("nb.journal.quick"), "data-fk": "quick" });
        function addQuick() {
            const line = quick.value.trim();
            if (!line) { quick.focus(); return; }
            const now = new Date();
            const holder = [{ date: date, mood: draft.mood, body: draft.body, tags: draft.tags.split(/[\s,]+/).filter(Boolean) }];
            const out = jr.quickAdd(holder, date, line, U.pad2(now.getHours()) + ":" + U.pad2(now.getMinutes()));
            draft.body = out.body;
            draft.tags = out.tags.join(" ");
            ui.toast(t("nb.journal.quick_added"));
            redraw("quick");
        }
        quick.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); addQuick(); } });

        const template = h("button.btn.sm", { type: "button", "aria-haspopup": "menu", "data-fk": "template", onclick: function (ev) {
            nb.kit.menu(ev.currentTarget, TEMPLATES.map(function (id) {
                return { label: t("nb.journal.tpl." + id), icon: "template", onClick: function () {
                    const body = t("nb.journal.tplbody." + id);
                    draft.body = draft.body.trim() ? draft.body.replace(/\s+$/, "") + "\n\n" + body : body;
                    redraw("jtext");
                } };
            }));
        } }, XN.icon("template"), h("span", t("nb.journal.template")));

        function save() {
            if (!jr.save(ctx.data, date, draft)) { ui.toast(t("nb.journal.empty")); area.focus(); return; }
            draft.dirty = false;
            draft.waiting = true; // the text stays here until the server answers
            nb.commit(t("nb.journal.saved")).then(function (state) {
                draft.waiting = false;
                if (state === "refused") { draft.dirty = true; ctx.refresh(); }
            });
            nb.kit.redraw(ctx.refresh, "jtext");
        }
        function remove() {
            ui.confirmDanger(t("nb.journal.delete_title", { date: XN.i18n.date(date, "long") }), t("nb.journal.delete_text"), function () {
                ctx.data.journal.splice(ctx.data.journal.indexOf(entry), 1);
                delete ctx.local.drafts[date];
                nb.commit(t("nb.journal.deleted")); ctx.refresh();
            });
        }

        const day = U.parseISO(date);
        mark();
        const root = h("section.nb-day-editor", { "aria-label": t("nb.journal.entry_for", { date: XN.i18n.date(date, "long") }) },
            h("header.nb-day-head",
                h("span.nb-day-num", String(day.getDate())),
                h("div.nb-day-title", h("h2", date === U.today() ? t("nb.journal.today") : XN.i18n.date(date, "weekday")), h("p", XN.i18n.date(date, "long"))),
                status),
            moods,
            area,
            h("div.nb-quick", quick, ui.action({ label: t("ui.add"), icon: "plus", sm: true, onClick: addQuick }), template),
            h("div.nb-day-meta",
                ui.field(t("nb.journal.tags"), tags, { help: t("nb.journal.tags_help") }),
                linker(ctx, draft, "tasks", draft.tasks, redraw),
                linker(ctx, draft, "events", draft.events, redraw)),
            h("div.nb-day-actions",
                entry ? ui.action({ label: t("hist.button"), icon: "clock", ghost: true, sm: true, onClick: function () { nb.openHistory("journal", date, XN.i18n.date(date, "long"), ctx); } }) : null,
                entry ? ui.action({ label: t("nb.journal.delete"), icon: "trash", ghost: true, sm: true, onClick: remove }) : null,
                ui.action({ label: t("nb.journal.save"), icon: "check", primary: true, onClick: save })));
        root.addEventListener("keydown", function (ev) { if ((ev.ctrlKey || ev.metaKey) && (ev.key === "Enter" || ev.key.toLowerCase() === "s")) { ev.preventDefault(); save(); } });
        return root;
    }

    function dayArticle(ctx, entry) {
        const body = h("div.nb-prose.nb-entry");
        nb.kit.body(body, entry.body, { idPrefix: "j" + entry.date + "-", light: true });
        const day = U.parseISO(entry.date);
        const linked = (entry.tasks || []).map(function (id) { const x = U.byId(ctx.data.tasks, id); return x ? h("li", h("a.nb-ref", { href: XN.router.href("notebook.tasks", id) }, XN.icon(x.done ? "check" : "tasks"), x.title)) : null; })
            .concat((entry.events || []).map(function (id) { const x = U.byId(ctx.data.events, id); return x ? h("li", h("a.nb-ref", { href: XN.router.href("notebook.calendar", x.date) }, XN.icon("calendar"), x.title)) : null; }))
            .filter(Boolean);
        return h("article.nb-dayentry",
            h("header.nb-dayentry-head",
                h("span.nb-dayentry-date", h("b", String(day.getDate())), h("span", XN.i18n.date(entry.date, "weekday"))),
                h("h3", XN.i18n.date(entry.date, "long")),
                h("span.nb-moodmark.m" + entry.mood, h("i", { "aria-hidden": "true" }), t("nb.journal.mood." + entry.mood)),
                h("a.btn.ghost.sm", { href: XN.router.href("notebook.journal", entry.date), "data-fk": "open:" + entry.date, onclick: function () { ctx.local.focus = "jtext"; } }, XN.icon("edit"), h("span", t("nb.journal.edit")))),
            body,
            (entry.tags || []).length || linked.length ? h("footer.nb-dayentry-foot",
                (entry.tags || []).map(function (tag) {
                    return h("button.nb-tag", { type: "button", onclick: function () { ctx.local.tag = tag; nb.kit.redraw(ctx.refresh, "jsearch"); } }, "#" + tag);
                }),
                linked.length ? h("ul.nb-chips-list", linked) : null) : null);
    }

    function timeline(ctx, date) {
        const st = ctx.local;
        const out = h("div.nb-days");
        const count = h("span.muted.small", { "aria-live": "polite" });
        function draw() {
            XN.clear(out);
            const filtered = st.q || st.tag || st.mood;
            const q = String(st.q || "").trim();
            const list = XN.searchApi.rank({ id: "nb.journal", kinds: "journal", q: q, keepOrder: true, list: jr.filter(ctx.data.journal, { tag: st.tag, mood: st.mood }), idOf: function (j) { return j.date; },
                local: function () { return jr.filter(ctx.data.journal, { q: st.q, tag: st.tag, mood: st.mood }); },
                redraw: function () { if (String(st.q || "").trim() === q && out.isConnected !== false) { draw(); } } }).filter(function (j) { return filtered || j.date !== date; });
            count.textContent = t("nb.journal.count", { n: list.length });
            if (!list.length) {
                out.appendChild(ui.state({ kind: "noresults", title: t("nb.journal.none_found"), query: st.q || "", onClear: function () { st.q = ""; st.tag = ""; st.mood = 0; ctx.refresh(); } }));
                return;
            }
            const shown = list.slice(0, st.limit || PAGE);
            jr.groupByMonth(shown).forEach(function (g) {
                out.appendChild(h("h2.nb-month", nb.monthTitle(g.month + "-01")));
                g.entries.forEach(function (j) { out.appendChild(dayArticle(ctx, j)); });
            });
            if (list.length > shown.length) {
                out.appendChild(h("button.btn.nb-more", { type: "button", "data-fk": "more", onclick: function () { st.limit = (st.limit || PAGE) + PAGE; draw(); nb.kit.focusKey("more"); } }, t("nb.journal.more")));
            }
        }
        const search = ui.searchField({ server: { field: "word", kinds: "journal", mode: "notebook" }, value: st.q || "", placeholder: t("nb.journal.search"), onInput: function (v) { st.q = v; draw(); } });
        const input = search.querySelector ? search.querySelector("input") : null;
        if (input) { input.setAttribute("data-fk", "jsearch"); }
        const tag = h("select", { "aria-label": t("nb.journal.tags"), "data-fk": "jtag" }, h("option", { value: "" }, t("nb.journal.all_tags")), jr.tags(ctx.data.journal).map(function (x) { return h("option", { value: x, selected: st.tag === x }, "#" + x); }));
        tag.addEventListener("change", function () { st.tag = tag.value; draw(); });
        const mood = h("select", { "aria-label": t("nb.journal.mood"), "data-fk": "jmood" }, h("option", { value: "" }, t("nb.journal.all_moods")), [5, 4, 3, 2, 1].map(function (n) { return h("option", { value: n, selected: st.mood === n }, t("nb.journal.mood." + n)); }));
        mood.addEventListener("change", function () { st.mood = Number(mood.value) || 0; draw(); });
        draw();
        return h("section.nb-timeline", { "aria-label": t("nb.journal.timeline") },
            h("div.nb-timeline-bar", h("h2", t("nb.journal.timeline")), search, tag, mood, count),
            out);
    }

    function side(ctx, date, entries) {
        const memories = jr.onThisDay(ctx.data.journal, date);
        return h("aside.nb-journal-side",
            ui.panel({ title: t("nb.journal.month"), icon: "calendar" }, nb.dayGrid({ selected: date, label: t("nb.journal.month"), marks: function (iso) { return !!entries[iso]; }, onPick: function (iso) { pick(ctx, iso, "jtext"); } }),
                h("p.muted.small.nb-streak", XN.icon("bolt"), t("nb.journal.streak", { n: jr.streak(ctx.data.journal, U.today()) }))),
            ui.panel({ title: t("nb.journal.on_this_day"), icon: "clock" }, memories.length ? h("ul.nb-memories", memories.map(function (m) {
                return h("li", h("a.nb-memory", { href: XN.router.href("notebook.journal", m.entry.date) },
                    h("span.nb-memory-when", t("nb.journal.ago." + m.ago, { n: m.n }) + " - " + XN.i18n.date(m.entry.date)),
                    h("span.nb-memory-text", XN.md.strip(m.entry.body).slice(0, 110))));
            })) : h("p.muted.small", t("nb.journal.no_memories"))));
    }

    XN.views.register("notebook.journal", {
        titleKey: "nb.nav.journal", icon: "journal", section: "main", order: 40, wide: true, count: function (ctx) { return ctx.data.journal.length; },
        render: function (ctx) {
            const st = ctx.local;
            const date = /^\d{4}-\d{2}-\d{2}$/.test(ctx.params[0] || "") ? ctx.params[0] : U.today();
            const entries = jr.byDate(ctx.data.journal);
            if (st.date !== date) { st.date = date; st.limit = PAGE; }
            if (st.focus) { const key = st.focus; st.focus = null; setTimeout(function () { nb.kit.focusKey(key); }, 0); }
            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.journal"), lead: t("nb.journal.lead"), wide: true,
                primary: { label: t("nb.journal.write_today"), icon: "edit", onClick: function () { if (date === U.today()) { nb.kit.focusKey("jtext"); } else { pick(ctx, U.today(), "jtext"); } } } },
                h("div.nb-journal",
                    h("div.nb-journal-main", weekStrip(ctx, date, entries), editor(ctx, date, entries[date]), timeline(ctx, date)),
                    side(ctx, date, entries)));
        },
    });
})();
