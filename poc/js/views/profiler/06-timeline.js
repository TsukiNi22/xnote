/* xnote POC - Profiler > Timeline: a time axis (years, months, days) with one lane per kind or per entity, dense events clustered,
   an overview strip with a brush choosing the visible period, filters (kind, entity, source, confidence), the events of the period
   grouped by month and a detail panel. The life events of the profiles are on it. A "go to" box takes an age, a year or a month
   (lib.parseGoto). Route: #/profiler/timeline[/<event id>]. View id: profiler.timeline. Model: 00-timeline-lib.js */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const lib = pr.lib;
    const tm = pr.timelineLib;
    const LEVELS = [{ unit: "year", level: "all" }, { unit: "month", level: "year" }, { unit: "day", level: "month" }];
    const CONFIDENCE = ["verified", "probable", "rumor"];
    const BINS = 90;
    const GAP = 0.022;
    let detail = null;

    window.addEventListener("hashchange", function () { if (detail) { detail.close(); } });

    function items(d) {
        return pr.profile.events(d).map(function (e) { return Object.assign(e, { confidence: lib.reliabilityOfSource(d, e.source) }); });
    }
    function name(id) { const e = pr.entity(id); return e ? e.name : id; }
    function kindLabel(e) { return e.sub ? XN.t("pr.pf.life." + e.sub) : XN.t("profiler.kind." + e.kind); }
    function whoNodes(e, max) {
        const shown = e.who.slice(0, max || e.who.length);
        if (!shown.length) { return "-"; }
        return h("span.pr-tl-ents", shown.map(function (id) { const ent = pr.entity(id); return ent ? pr.entityLink(ent) : null; }), e.who.length > shown.length ? h("span.muted.xs", "+" + (e.who.length - shown.length)) : null);
    }
    function whereNode(e) { const ent = e.whereId ? pr.entity(e.whereId) : null; return ent ? pr.entityLink(ent) : (e.where || "-"); }
    function cap(text) { return text.charAt(0).toUpperCase() + text.slice(1); }
    function tickLabel(date, unit) {
        if (unit === "year") { return date.slice(0, 4); }
        if (unit === "day") { return XN.i18n.date(date, "day"); }
        const month = new Intl.DateTimeFormat(XN.i18n.locale(), { month: "short" }).format(XN.util.parseISO(date)).replace(/\.$/, "");
        return date.slice(5, 7) === "01" ? date.slice(0, 4) : cap(month);
    }
    function pct(v) { return (v * 100).toFixed(3) + "%"; }

    /* ---------- the detail panel of one event, with previous / next ---------- */
    function openDetail(list, id, person, onChange) {
        let at = list.map(function (e) { return e.id; }).indexOf(id);
        if (at < 0) { return; }
        if (detail) { detail.close(); }
        function body() {
            const e = list[at];
            const age = person.born ? lib.ageAt(person.born, e.date) : null;
            const owner = e.origin === "life" ? e.id.split(".")[1] : "";
            return h("div.stack-l",
                h("div", ui.tag(kindLabel(e)), " ", h("span.muted.xs", (at + 1) + " / " + list.length)),
                h("h3.pr-tl-title", pr.pick(e.title)),
                ui.props([
                    { k: XN.t("pr.pf.date"), v: pr.date(e.date) + (e.time ? " " + e.time : "") },
                    age !== null ? { k: XN.t("pr.tl.age_of", { name: person.name }), v: XN.t("pr.age", { n: age }) } : null,
                    { k: XN.t("pr.tl.col.who"), v: whoNodes(e) },
                    { k: XN.t("pr.tl.col.where"), v: whereNode(e) },
                    { k: XN.t("pr.pf.source"), v: e.source ? h("span.cluster", pr.sourceChip(e.source), h("span.small", pr.pick(pr.source(e.source).title))) : XN.t("pr.pf.no_source") },
                    { k: XN.t("pr.tl.col.conf"), v: pr.relBadge(e.confidence) },
                    { k: XN.t("pr.tl.origin"), v: owner ? h("a", { href: XN.router.href("profiler.entity", owner, "profile") }, XN.t("pr.tl.origin.life", { name: name(owner) })) : XN.t("pr.tl.origin.case") },
                ].filter(Boolean)));
        }
        function step(delta) {
            at = (at + delta + list.length) % list.length;
            XN.clear(detail.body);
            detail.body.appendChild(body());
            onChange(list[at].id);
        }
        const drawer = ui.drawer({ title: XN.t("pr.tl.detail"), body: body(), onClose: function () { if (detail === drawer) { detail = null; } }, actions: [
            { label: XN.t("pr.tl.prev_event"), icon: "left", close: false, onClick: function () { step(-1); } },
            { label: XN.t("pr.tl.next_event"), icon: "right", close: false, onClick: function () { step(1); } },
        ] });
        detail = drawer;
        drawer.el.addEventListener("keydown", function (ev) {
            if (ev.key === "ArrowLeft" || ev.key === "ArrowRight") { ev.preventDefault(); step(ev.key === "ArrowLeft" ? -1 : 1); }
        });
        onChange(id);
    }

    /* ---------- the view ---------- */
    function view(ctx) {
        const d = ctx.data;
        const st = ctx.local;
        const state = pr.tl;
        const person = pr.person();
        const all = items(d);
        const adult = person.born ? lib.addYears(person.born, 18) : "";
        const ext = tm.extent(all, [person.born, pr.today()]);
        st.filters = st.filters || { kind: "", entity: "", source: "", confidence: "" };
        st.by = st.by || "kind";
        if (!state.window) { state.window = tm.windowFor(state.level, state.cursor, ext); }

        const lanesBox = h("div.pr-ax-lanes", { role: "group", "aria-label": XN.t("pr.tl.axis") });
        const ticksBox = h("div.pr-ax-track.pr-ax-ticks", { "aria-hidden": "true" });
        const brush = h("div.pr-brush", { role: "slider", tabindex: "0", "aria-label": XN.t("pr.tl.brush"), "aria-valuemin": String(ext.a), "aria-valuemax": String(ext.b) });
        const brushBars = h("div.pr-brush-bars", { "aria-hidden": "true" });
        const brushWin = h("div.pr-brush-win", { "aria-hidden": "true" }, h("span.pr-brush-h.a"), h("span.pr-brush-h.b"));
        brush.appendChild(brushBars);
        brush.appendChild(brushWin);
        const rangeText = h("span.pr-tl-range", { role: "status" });
        const count = h("span.muted.small");
        const unitBox = h("span");
        const listBox = h("div");
        let shown = [];

        function filtered() { return tm.filter(all, st.filters); }
        function setWindow(win) {
            state.window = win;
            state.cursor = tm.iso(Math.round((win.a + win.b) / 2));
            state.level = { year: "all", month: "year", day: "month" }[tm.unitOf(win)];
            draw();
        }
        function select(id) {
            state.selected = id;
            Array.prototype.forEach.call(lanesBox.querySelectorAll(".pr-ax-mark"), function (m) { m.classList.toggle("sel", (" " + m.getAttribute("data-ids") + " ").indexOf(" " + id + " ") >= 0); });
            Array.prototype.forEach.call(listBox.querySelectorAll("tr[data-ev]"), function (tr) { tr.classList.toggle("sel", tr.getAttribute("data-ev") === id); });
        }
        function open(id) { openDetail(shown, id, person, select); }

        function activate(c) {
            const from = tm.day(c.from);
            const to = tm.day(c.to);
            if (c.events.length > 1 && to > from && tm.span(state.window) > 31) {
                const margin = Math.max(3, Math.round((to - from) * 0.15));
                setWindow(tm.fit(from - margin, to - from + 1 + 2 * margin, ext));
                const mark = lanesBox.querySelector(".pr-ax-mark[tabindex='0']");
                if (mark) { mark.focus(); }
                return;
            }
            open(c.events[0].id);
        }
        function mark(c, lane) {
            const one = c.events.length === 1;
            const label = one ? pr.date(c.from) + " - " + pr.pick(c.events[0].title) : XN.t("pr.tl.cluster", { n: c.events.length, from: pr.date(c.from), to: pr.date(c.to) });
            const sel = c.events.some(function (e) { return e.id === state.selected; });
            const b = h("button.pr-ax-mark" + (one ? "." + c.events[0].confidence : ".many") + (one && c.events[0].origin === "life" ? ".life" : "") + (sel ? ".sel" : ""),
                { type: "button", tabindex: "-1", "aria-label": label, title: label, "data-ids": c.events.map(function (e) { return e.id; }).join(" "), "data-x": c.x.toFixed(4), "data-lane": String(lane), style: { left: pct(c.x) }, onclick: function () { activate(c); } },
                one ? null : String(c.events.length));
            return b;
        }
        function drawAxis(list) {
            const win = state.window;
            const unit = tm.unitOf(win);
            const focused = lanesBox.contains && document.activeElement && lanesBox.contains(document.activeElement) ? { lane: document.activeElement.getAttribute("data-lane"), x: Number(document.activeElement.getAttribute("data-x")) } : null;
            const ticks = tm.ticks(win);
            XN.clear(lanesBox);
            XN.clear(ticksBox);
            ticks.forEach(function (t) { ticksBox.appendChild(h("span.pr-ax-tick", { style: { left: pct(t.x) } }, tickLabel(t.date, unit))); });
            const marks = [[person.born, "born"], [adult, "adult"], [pr.today(), "today"]].filter(function (m) { return m[0] && tm.day(m[0]) >= win.a && tm.day(m[0]) <= win.b; });
            lanesBox.appendChild(h("div.pr-ax-grid", { "aria-hidden": "true" },
                ticks.map(function (t) { return h("i", { style: { left: pct(t.x) } }); }),
                marks.map(function (m) { return h("i.mile." + m[1], { style: { left: pct(tm.x(tm.day(m[0]), win)) }, title: m[1] === "today" ? XN.t("pr.tl.today") : XN.t("pr.tl.mile." + m[1], { name: person.name }) }); })));
            const lanes = tm.lanes(tm.inWindow(list, win), st.by, { first: person.id, max: 8 });
            lanes.forEach(function (lane, i) {
                const label = !lane.id ? XN.t("pr.tl.other") : st.by === "kind" ? XN.t("profiler.kind." + lane.id) : name(lane.id);
                lanesBox.appendChild(h("div.pr-ax-row",
                    h("span.pr-ax-name", { title: label }, st.by === "entity" && lane.id && pr.entity(lane.id) ? XN.icon(pr.typeIcon(pr.entity(lane.id).type)) : null, label),
                    h("div.pr-ax-track", tm.cluster(lane.events, win, GAP).map(function (c) { return mark(c, i); }))));
            });
            if (!lanes.length) { lanesBox.appendChild(h("p.muted.small.pr-ax-none", XN.t("pr.tl.none"))); }
            const marksList = Array.prototype.slice.call(lanesBox.querySelectorAll(".pr-ax-mark"));
            let target = marksList.filter(function (m) { return m.classList.contains("sel"); })[0] || marksList[0];
            if (focused) {
                const near = marksList.filter(function (m) { return m.getAttribute("data-lane") === focused.lane; })
                    .sort(function (a, b) { return Math.abs(a.getAttribute("data-x") - focused.x) - Math.abs(b.getAttribute("data-x") - focused.x); })[0];
                target = near || target;
            }
            if (target) { target.setAttribute("tabindex", "0"); if (focused) { target.focus(); } }
        }
        function drawBrush(list) {
            const hist = tm.histogram(list, ext, BINS);
            const max = Math.max(1, Math.max.apply(null, hist));
            XN.clear(brushBars);
            hist.forEach(function (n, i) { if (n) { brushBars.appendChild(h("i", { style: { left: pct(i / BINS), width: pct(1 / BINS), height: pct(Math.max(0.12, Math.sqrt(n / max))) } })); } });
            const win = state.window;
            const a = Math.max(0, Math.min(1, (win.a - ext.a) / tm.span(ext)));
            const b = Math.max(0, Math.min(1, (win.b + 1 - ext.a) / tm.span(ext)));
            brushWin.style.left = pct(a);
            brushWin.style.width = pct(Math.max(0, b - a));
            const text = XN.t("pr.tl.window", { from: pr.date(tm.iso(win.a)), to: pr.date(tm.iso(win.b)) });
            brush.setAttribute("aria-valuenow", String(win.a));
            brush.setAttribute("aria-valuetext", text);
            rangeText.textContent = text;
        }
        function drawList() {
            shown = tm.inWindow(filtered(), state.window);
            XN.clear(listBox);
            XN.clear(count);
            count.appendChild(document.createTextNode(pr.plural("pr.tl.count", shown.length)));
            const filtering = Object.keys(st.filters).some(function (k) { return st.filters[k]; });
            if (!shown.length) {
                listBox.appendChild(ui.state({ kind: "empty", icon: "clock", title: XN.t("pr.tl.none"), action: filtering ? { label: XN.t("pr.tl.f.reset"), icon: "refresh", onClick: resetFilters } : { label: XN.t("pr.tl.show_all"), icon: "clock", onClick: function () { setWindow({ a: ext.a, b: ext.b }); } } }));
                return;
            }
            const groups = tm.months(shown).map(function (g) { return { title: cap(XN.i18n.date(g.key + "-01", "month")), rows: g.events }; });
            const table = ui.table({
                caption: XN.t("pr.nav.timeline"), fixed: true, groups: groups, selected: state.selected, rowId: function (e) { return e.id; }, onRow: function (e) { open(e.id); },
                cols: [
                    { key: "date", label: XN.t("pr.pf.date"), width: "118px", render: function (e) {
                        const age = person.born && e.who.indexOf(person.id) >= 0 ? lib.ageAt(person.born, e.date) : null;
                        return h("span", { "data-ev-id": e.id }, h("span.nowrap", pr.date(e.date)), h("span.xs.muted.pr-tl-sub", [e.time, age !== null ? XN.t("pr.age", { n: age }) : ""].filter(Boolean).join(" · ")));
                    } },
                    { key: "title", label: XN.t("pr.tl.col.event"), render: function (e) { return h("span", ui.tag(kindLabel(e)), " ", h("b", pr.pick(e.title))); } },
                    { key: "who", label: XN.t("pr.tl.col.who"), width: "22%", render: function (e) { return whoNodes(e, 3); } },
                    { key: "where", label: XN.t("pr.tl.col.where"), width: "13%", render: whereNode },
                    { key: "src", label: XN.t("pr.pf.source"), width: "82px", render: function (e) { return e.source ? pr.sourceChip(e.source) : "-"; } },
                    { key: "conf", label: XN.t("pr.tl.col.conf"), width: "112px", render: function (e) { return pr.relBadge(e.confidence, false); } },
                ],
            });
            Array.prototype.forEach.call(table.querySelectorAll("[data-ev-id]"), function (el) { const tr = el.closest ? el.closest("tr") : null; if (tr) { tr.setAttribute("data-ev", el.getAttribute("data-ev-id")); } });
            listBox.appendChild(ui.panel({ title: XN.t("pr.tl.list"), icon: "list", flush: true, count: shown.length }, table));
        }
        function draw() {
            const list = filtered();
            const unit = tm.unitOf(state.window);
            drawAxis(list);
            drawBrush(list);
            drawList();
            XN.clear(unitBox);
            unitBox.appendChild(ui.seg(LEVELS.map(function (l) { return { value: l.unit, label: XN.t("pr.tl.unit." + l.unit) }; }), unit, function (v) {
                const level = LEVELS.filter(function (l) { return l.unit === v; })[0].level;
                const selected = all.filter(function (e) { return e.id === state.selected; })[0];
                setWindow(tm.windowFor(level, selected ? selected.date : state.cursor, ext));
                const on = unitBox.querySelector("button.on");
                if (on) { on.focus(); }
            }, XN.t("pr.tl.zoom")));
        }

        /* keyboard of the axis: arrows between marks, + / - zoom, Page Up / Down move the period, 0 everything */
        function windowKeys(ev, anchor) {
            if (ev.key === "+" || ev.key === "=") { setWindow(tm.zoom(state.window, 0.5, anchor, ext)); }
            else if (ev.key === "-") { setWindow(tm.zoom(state.window, 2, anchor, ext)); }
            else if (ev.key === "0") { setWindow({ a: ext.a, b: ext.b }); }
            else if (ev.key === "PageUp") { setWindow(tm.pan(state.window, -0.8, ext)); }
            else if (ev.key === "PageDown") { setWindow(tm.pan(state.window, 0.8, ext)); }
            else { return false; }
            ev.preventDefault();
            return true;
        }
        lanesBox.addEventListener("keydown", function (ev) {
            const el = ev.target;
            if (!el.classList || !el.classList.contains("pr-ax-mark")) { return; }
            if (windowKeys(ev, Number(el.getAttribute("data-x")))) { return; }
            const marks = Array.prototype.slice.call(lanesBox.querySelectorAll(".pr-ax-mark"));
            const lane = Number(el.getAttribute("data-lane"));
            const x = Number(el.getAttribute("data-x"));
            const row = marks.filter(function (m) { return Number(m.getAttribute("data-lane")) === lane; });
            const at = row.indexOf(el);
            let next = null;
            if (ev.key === "ArrowLeft") { next = row[at - 1]; }
            else if (ev.key === "ArrowRight") { next = row[at + 1]; }
            else if (ev.key === "Home") { next = row[0]; }
            else if (ev.key === "End") { next = row[row.length - 1]; }
            else if (ev.key === "ArrowUp" || ev.key === "ArrowDown") {
                const to = lane + (ev.key === "ArrowUp" ? -1 : 1);
                next = marks.filter(function (m) { return Number(m.getAttribute("data-lane")) === to; }).sort(function (a, b) { return Math.abs(a.getAttribute("data-x") - x) - Math.abs(b.getAttribute("data-x") - x); })[0];
            } else { return; }
            ev.preventDefault();
            if (next) { el.setAttribute("tabindex", "-1"); next.setAttribute("tabindex", "0"); next.focus(); }
        });
        brush.addEventListener("keydown", function (ev) {
            if (windowKeys(ev, 0.5)) { return; }
            if (ev.key === "ArrowLeft") { setWindow(tm.pan(state.window, -0.1, ext)); }
            else if (ev.key === "ArrowRight") { setWindow(tm.pan(state.window, 0.1, ext)); }
            else if (ev.key === "ArrowUp") { setWindow(tm.zoom(state.window, 0.8, 0.5, ext)); }
            else if (ev.key === "ArrowDown") { setWindow(tm.zoom(state.window, 1.25, 0.5, ext)); }
            else if (ev.key === "Home") { setWindow(tm.fit(ext.a, tm.span(state.window), ext)); }
            else if (ev.key === "End") { setWindow(tm.fit(ext.b, tm.span(state.window), ext)); }
            else { return; }
            ev.preventDefault();
        });
        /* pointer on the brush: drag the period, drag one of its edges, or draw a new one */
        brush.addEventListener("pointerdown", function (ev) {
            const rect = brush.getBoundingClientRect();
            function dayAt(x) { return Math.round(ext.a + Math.max(0, Math.min(1, (x - rect.left) / rect.width)) * tm.span(ext)); }
            const start = dayAt(ev.clientX);
            const from = state.window;
            const cls = ev.target.classList;
            const mode = cls.contains("a") ? "a" : cls.contains("b") ? "b" : cls.contains("pr-brush-win") ? "move" : "new";
            function move(e2) {
                const n = dayAt(e2.clientX);
                if (mode === "move") { setWindow(tm.fit(from.a + n - start, tm.span(from), ext)); return; }
                const lo = mode === "a" ? Math.min(n, from.b) : mode === "b" ? from.a : Math.min(start, n);
                const hi = mode === "a" ? from.b : mode === "b" ? Math.max(n, from.a) : Math.max(start, n);
                setWindow(tm.fit(lo, hi - lo + 1, ext));
            }
            function up() { brush.removeEventListener("pointermove", move); brush.removeEventListener("pointerup", up); brush.removeEventListener("pointercancel", up); }
            if (brush.setPointerCapture) { brush.setPointerCapture(ev.pointerId); }
            brush.addEventListener("pointermove", move);
            brush.addEventListener("pointerup", up);
            brush.addEventListener("pointercancel", up);
            if (mode === "new") { setWindow(tm.fit(start - tm.span(from) / 2, tm.span(from), ext)); }
            ev.preventDefault();
        });
        lanesBox.addEventListener("wheel", function (ev) {
            if (!ev.ctrlKey && !ev.shiftKey) { return; }
            const rect = lanesBox.getBoundingClientRect();
            const anchor = Math.max(0, Math.min(1, (ev.clientX - rect.left - 160) / Math.max(1, rect.width - 170)));
            ev.preventDefault();
            setWindow(ev.ctrlKey ? tm.zoom(state.window, ev.deltaY < 0 ? 0.8 : 1.25, anchor, ext) : tm.pan(state.window, ev.deltaY < 0 ? -0.1 : 0.1, ext));
        }, { passive: false });

        /* filters */
        const selects = {};
        function filterSelect(key, labelKey, options) {
            const sel = h("select", { "aria-label": XN.t(labelKey), onchange: function (ev) { st.filters[key] = ev.target.value; draw(); } },
                [h("option", { value: "" }, XN.t(labelKey) + ": " + XN.t("pr.tl.f.all"))].concat(options.map(function (o) { return h("option", { value: o[0] }, o[1]); })));
            sel.value = st.filters[key];
            selects[key] = sel;
            return sel;
        }
        function resetFilters() {
            Object.keys(st.filters).forEach(function (k) { st.filters[k] = ""; if (selects[k]) { selects[k].value = ""; } });
            draw();
        }
        const kinds = [];
        const involved = {};
        const sources = {};
        all.forEach(function (e) {
            if (kinds.indexOf(e.kind) < 0) { kinds.push(e.kind); }
            e.who.concat(e.whereId ? [e.whereId] : []).forEach(function (id) { involved[id] = true; });
            if (e.source) { sources[e.source] = true; }
        });
        const entities = Object.keys(involved).filter(function (id) { return pr.entity(id); }).sort(function (a, b) { return a === person.id ? -1 : b === person.id ? 1 : name(a).localeCompare(name(b)); });
        const filters = h("div.pr-tl-filters",
            filterSelect("kind", "pr.tl.f.kind", kinds.map(function (k) { return [k, XN.t("profiler.kind." + k)]; })),
            filterSelect("entity", "pr.tl.f.entity", entities.map(function (id) { return [id, name(id)]; })),
            filterSelect("source", "pr.tl.f.source", Object.keys(sources).sort().map(function (id) { const s = pr.source(id); return [id, id + (s ? " - " + pr.pick(s.title) : "")]; }).concat([["none", XN.t("pr.pf.no_source")]])),
            filterSelect("confidence", "pr.tl.f.conf", CONFIDENCE.map(function (c) { return [c, XN.t("profiler.reliability." + c)]; })),
            ui.action({ label: XN.t("pr.tl.f.reset"), icon: "refresh", sm: true, ghost: true, onClick: resetFilters }),
            h("span.grow"), count);

        /* go to: a date, a year or an age */
        const msg = h("div.small.pr-goto-msg", { role: "status" });
        const input = h("input", { type: "text", class: "pr-goto-input", "aria-label": XN.t("pr.tl.goto"), placeholder: XN.t("pr.tl.goto_ph"), autocomplete: "off", spellcheck: "false" });
        function go(text) {
            const g = pr.parseGoto(text);
            if (!g.ok) { msg.textContent = XN.t("pr.tl.goto_err." + g.reason, { name: person.name }); msg.className = "small pr-goto-msg bad"; return; }
            state.level = g.level;
            state.cursor = g.date;
            state.selected = "";
            state.window = tm.windowFor(g.level, g.date, ext);
            msg.textContent = XN.t("pr.tl.goto_ok", { label: pr.gotoLabel(g) });
            msg.className = "small pr-goto-msg ok";
            draw();
        }
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); go(input.value); } });
        if (st.flash) { msg.textContent = XN.t("pr.tl.goto_ok", { label: pr.gotoLabel(st.flash) }); msg.className = "small pr-goto-msg ok"; st.flash = null; }
        const gotoBox = h("div.pr-goto", XN.icon("search"), input, h("button.btn.sm", { type: "button", onclick: function () { go(input.value); } }, XN.t("pr.tl.go")));
        const examples = [XN.t("pr.tl.ex.age"), XN.t("pr.tl.ex.year"), XN.t("pr.tl.ex.month"), XN.t("pr.tl.ex.decade")];

        function iconButton(icon, key, onClick) { return h("button.icon-btn.sq", { type: "button", "aria-label": XN.t(key), title: XN.t(key), onclick: onClick }, XN.icon(icon)); }
        const nav = h("div.cluster",
            iconButton("left", "pr.tl.prev", function () { setWindow(tm.pan(state.window, -0.8, ext)); }), rangeText,
            iconButton("right", "pr.tl.next", function () { setWindow(tm.pan(state.window, 0.8, ext)); }),
            iconButton("plus", "pr.tl.zoom_in", function () { setWindow(tm.zoom(state.window, 0.5, 0.5, ext)); }),
            iconButton("minus", "pr.tl.zoom_out", function () { setWindow(tm.zoom(state.window, 2, 0.5, ext)); }));
        const byBox = h("span");
        function drawBy(focus) {
            XN.clear(byBox);
            byBox.appendChild(ui.seg([{ value: "kind", label: XN.t("pr.tl.lanes.kind") }, { value: "entity", label: XN.t("pr.tl.lanes.entity") }], st.by, function (v) { st.by = v; drawBy(true); draw(); }, XN.t("pr.tl.lanes")));
            if (focus) { const on = byBox.querySelector("button.on"); if (on) { on.focus(); } }
        }
        drawBy(false);
        const bar = h("div.pr-tl-bar", unitBox, nav, byBox, h("span.grow"), gotoBox);
        const born = person.born ? h("div.small", XN.icon("user"), " ", h("b", person.name), " - " + XN.t("pr.tl.born_line", { date: pr.date(person.born), age: lib.ageAt(person.born, pr.today()) }), " ", pr.sourceChip(person.bornSource)) : h("div.small.muted", XN.t("pr.tl.no_born", { name: person.name }));
        const axis = ui.panel({ title: XN.t("pr.tl.axis"), icon: "clock", footer: h("div.pr-tl-foot", h("span.muted.xs", XN.t("pr.tl.examples")), examples.map(function (x) { return h("button.chip", { type: "button", onclick: function () { input.value = x; go(x); } }, x); }), msg, h("span.muted.xs.pr-tl-keys", XN.t("pr.tl.keys"))) },
            h("div.stack-l", born, h("div.pr-ax", lanesBox, h("div.pr-ax-row.axis", h("span.pr-ax-name"), ticksBox), h("div.pr-ax-row.overview", h("span.pr-ax-name", XN.t("pr.tl.brush")), brush))));

        draw();
        return { root: pr.page({ title: XN.t("pr.nav.timeline"), lead: XN.t("pr.tl.lead") }, bar, filters, axis, listBox), open: open };
    }

    XN.views.register("profiler.timeline", {
        titleKey: "pr.nav.timeline", icon: "clock", section: "main", order: 30, count: function (ctx) { return pr.profile.events(ctx.data).length; },
        render: function (ctx) {
            const st = ctx.local;
            const state = pr.tl;
            let wanted = "";
            /* #/profiler/timeline/<event id>: show its month, select it and open its panel */
            if (ctx.params[0] !== st.appliedParam) {
                st.appliedParam = ctx.params[0];
                const ev = ctx.params[0] ? lib.byId(pr.profile.events(ctx.data), ctx.params[0]) : null;
                if (ev) {
                    state.selected = ev.id;
                    state.cursor = ev.date;
                    state.level = "year";
                    state.window = null;
                    st.filters = null;
                    wanted = ev.id;
                }
            }
            const built = view(ctx);
            if (wanted) { setTimeout(function () { built.open(wanted); }, 0); }
            return built.root;
        },
    });
})();
