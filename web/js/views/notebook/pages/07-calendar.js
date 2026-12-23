/* xnote POC - Notebook > Calendar: month, week, day and agenda views of the events, the task due dates and the journal days.
   Enter or a click on a day (or an hour) adds an event; an item opens a popover (edit, move, delete); items move by drag or
   Alt+arrows; mini month and "jump to date". Route: #/notebook/calendar[/<YYYY-MM-DD>]. View id: notebook.calendar */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;
    const U = XN.util;
    const cal = nb.cal;
    const VIEWS = ["month", "week", "day", "agenda"];
    const SHOW = ["events", "tasks", "journal"];
    const MAX_CHIPS = 3; // items drawn in a month cell before "n more"
    const AGENDA_DAYS = 45;
    const KEYS_HELP = { week: "nb.cal.keys_week", day: "nb.cal.keys_day", agenda: "nb.cal.keys_agenda" }; // month: nb.cal.keys
    const FIRST_HOUR = 7;
    const LAST_HOUR = 20;
    const ICON = { event: null, task: "tasks", journal: "journal" };

    function view() { const v = XN.state.get("nbCalView"); return VIEWS.indexOf(v) >= 0 ? v : "month"; }
    function showOf() { return XN.state.get("nbCalShow") || { events: true, tasks: true, journal: true }; }
    function keyOf(it) { return "item:" + it.type + ":" + it.id + ":" + it.date; }
    function hourOf(time) { return time ? Math.min(LAST_HOUR, Math.max(FIRST_HOUR, Number(time.slice(0, 2)))) : null; }

    /* show another day: the route stays, the view redraws and the focus goes to `focus` */
    function select(ctx, iso, focus) {
        ctx.local.sel = iso;
        nb.kit.closePopover();
        ctx.refresh();
        if (focus) { nb.kit.focusKey(focus); }
    }

    function changed(ctx, iso, focus, message) {
        nb.touch();
        if (message) { ui.toast(message); }
        select(ctx, iso || ctx.local.sel, focus);
    }

    /* ---------- The quick form of an event (new or existing) ---------- */
    function eventForm(ctx, anchor, event, preset) {
        const draft = Object.assign({ title: "", date: ctx.local.sel, end: "", time: "", endTime: "", kind: "meeting", note: "" }, event || {}, preset || {});
        const title = h("input", { type: "text", value: draft.title });
        const date = h("input", { type: "date", value: draft.date });
        const end = h("input", { type: "date", value: draft.end || "" });
        const time = h("input", { type: "time", value: draft.time || "" });
        const endTime = h("input", { type: "time", value: draft.endTime || "" });
        const kind = h("select", cal.KINDS.map(function (k) { return h("option", { value: k, selected: k === draft.kind }, t("nb.event.kind." + k)); }));
        const note = h("textarea", { rows: 2 });
        note.value = draft.note || "";
        const error = h("p.nb-error", { role: "alert", hidden: true });
        function save() {
            const next = { title: title.value.trim(), date: date.value, time: time.value, endTime: endTime.value, kind: kind.value, note: note.value.trim() };
            const problem = cal.problem(next) || (end.value && end.value < next.date ? "end" : "");
            if (problem) {
                error.textContent = t("nb.cal.problem." + problem);
                error.hidden = false;
                (problem === "title" ? title : problem === "date" ? date : endTime).focus();
                return false;
            }
            next.end = end.value > next.date ? end.value : "";
            const target = event || { id: U.uid("ev") };
            Object.assign(target, next);
            if (!event) { ctx.data.events.push(target); }
            changed(ctx, target.date, "day:" + target.date, t(event ? "nb.cal.saved" : "nb.cal.added"));
            return true;
        }
        const form = h("form.nb-form", { onsubmit: function (ev) { ev.preventDefault(); if (save()) { nb.kit.closePopover(); nb.kit.focusKey("day:" + ctx.local.sel); } } },
            ui.field(t("nb.cal.title"), title, { required: true }),
            h("div.nb-form-row", ui.field(t("nb.cal.date"), date), ui.field(t("nb.cal.end_date"), end)),
            h("div.nb-form-row", ui.field(t("nb.cal.time"), time), ui.field(t("nb.cal.end_time"), endTime)),
            ui.field(t("nb.cal.kind"), kind),
            ui.field(t("nb.cal.note"), note),
            error,
            h("button.nb-submit", { type: "submit", tabindex: "-1", "aria-hidden": "true" }));
        nb.kit.popover(anchor, { title: event ? t("nb.cal.edit_event") : t("nb.cal.add_on", { date: XN.i18n.date(draft.date) }), width: 360, body: form,
            actions: [{ label: t("ui.cancel"), onClick: function () { return true; } }, { label: t("ui.save"), icon: "check", primary: true, restore: false, onClick: save }] });
    }

    /* ---------- Popover of an item ---------- */
    function moveItem(ctx, item, iso) {
        if (!cal.move(item, iso)) { return; }
        const moved = Object.assign({}, item, { date: iso });
        changed(ctx, iso, keyOf(moved), t("nb.cal.moved", { date: XN.i18n.date(iso) }));
    }

    function movers(ctx, item) {
        const to = h("input", { type: "date", value: item.date, "aria-label": t("nb.cal.move_to") });
        to.addEventListener("change", function () { if (to.value && to.value !== item.date) { nb.kit.closePopover(); moveItem(ctx, item, to.value); } });
        const step = function (key, days, icon) {
            return h("button.btn.sm", { type: "button", title: t(key), "aria-label": t(key), onclick: function () { nb.kit.closePopover(); moveItem(ctx, item, U.addDays(item.date, days)); } }, XN.icon(icon), h("span", (days > 0 ? "+" : "") + days));
        };
        return h("div.nb-movers", h("span.muted.small", t("nb.cal.move_to")), step("nb.cal.move_prev", -1, "left"), step("nb.cal.move_next", 1, "right"), step("nb.cal.move_week", 7, "right"), to);
    }

    function itemPopover(ctx, anchor, item) {
        if (item.type === "journal") {
            nb.kit.popover(anchor, { title: t("nb.cal.journal_entry"), body: h("div.nb-popinfo", h("p.muted.small", XN.i18n.date(item.date, "long")), h("p", XN.md.strip(item.ref.body).slice(0, 220))),
                actions: [{ label: t("nb.cal.open_journal"), icon: "journal", primary: true, restore: false, onClick: function () { ctx.go(XN.router.href("notebook.journal", item.date)); return true; } }] });
            return;
        }
        if (item.type === "task") {
            nb.kit.popover(anchor, { title: item.title, body: h("div.nb-popinfo", h("p.muted.small", t("nb.cal.task") + " - " + XN.i18n.date(item.date, "long")), h("p", ui.tag(t("nb.task.priority." + item.ref.priority))), movers(ctx, item)),
                actions: [{ label: t(item.ref.done ? "nb.cal.task_undone" : "nb.cal.task_done"), icon: "check", restore: false, onClick: function () { item.ref.done = !item.ref.done; changed(ctx, item.date, keyOf(item)); return true; } },
                    { label: t("nb.cal.open_task"), icon: "tasks", primary: true, restore: false, onClick: function () { ctx.go(XN.router.href("notebook.tasks", item.id)); return true; } }] });
            return;
        }
        const e = item.ref;
        const when = XN.i18n.date(e.date, "long") + (e.end ? " - " + XN.i18n.date(e.end, "long") : "") + ", " + (e.time ? e.time + (e.endTime ? " - " + e.endTime : "") : t("nb.cal.all_day"));
        const mentions = ctx.data.journal.filter(function (j) { return (j.events || []).indexOf(e.id) >= 0; });
        nb.kit.popover(anchor, { title: e.title, width: 360,
            body: h("div.nb-popinfo",
                h("p.nb-kindline", h("span.nb-kinddot.k-" + e.kind, { "aria-hidden": "true" }), t("nb.event.kind." + e.kind)),
                h("p", when), e.note ? h("p.muted", e.note) : null,
                mentions.map(function (j) { return h("p.small", h("a", { href: XN.router.href("notebook.journal", j.date) }, t("nb.cal.in_journal") + " - " + XN.i18n.date(j.date))); }),
                movers(ctx, item)),
            actions: [{ label: t("ui.delete"), icon: "trash", restore: false, onClick: function () {
                ui.confirmDanger(t("nb.cal.delete_title", { title: e.title }), t("nb.cal.delete_text"), function () {
                    ctx.data.events.splice(ctx.data.events.indexOf(e), 1);
                    changed(ctx, item.date, "day:" + item.date, t("nb.cal.deleted"));
                });
                return true;
            } }, { label: t("ui.edit"), icon: "edit", primary: true, restore: false, onClick: function () { setTimeout(function () { eventForm(ctx, anchor, e); }, 0); return true; } }] });
    }

    /* one item as a button: click opens the popover, drag or Alt+arrows move it */
    function chip(ctx, item, opts) {
        const o = opts || {};
        const movable = item.type !== "journal";
        const label = item.type === "journal" ? t("nb.nav.journal") : item.title;
        const kind = item.type === "event" ? "k-" + item.kind : "t-" + item.type;
        const el = h("button.nb-ev." + kind + (item.done ? ".done" : ""), { type: "button", draggable: movable ? "true" : null, "data-fk": keyOf(item), "data-item": item.type, tabindex: o.tabindex === undefined ? "0" : o.tabindex,
            "aria-label": (item.time ? item.time + " " : "") + label, title: label },
            ICON[item.type] ? XN.icon(ICON[item.type]) : null, item.time ? h("span.nb-ev-time", item.time) : null, h("span.nb-ev-title", label));
        el.addEventListener("click", function (ev) { ev.stopPropagation(); itemPopover(ctx, el, item); });
        el.addEventListener("keydown", function (ev) {
            if (ev.key === "Enter" || ev.key === " ") { ev.stopPropagation(); return; }
            if (!ev.altKey || !movable) { return; }
            const days = { ArrowLeft: -1, ArrowRight: 1, ArrowUp: -7, ArrowDown: 7 }[ev.key];
            if (!days) { return; }
            ev.preventDefault(); ev.stopPropagation();
            moveItem(ctx, item, U.addDays(item.date, days));
        });
        el.addEventListener("dragstart", function (ev) { ctx.local.drag = item; if (ev.dataTransfer) { ev.dataTransfer.effectAllowed = "move"; ev.dataTransfer.setData("text/plain", item.id); } });
        el.addEventListener("dragend", function () { ctx.local.drag = null; });
        return el;
    }

    /* a drop target and keyboard cell of a day (and an hour in the week and day views) */
    function cell(ctx, el, iso, hour, onKeyMove) {
        const time = hour === null || hour === undefined ? "" : U.pad2(hour) + ":00";
        const add = function () { eventForm(ctx, el, null, { date: iso, time: time }); };
        el.addEventListener("click", function () { ctx.local.sel = iso; add(); });
        el.addEventListener("keydown", function (ev) {
            if (ev.target !== el) { return; }
            if (ev.key === "Enter" || ev.key === " ") { ev.preventDefault(); add(); return; }
            if (!ev.altKey && !ev.ctrlKey && !ev.metaKey) { onKeyMove(ev, iso, hour); }
        });
        el.addEventListener("dragover", function (ev) { if (ctx.local.drag) { ev.preventDefault(); el.classList.add("drop"); } });
        el.addEventListener("dragleave", function () { el.classList.remove("drop"); });
        el.addEventListener("drop", function (ev) {
            ev.preventDefault();
            const item = ctx.local.drag;
            ctx.local.drag = null;
            el.classList.remove("drop");
            if (!item) { return; }
            if (hour !== undefined && item.type === "event") { item.ref.time = time; item.ref.endTime = ""; }
            moveItem(ctx, item, iso);
        });
        return el;
    }

    /* only the items of the focused cell are in the Tab order */
    function itemTab(grid) {
        grid.addEventListener("focusin", function (ev) {
            const owner = ev.target.closest ? ev.target.closest("[role=gridcell]") : null;
            if (!owner) { return; }
            Array.prototype.slice.call(grid.querySelectorAll("[role=gridcell] button")).forEach(function (b) { b.setAttribute("tabindex", owner.contains(b) ? "0" : "-1"); });
        });
        return grid;
    }

    function monthView(ctx, sel, show) {
        const grid = h("div.nb-month-grid", { role: "grid", "aria-label": t("nb.cal.grid", { title: nb.monthTitle(sel) }) });
        grid.appendChild(h("div.nb-month-row.head", { role: "row" }, nb.weekdayNames("short").map(function (n) { return h("div.nb-month-wd", { role: "columnheader" }, n); })));
        function keys(ev, iso) {
            const to = cal.keyMove(iso, ev.key, ev.shiftKey);
            if (!to) { return; }
            ev.preventDefault();
            const there = grid.querySelector("[data-day=\"" + to + "\"]");
            if (there && to.slice(0, 7) === sel.slice(0, 7)) {
                Array.prototype.slice.call(grid.querySelectorAll("[data-day]")).forEach(function (c) { c.setAttribute("tabindex", c === there ? "0" : "-1"); c.setAttribute("aria-selected", String(c === there)); c.classList.toggle("sel", c === there); });
                ctx.local.sel = to;
                there.focus();
            } else { select(ctx, to, "day:" + to); }
        }
        cal.monthWeeks(sel).forEach(function (week) {
            grid.appendChild(h("div.nb-month-row", { role: "row" }, week.map(function (iso) {
                const items = cal.itemsOf(ctx.data, iso, show);
                const on = iso === sel;
                const el = h("div.nb-month-cell" + (iso.slice(0, 7) !== sel.slice(0, 7) ? ".outside" : "") + (iso === U.today() ? ".today" : "") + (on ? ".sel" : ""), {
                    role: "gridcell", tabindex: on ? "0" : "-1", "data-day": iso, "data-fk": "day:" + iso, "aria-selected": String(on), "aria-current": iso === U.today() ? "date" : null,
                    "aria-label": t("nb.cal.day_label", { date: XN.i18n.date(iso, "long"), n: items.length }) },
                    h("span.nb-daynum", String(Number(iso.slice(8)))),
                    items.slice(0, MAX_CHIPS).map(function (it) { return chip(ctx, it, { tabindex: on ? "0" : "-1" }); }),
                    items.length > MAX_CHIPS ? h("button.nb-ev-more", { type: "button", tabindex: on ? "0" : "-1", onclick: function (ev) { ev.stopPropagation(); XN.state.set({ nbCalView: "day" }); select(ctx, iso, "day:" + iso); } }, t("nb.cal.more", { n: items.length - MAX_CHIPS })) : null);
                return cell(ctx, el, iso, undefined, keys);
            })));
        });
        return itemTab(grid);
    }

    /* week and day views: an all-day row, then one row per hour */
    function hourView(ctx, sel, days, show) {
        const names = nb.weekdayNames("short");
        const items = days.map(function (iso) { return cal.itemsOf(ctx.data, iso, show); });
        const hours = [null];
        for (let n = FIRST_HOUR; n <= LAST_HOUR; n += 1) { hours.push(n); }
        const current = { day: days.indexOf(sel) >= 0 ? sel : days[0], row: 0 };
        const grid = h("div.nb-hours" + (days.length === 1 ? ".single" : ""), { role: "grid", "aria-label": t("nb.cal.grid", { title: XN.i18n.date(days[0]) }), style: { "--nb-days": String(days.length) } });
        const fk = function (iso, hour) { return hour === null ? "day:" + iso : "hour:" + iso + ":" + hour; };
        function keys(ev, iso, hour) {
            const row = hours.indexOf(hour);
            let day = iso;
            let to = row;
            if (ev.key === "ArrowLeft") { day = U.addDays(iso, -1); }
            else if (ev.key === "ArrowRight") { day = U.addDays(iso, 1); }
            else if (ev.key === "ArrowUp") { to = Math.max(0, row - 1); }
            else if (ev.key === "ArrowDown") { to = Math.min(hours.length - 1, row + 1); }
            else if (ev.key === "Home") { to = 0; }
            else if (ev.key === "End") { to = hours.length - 1; }
            else if (ev.key === "PageUp") { day = U.addDays(iso, -days.length); }
            else if (ev.key === "PageDown") { day = U.addDays(iso, days.length); }
            else { return; }
            ev.preventDefault();
            const key = fk(day, hours[to]);
            if (days.indexOf(day) < 0) { select(ctx, day, key); return; }
            ctx.local.sel = day;
            const there = grid.querySelector("[data-fk=\"" + key + "\"]");
            Array.prototype.slice.call(grid.querySelectorAll("[role=gridcell]")).forEach(function (c) { c.setAttribute("tabindex", c === there ? "0" : "-1"); });
            if (there) { there.focus(); }
        }
        grid.appendChild(h("div.nb-hour-row.head", { role: "row" }, h("div.nb-hour-label", { role: "columnheader" }), days.map(function (iso) {
            return h("div.nb-hour-day" + (iso === U.today() ? ".today" : ""), { role: "columnheader" }, h("span", names[(U.parseISO(iso).getDay() + 6) % 7]), h("b", String(Number(iso.slice(8)))));
        })));
        hours.forEach(function (hour, row) {
            grid.appendChild(h("div.nb-hour-row" + (hour === null ? ".allday" : ""), { role: "row" },
                h("div.nb-hour-label", { role: "rowheader" }, hour === null ? t("nb.cal.all_day") : U.pad2(hour) + ":00"),
                days.map(function (iso, i) {
                    const mine = items[i].filter(function (it) { return hourOf(it.time) === hour; });
                    const on = iso === current.day && row === current.row;
                    const el = h("div.nb-hour-cell" + (iso === U.today() ? ".today" : ""), { role: "gridcell", tabindex: on ? "0" : "-1", "data-fk": fk(iso, hour),
                        "aria-label": hour === null ? t("nb.cal.day_label", { date: XN.i18n.date(iso, "long"), n: mine.length }) : t("nb.cal.hour_label", { date: XN.i18n.date(iso, "long"), time: U.pad2(hour) + ":00" }) },
                        mine.map(function (it) { return chip(ctx, it, { tabindex: on ? "0" : "-1" }); }));
                    return cell(ctx, el, iso, hour, keys);
                })));
        });
        return itemTab(grid);
    }

    function agendaView(ctx, sel, show) {
        const days = cal.agenda(ctx.data, sel, AGENDA_DAYS, show);
        if (!days.length) { return ui.state({ kind: "empty", icon: "calendar", title: t("nb.cal.agenda_empty", { n: AGENDA_DAYS }), action: { label: t("nb.cal.new_event"), icon: "plus", onClick: function () { eventForm(ctx, document.activeElement, null, { date: sel }); } } }); }
        const box = h("div.nb-agenda", days.map(function (day) {
            return h("section.nb-agenda-day" + (day.date === U.today() ? ".today" : ""),
                h("h3", h("b", XN.i18n.date(day.date, "day")), h("span", XN.i18n.date(day.date, "weekday"))),
                h("ul", day.items.map(function (it) { return h("li", chip(ctx, it)); })));
        }));
        box.addEventListener("keydown", function (ev) {
            if (ev.altKey || ["ArrowUp", "ArrowDown", "Home", "End"].indexOf(ev.key) < 0) { return; }
            const list = Array.prototype.slice.call(box.querySelectorAll(".nb-ev"));
            const at = list.indexOf(ev.target);
            if (at < 0) { return; }
            ev.preventDefault();
            list[ev.key === "Home" ? 0 : ev.key === "End" ? list.length - 1 : Math.min(list.length - 1, Math.max(0, at + (ev.key === "ArrowDown" ? 1 : -1)))].focus();
        });
        return box;
    }

    function title(mode, sel) {
        if (mode === "month") { return nb.monthTitle(sel); }
        if (mode === "week") { const w = cal.week(sel); return t("nb.cal.week_n", { n: cal.weekNumber(sel) }) + ", " + XN.i18n.date(w[0], "day") + " - " + XN.i18n.date(w[6]); }
        return XN.i18n.date(sel, "long");
    }
    function stepped(mode, sel, dir) {
        if (mode === "month") { return cal.addMonths(sel, dir); }
        if (mode === "week") { return U.addDays(sel, 7 * dir); }
        return U.addDays(sel, mode === "day" ? dir : AGENDA_DAYS * dir);
    }

    XN.views.register("notebook.calendar", {
        titleKey: "nb.nav.calendar", icon: "calendar", section: "main", order: 60, wide: true,
        render: function (ctx) {
            const st = ctx.local;
            const param = /^\d{4}-\d{2}-\d{2}$/.test(ctx.params[0] || "") ? ctx.params[0] : "";
            if (param !== st.param) { st.param = param; st.sel = param || st.sel; }
            const sel = st.sel || U.today();
            st.sel = sel;
            const mode = view();
            const show = showOf();
            const nav = function (icon, key, dir) { return h("button.icon-btn.sq", { type: "button", title: t(key), "aria-label": t(key), "data-fk": "nav:" + icon, onclick: function () { select(ctx, stepped(mode, st.sel, dir), "nav:" + icon); } }, XN.icon(icon)); };
            const jump = h("input", { type: "date", value: sel, "aria-label": t("nb.cal.jump"), title: t("nb.cal.jump"), "data-fk": "jump" });
            jump.addEventListener("change", function () { if (jump.value) { select(ctx, jump.value, "jump"); } });
            const bar = h("div.nb-cal-bar",
                nav("left", "nb.cal.prev", -1),
                h("button.btn.sm", { type: "button", "data-fk": "today", onclick: function () { select(ctx, U.today(), "today"); } }, t("ui.today")),
                nav("right", "nb.cal.next", 1),
                h("h2.nb-cal-title", { "aria-live": "polite" }, title(mode, sel)),
                jump,
                ui.seg(VIEWS.map(function (v) { return { value: v, label: t("nb.cal.view." + v) }; }), mode, function (v) { XN.state.set({ nbCalView: v }); ctx.refresh(); }, t("nb.cal.view")));

            let body;
            if (mode === "month") { body = monthView(ctx, sel, show); }
            else if (mode === "week") { body = hourView(ctx, sel, cal.week(sel), show); }
            else if (mode === "day") { body = hourView(ctx, sel, [sel], show); }
            else { body = agendaView(ctx, sel, show); }

            const filters = h("div.nb-cal-show", { role: "group", "aria-label": t("nb.cal.show") }, SHOW.map(function (key) {
                const box = h("input", { type: "checkbox", checked: show[key] !== false, "data-fk": "show:" + key });
                box.addEventListener("change", function () { const next = Object.assign({}, showOf()); next[key] = box.checked; XN.state.set({ nbCalShow: next }); nb.kit.redraw(ctx.refresh, "show:" + key); });
                return h("label.nb-check", box, t("nb.cal.show." + key));
            }));
            const legend = h("ul.nb-legend", cal.KINDS.map(function (k) { return h("li", h("span.nb-kinddot.k-" + k, { "aria-hidden": "true" }), t("nb.event.kind." + k)); }));
            const coming = cal.agenda(ctx.data, U.today(), 7, { journal: false });
            const side = h("aside.nb-cal-side",
                ui.panel({ title: t("nb.cal.mini"), icon: "calendar" }, nb.dayGrid({ selected: sel, label: t("nb.cal.mini"), marks: function (iso) { return cal.itemsOf(ctx.data, iso, { journal: false }).length > 0; }, onPick: function (iso) { select(ctx, iso, "day:" + iso); } })),
                ui.panel({ title: t("nb.cal.show"), icon: "filter" }, filters, legend),
                ui.panel({ title: t("nb.cal.coming"), icon: "clock" }, coming.length ? h("div.nb-agenda.compact", coming.map(function (day) {
                    return h("section.nb-agenda-day", h("h3", h("b", XN.i18n.date(day.date, "day")), h("span", XN.i18n.date(day.date, "weekday"))), h("ul", day.items.map(function (it) {
                        return h("li", h("button.nb-ev." + (it.type === "event" ? "k-" + it.kind : "t-" + it.type), { type: "button", onclick: function () { select(ctx, day.date, "day:" + day.date); } }, it.time ? h("span.nb-ev-time", it.time) : null, h("span.nb-ev-title", it.title)));
                    })));
                })) : h("p.muted.small", t("nb.cal.agenda_empty", { n: 7 }))));

            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.calendar"), lead: t("nb.cal.lead"), wide: true,
                primary: { label: t("nb.cal.new_event"), icon: "plus", onClick: function () { eventForm(ctx, document.activeElement, null, { date: ctx.local.sel }); } } },
                h("div.nb-cal", h("div.nb-cal-main", bar, body, h("p.nb-keys", t(KEYS_HELP[mode] || "nb.cal.keys"))), side));
        },
    });
})();
