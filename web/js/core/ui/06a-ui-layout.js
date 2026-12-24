/* xnote POC - Graphite layout primitives (XN.ui.*): the building blocks every view uses, so every screen has the same layout.
   page, panel, props (+ secret rows), copyButton, toolbar, searchField, split, nav, list, table (+ groups), dot, tag, kpi, dash, state, drawer,
   field (+ live validation), stepper, section.
   Every function returns a DOM node; every text is already translated by the caller (the helpers only add their own fixed labels).
   The rules of use (which primitive for which need) are in ARCHITECTURE.md, "Layout and ergonomics guide". The older helpers of 06-ui.js
   (modal, confirm, toast, menu, seg, tabs, badge, chip, levelBadge, pageHeader, card, empty, coming, field) keep working. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const t = function (k, p) { return XN.t(k, p); };

    /* a button spec {label, icon, onClick | href, primary, danger, ghost, sm, pressed (a toggle: aria-pressed), title, disabled} -> a node */
    function action(a, extra) {
        if (a instanceof Node) { return a; }
        const cls = ".btn" + (a.primary ? ".primary" : "") + (a.danger ? ".danger" : "") + (a.ghost ? ".ghost" : "") + (a.sm ? ".sm" : "") + (a.pressed ? ".on" : "") + (extra || "");
        const kids = [a.icon ? XN.icon(a.icon) : null, a.label ? h("span", a.label) : null];
        if (a.href) { return h("a" + cls, { href: a.href, title: a.title || null }, kids); }
        return h("button" + cls, { type: "button", title: a.title || null, "aria-label": a.label ? null : (a.title || null), "aria-pressed": a.pressed === undefined ? null : String(!!a.pressed), disabled: a.disabled, onclick: a.onClick }, kids);
    }
    ui.action = action;

    /* ---------- copy button: ui.copyButton(text | () => text, what, onCopy) - copies, then toasts "<what> copied" ----------
       onCopy replaces the default copy (a view that copies with its own rules, e.g. a clipboard that clears itself). */
    ui.copyButton = function (text, what, onCopy) {
        const label = what ? t("ui.copy_value", { what: what }) : t("ui.copy");
        return h("button.icon-btn.sq.copy-btn", { type: "button", title: label, "aria-label": label,
            onclick: function () {
                if (onCopy) { onCopy(); return; }
                XN.util.copyText(typeof text === "function" ? text() : text); ui.toast(what ? t("ui.copied_what", { what: what }) : t("ui.copied"));
            } }, XN.icon("copy"));
    };

    /* ---------- page: ui.page({title, lead, eyebrow, primary (a spec or a Node), secondary: [], tabs: {options, value, onChange}, wide}, ...children) ----------
       The title on the left, the ONE primary action top right (then the secondary ones), the tabs under the header, the children below. */
    ui.page = function (opts) {
        const kids = Array.prototype.slice.call(arguments, 1);
        const prim = opts.primary instanceof Node ? opts.primary : (opts.primary ? Object.assign({ primary: true }, opts.primary) : null);
        const acts = [].concat(opts.secondary || [], prim ? [prim] : []).map(function (a) { return action(a); });
        const head = h("header.page-head.pg-head",
            h("div.pg-title", opts.eyebrow ? h("div.eyebrow", opts.eyebrow) : null, h("h1", opts.title), opts.lead ? h("p.lead", opts.lead) : null),
            acts.length ? h("div.pg-actions", acts) : null);
        return h("div.page" + (opts.wide ? ".wide" : ""), head, opts.tabs ? ui.tabs(opts.tabs.options, opts.tabs.value, opts.tabs.onChange) : null, kids);
    };

    /* ---------- panel: ui.panel({title, icon, count, actions: [], footer, flush, id, tone, class}, ...body) ----------
       A card: a 40 px head (small caps title + count tag + actions), a body, an optional footer. flush = no padding (tables, lists).
       tone: "ok" | "warn" | "danger" colours the border; class adds your own classes. */
    ui.panel = function (opts) {
        opts = opts || {};
        const kids = Array.prototype.slice.call(arguments, 1);
        const hasCount = opts.count !== undefined && opts.count !== null;
        const head = opts.title || hasCount || (opts.actions && opts.actions.length) ? h("div.panel-head", opts.icon ? XN.icon(opts.icon) : null, h("h2", opts.title || ""),
            hasCount ? (opts.count instanceof Node ? opts.count : h("span.tag.panel-count", String(opts.count))) : null,
            opts.actions && opts.actions.length ? h("div.panel-actions", opts.actions.map(function (a) { return action(a); })) : null) : null;
        const extra = opts.class ? "." + String(opts.class).trim().split(/\s+/).join(".") : "";
        return h("section.panel" + (opts.flush ? ".flush" : "") + (opts.tone ? "." + opts.tone : "") + extra + (opts.id ? "#" + opts.id : ""), head, h("div.panel-body", kids), opts.footer ? h("div.panel-foot", opts.footer) : null);
    };

    /* ---------- props: ui.props([{k, v, copy, mono, tone, secret...}]) - a property list, one row per fact ----------
       copy: true | a string | a function (your own copy; no toast from here). A secret row is masked and shown only while the button
       (or the Space key) is held: {k, secret: true, reveal: () => text, render(text, box), mask: () => Node, block, onHide, copy}. */
    const liveSecrets = [];
    ui.hideSecrets = function () { liveSecrets.slice().forEach(function (rec) { rec.hide(); }); };
    function bullets(n) { return new Array(n + 1).join("\u2022"); }
    function secretCell(r) {
        const box = h("div.secret-value" + (r.block ? ".block" : ""));
        let open = false;
        const rec = { hide: hide };
        function drawMask() {
            XN.clear(box);
            box.classList.remove("revealed");
            box.appendChild(r.mask ? r.mask() : h("span.secret-mask", r.block ? [bullets(22), h("br"), bullets(30), h("br"), bullets(14)] : bullets(12)));
        }
        function show() {
            if (open) { return; }
            open = true;
            liveSecrets.push(rec);
            const got = r.reveal();
            function draw(text) {
                XN.clear(box);
                box.classList.add("revealed");
                if (r.render) { r.render(text, box); } else { box.appendChild(document.createTextNode(text)); }
            }
            if (got && got.then) { got.then(function (text) { if (open) { draw(text); } }, function () { hide(); }); } else { draw(got); }
            hold.classList.add("on");
            hold.setAttribute("aria-pressed", "true");
        }
        function hide() {
            if (!open) { return; }
            open = false;
            liveSecrets.splice(liveSecrets.indexOf(rec), 1);
            if (r.onHide) { r.onHide(); }
            drawMask();
            hold.classList.remove("on");
            hold.setAttribute("aria-pressed", "false");
        }
        const hold = h("button.btn.sm.reveal-hold", { type: "button", "aria-pressed": "false", "aria-label": t("ui.hold_aria", { label: r.k }), title: t("ui.hold_title") }, XN.icon("eye"), h("span", t("ui.hold")));
        hold.addEventListener("pointerdown", function (ev) {
            ev.preventDefault();
            try { hold.setPointerCapture(ev.pointerId); } catch (e) { /* no capture: pointerleave hides */ }
            show();
        });
        ["pointerup", "pointercancel", "lostpointercapture", "pointerleave", "blur"].forEach(function (name) { hold.addEventListener(name, hide); });
        hold.addEventListener("keydown", function (ev) { if (ev.key === " " || ev.code === "Space") { ev.preventDefault(); if (!ev.repeat) { show(); } } });
        hold.addEventListener("keyup", function (ev) { if (ev.key === " " || ev.code === "Space") { ev.preventDefault(); hide(); } });
        hold.addEventListener("click", function (ev) { ev.preventDefault(); });
        hold.addEventListener("contextmenu", function (ev) { ev.preventDefault(); });
        drawMask();
        return [box, hold];
    }
    function rowCopy(r) {
        if (r.copy === false || (!r.copy && !r.secret)) { return null; }
        if (typeof r.copy === "function") { return ui.copyButton(null, r.k, r.copy); }
        if (r.secret) { return ui.copyButton(function () { const text = r.reveal(); if (r.onHide) { r.onHide(); } return text; }, r.k); }
        return ui.copyButton(typeof r.copy === "string" ? r.copy : String(r.v), r.k);
    }
    ui.propRow = function (r) {
        const cells = r.secret ? secretCell(r) : [r.v instanceof Node ? r.v : h("span" + (r.mono ? ".mono" : "") + (r.tone ? "." + r.tone : ""), r.v === null || r.v === undefined || r.v === "" ? "-" : String(r.v))];
        return h("div.prop" + (r.secret ? ".secret" : "") + (r.block ? ".block" : ""), h("dt", r.k), h("dd", cells, rowCopy(r)));
    };
    ui.props = function (rows) { return h("dl.props", rows.filter(Boolean).map(ui.propRow)); };

    /* ---------- search field: ui.searchField({value, placeholder, onInput, label}) - an input with a magnifier and a clear button ---------- */
    ui.searchField = function (opts) {
        const input = h("input", { type: "search", value: opts.value || "", placeholder: opts.placeholder || t("ui.search"), "aria-label": opts.label || opts.placeholder || t("ui.search"),
            oninput: function () { clear.hidden = !input.value; if (opts.onInput) { opts.onInput(input.value); } } });
        const clear = h("button.sf-clear", { type: "button", title: t("ui.search_clear"), "aria-label": t("ui.search_clear"), hidden: !opts.value,
            onclick: function () { input.value = ""; clear.hidden = true; if (opts.onInput) { opts.onInput(""); } input.focus(); } }, XN.icon("close"));
        clear.hidden = !opts.value;
        return h("div.searchfield", XN.icon("search"), input, clear);
    };

    /* ---------- toolbar: ui.toolbar({search, filters: [nodes], selects: [{label, options: [{value, label}], value, onChange}], seg: node | [nodes], chips: node | [nodes], view: {value, onChange}, count, actions: []}) ----------
       Above every list / table: search first, then the filters (selects with a label, segmented filters, chips that wrap and take the free width),
       the view toggle and the count on the right, then the actions. count is a text or a Node; the returned toolbar has setCount(textOrNode)
       to change it live (no querySelector). */
    ui.toolbar = function (opts) {
        const view = opts.view ? ui.seg([{ value: "list", label: "", icon: "list", title: t("ui.view_list") }, { value: "grid", label: "", icon: "cards", title: t("ui.view_grid") }], opts.view.value, opts.view.onChange, t("ui.view_list")) : null;
        const countEl = opts.count !== undefined && opts.count !== null ? h("span.tb-count.muted.xs", { "aria-live": "polite" }) : null;
        function setCount(v) { if (!countEl) { return; } XN.clear(countEl); if (v instanceof Node) { countEl.appendChild(v); } else { countEl.appendChild(document.createTextNode(v === null || v === undefined ? "" : String(v))); } }
        setCount(opts.count);
        const selects = (opts.selects || []).map(function (s) {
            return h("label.tb-select", s.label ? h("span.muted.xs", s.label) : null,
                h("select", { "aria-label": s.ariaLabel || s.label || null, onchange: function (ev) { if (s.onChange) { s.onChange(ev.target.value); } } },
                    s.options.map(function (o) { return h("option", { value: o.value, selected: o.value === s.value }, o.label); })));
        });
        const bar = h("div.toolbar.tb", { role: "toolbar" },
            opts.search ? ui.searchField(opts.search) : null, opts.filters || null, selects, opts.seg || null, opts.chips ? h("div.tb-chips", { role: "group", "aria-label": opts.chipsLabel || null }, opts.chips) : null, h("span.grow"),
            countEl, view, opts.actions ? opts.actions.map(function (a) { return action(a); }) : null);
        bar.setCount = setCount;
        bar.countEl = countEl;
        return bar;
    };

    /* ---------- split: ui.split({side, main, empty, sideWidth, sidePosition: "left" | "right", sideBox: false}) - the list on the left, the detail on the right
       (stacked on a phone, the main part first when the side is on the right). sideBox: false = no border / background around the side
       (it holds panels of its own). ---------- */
    ui.split = function (opts) {
        const right = opts.sidePosition === "right";
        const side = h("div.split2-side", opts.side);
        const main = h("div.split2-main", opts.main || opts.empty || null);
        return h("div.split2" + (right ? ".right" : "") + (opts.sideBox === false ? ".bare" : ""), { style: opts.sideWidth ? { "--side-w": opts.sideWidth } : null }, right ? [main, side] : [side, main]);
    };

    /* ---------- nav: ui.nav({label, sections: [{title, items: [{label, icon, href | onClick, badge, active}]}]}) - a side navigation with headings
       (settings categories, a split sidebar); the active item has the accent bar. ---------- */
    ui.nav = function (o) {
        return h("nav.snav", { "aria-label": o.label || null }, o.sections.map(function (sec) {
            return h("div.snav-sec", sec.title ? h("h3.snav-title", sec.title) : null, h("ul", sec.items.filter(Boolean).map(function (it) {
                const body = [it.icon ? XN.icon(it.icon) : null, h("span.snav-label", it.label), it.badge instanceof Node ? it.badge : (it.badge ? ui.tag(String(it.badge)) : null)];
                return h("li", it.href ? h("a.snav-item" + (it.active ? ".on" : ""), { href: it.href, "aria-current": it.active ? "page" : null }, body)
                    : h("button.snav-item" + (it.active ? ".on" : ""), { type: "button", "aria-current": it.active ? "true" : null, onclick: it.onClick }, body));
            })));
        }));
    };

    /* ---------- list: ui.list(items, {dense, empty, query, onClear, actionsVisible}) - items [{id, title, sub, meta, icon, badge, selected, href, onClick, actions}] ----------
       A dense list: icon, title (+ sub), badge, meta on the right; the selected row has the accent bar. actions = button specs shown on hover / focus
       (always with actionsVisible: "always"). With a query and no item, the empty-search state (query, onClear) is shown. */
    function emptyOf(opts, dflt) {
        if (opts.empty) { return opts.empty; }
        if (opts.query || opts.onClear) { return ui.state({ kind: "noresults", query: opts.query || "", onClear: opts.onClear }); }
        return dflt;
    }
    ui.list = function (items, opts) {
        opts = opts || {};
        if (!items.length) { return emptyOf(opts, ui.state({ kind: "empty", title: t("ui.nothing_yet") })); }
        return h("ul.list.dl" + (opts.dense ? ".dense" : "") + (opts.actionsVisible === "always" ? ".ra-always" : ""), items.map(function (it) {
            const body = [it.icon ? XN.icon(it.icon) : null, h("span.text", h("span.title", it.title), it.sub ? h("span.sub", it.sub) : null), it.badge instanceof Node ? it.badge : (it.badge ? ui.tag(it.badge) : null), it.meta ? h("span.meta", it.meta) : null];
            const row = it.href ? h("a.row" + (it.selected ? ".on" : ""), { href: it.href, "aria-current": it.selected ? "true" : null }, body)
                : h("button.row" + (it.selected ? ".on" : ""), { type: "button", "aria-pressed": it.selected ? "true" : "false", onclick: it.onClick }, body);
            const ra = it.actions && it.actions.length ? h("div.ra", it.actions.map(function (a) { return action(Object.assign({ ghost: true, sm: true }, a)); })) : null;
            return h("li" + (ra ? ".has-ra" : ""), row, ra);
        }));
    };

    /* ---------- table: ui.table({cols, rows | groups, sort, onSort, sortLocal, selected, onRow, rowId, rowClass, actions, actionsVisible, empty, query, onClear, caption}) ----------
       cols [{key, label, align: "num"|"end", sortable, sortValue(row), render(row), mono, width}]; sort {key, dir: "asc"|"desc"};
       actions(row) -> [button specs] shown on hover / focus (always, touch included, with actionsVisible: "always");
       rowClass(row, i) -> extra classes of a row (dim a rejected row, mark a milestone); actionsWidth: css width of the actions column of a fixed table; fixed: true = equal column widths from the cols' width (tables stacked in sections);
       groups [{title, count, rows}] = section header rows inside ONE table (instead of rows); sortLocal: true sorts the rows (inside each group) with
       sortValue(row) or row[key] - otherwise sort the rows yourself (ui.sortRows(rows, sort, cols)). */
    ui.sortRows = function (rows, sort, cols) {
        if (!sort) { return rows.slice(); }
        const col = (cols || []).filter(function (c) { return c.key === sort.key; })[0] || { key: sort.key };
        const val = function (r) { return col.sortValue ? col.sortValue(r) : r[col.key]; };
        return rows.slice().sort(function (a, b) {
            const x = val(a), y = val(b);
            const c = typeof x === "number" && typeof y === "number" ? x - y : String(x === undefined || x === null ? "" : x).localeCompare(String(y === undefined || y === null ? "" : y), undefined, { numeric: true });
            return sort.dir === "desc" ? -c : c;
        });
    };
    ui.table = function (opts) {
        const cols = opts.cols;
        const groups = opts.groups ? opts.groups.filter(function (g) { return g.rows.length || g.keepEmpty; }) : null;
        const total = groups ? groups.reduce(function (n, g) { return n + g.rows.length; }, 0) : opts.rows.length;
        if (!total) { return emptyOf(opts, ui.state({ kind: "empty", title: t("ui.no_results"), text: t("ui.no_results_text") })); }
        const ncols = cols.length + (opts.actions ? 1 : 0);
        const head = h("tr", cols.map(function (c) {
            const cls = (c.align === "num" || c.align === "end" ? "num" : "");
            const on = opts.sort && opts.sort.key === c.key;
            const mark = on ? (opts.sort.dir === "desc" ? "down" : "up") : null;
            const th = h("th" + (cls ? "." + cls : ""), { scope: "col", "aria-sort": on ? (opts.sort.dir === "desc" ? "descending" : "ascending") : (c.sortable ? "none" : null), style: c.width ? { width: c.width } : null });
            if (c.sortable && opts.onSort) {
                th.appendChild(h("button.th-sort", { type: "button", title: t("ui.sort_by", { col: c.label }), onclick: function () { opts.onSort(c.key, on && opts.sort.dir === "asc" ? "desc" : "asc"); } }, h("span", c.label), mark ? XN.icon(mark) : XN.icon("sort")));
            } else { th.appendChild(document.createTextNode(c.label)); }
            return th;
        }).concat(opts.actions ? [h("th.row-actions-h", { scope: "col", style: opts.actionsWidth ? { width: opts.actionsWidth } : null }, h("span.sr", t("ui.more")))] : []));
        let n = 0;
        function buildRow(row) {
            const i = n++;
            const id = opts.rowId ? opts.rowId(row, i) : i;
            const extra = opts.rowClass ? opts.rowClass(row, i) : "";
            const tr = h("tr" + (opts.selected !== undefined && opts.selected === id ? ".sel" : "") + (extra ? "." + String(extra).trim().split(/\s+/).join(".") : ""), { tabindex: opts.onRow ? "0" : null, "aria-selected": opts.onRow ? String(opts.selected === id) : null,
                onclick: opts.onRow ? function (ev) { if (!ev.target.closest || !ev.target.closest("button, a, input")) { opts.onRow(row, id); } } : null,
                onkeydown: opts.onRow ? function (ev) { if ((ev.key === "Enter" || ev.key === " ") && ev.target === tr) { ev.preventDefault(); opts.onRow(row, id); } } : null },
                cols.map(function (c) {
                    const v = c.render ? c.render(row, i) : row[c.key];
                    return h("td" + (c.align === "num" || c.align === "end" ? ".num" : "") + (c.mono ? ".mono" : ""), v instanceof Node || Array.isArray(v) ? v : (v === null || v === undefined || v === "" ? "-" : String(v)));
                }).concat(opts.actions ? [h("td.row-actions", h("div.ra", opts.actions(row, i).map(function (a) { return action(Object.assign({ ghost: true, sm: true }, a)); })))] : []));
            return tr;
        }
        const sorted = function (rows) { return opts.sortLocal ? ui.sortRows(rows, opts.sort, cols) : rows; };
        const bodies = groups ? groups.map(function (g) {
            return h("tbody.grp-body", h("tr.grp", h("th", { colspan: String(ncols), scope: "colgroup" }, h("span.grp-title", g.title), h("span.tag", String(g.count !== undefined ? g.count : g.rows.length)))), sorted(g.rows).map(buildRow));
        }) : [h("tbody", sorted(opts.rows).map(buildRow))];
        return h("div.table-wrap.tw", h("table.tbl.dt" + (opts.actionsVisible === "always" ? ".ra-always" : "") + (opts.fixed ? ".fixed" : ""), opts.caption ? h("caption.sr", opts.caption) : null, h("thead", head), bodies));
    };

    /* ---------- status dot, tag ---------- */
    ui.dot = function (kind, text) { return h("span.st-item", h("i.dot" + (kind ? "." + kind : "")), text || null); };
    ui.tag = function (text, kind) { return h("span.tag" + (kind ? "." + kind : ""), text); };

    /* ---------- kpi: ui.kpi({label, value, sub, delta, tone, icon, href, spark: [numbers]}) - a tile of a mode home ---------- */
    ui.kpi = function (o) {
        const spark = o.spark && o.spark.length ? XN.s("svg", { class: "kpi-spark", viewBox: "0 0 60 18", "aria-hidden": "true", preserveAspectRatio: "none" }, XN.s("polyline", { points: sparkPoints(o.spark), fill: "none", stroke: "currentColor", "stroke-width": "1.5" })) : null;
        const body = [h("span.kpi-label", o.icon ? XN.icon(o.icon) : null, o.label), h("span.kpi-value" + (o.tone ? "." + o.tone : ""), String(o.value)), o.sub || o.delta ? h("span.kpi-sub", o.delta ? h("b", o.delta) : null, o.sub ? " " + o.sub : null) : null, spark];
        return o.href ? h("a.kpi", { href: o.href }, body) : (o.onClick ? h("button.kpi", { type: "button", onclick: o.onClick }, body) : h("div.kpi", body));
    };
    function sparkPoints(v) {
        const lo = Math.min.apply(null, v), hi = Math.max.apply(null, v), span = hi - lo || 1;
        return v.map(function (x, i) { return (v.length === 1 ? 30 : Math.round(i * 60 / (v.length - 1))) + "," + (16 - Math.round((x - lo) / span * 14)); }).join(" ");
    }

    /* ---------- dash: ui.dash({kpis: [kpi opts], quick: [button specs], recent: {title, items: list items}, activity: {title, items}, alerts: {title, items}, extra: [nodes]}) ----------
       The grid of a mode home: KPI tiles on top, quick actions, then recent items (wide) beside the alerts and the activity. */
    ui.dash = function (o) {
        const panelList = function (spec, icon, titleKey) { return spec && spec.items ? ui.panel({ title: spec.title || t(titleKey), icon: icon, flush: true, actions: spec.actions || [] }, ui.list(spec.items, { dense: true, empty: spec.empty })) : null; };
        return h("div.dash",
            o.kpis && o.kpis.length ? h("div.dash-kpis", o.kpis.map(ui.kpi)) : null,
            o.quick && o.quick.length ? ui.panel({ title: t("ui.quick_actions"), icon: "bolt" }, h("div.dash-quick", o.quick.map(function (a) { return action(a); }))) : null,
            h("div.dash-cols", h("div.dash-main", panelList(o.recent, "clock", "ui.recent"), o.extra || null), h("div.dash-side", panelList(o.alerts, "alert", "ui.alerts"), panelList(o.activity, "bolt", "ui.activity"))));
    };

    /* ---------- state: ui.state({kind: "empty"|"loading"|"error"|"noresults", title, text, icon, action: {label, onClick, icon}, secondary, onRetry, query, onClear}) ----------
       An empty / loading / error block: one icon, one line, one sentence, ONE primary action. "noresults" = the empty search:
       the title names the query, onClear adds a "clear the search" button. */
    ui.state = function (o) {
        const kind = o.kind || "empty";
        const nores = kind === "noresults";
        const cls = nores ? "empty" : kind;
        const icon = o.icon || { empty: "inbox", loading: "refresh", error: "alert", noresults: "search" }[kind];
        const title = o.title || (kind === "loading" ? t("ui.loading") : kind === "error" ? t("ui.error") : nores ? (o.query ? t("ui.no_results_for", { q: o.query }) : t("ui.no_results")) : t("ui.nothing_yet"));
        const text = o.text || (nores ? (o.query ? t("ui.no_results_for_text") : t("ui.no_results_text")) : null);
        const act = o.action || (kind === "error" && o.onRetry ? { label: t("ui.retry"), icon: "refresh", onClick: o.onRetry } : null) || (nores && o.onClear ? { label: t("ui.search_clear"), icon: "close", primary: false, onClick: o.onClear } : null);
        return h("div.state." + cls + (nores ? ".noresults" : ""), { role: kind === "error" ? "alert" : (kind === "loading" ? "status" : null), "aria-busy": kind === "loading" ? "true" : null },
            h("span.state-icon", XN.icon(icon)), h("h3", title), text ? h("p.muted", text) : null,
            act || o.secondary ? h("div.state-actions", act ? action(Object.assign({ primary: true }, act)) : null, o.secondary ? action(o.secondary) : null) : null);
    };

    /* ---------- drawer: ui.drawer({title, body, actions: [{label, primary, onClick}], width, onClose}) - a panel sliding in from the right (detail, edit form) ---------- */
    ui.drawer = function (o) {
        const back = h("div.drawer-back");
        const prev = document.activeElement;
        const box = h("aside.drawer", { role: "dialog", "aria-modal": "true", "aria-label": o.title || "", style: { "--dw": (o.width || 420) + "px" } });
        function close() { back.remove(); document.removeEventListener("keydown", onKey, true); if (prev && prev.focus) { try { prev.focus(); } catch (e) { /* ignore */ } } if (o.onClose) { o.onClose(); } }
        function onKey(ev) { if (ev.key === "Escape") { ev.stopPropagation(); close(); } }
        box.appendChild(h("div.drawer-head", h("h2", o.title || ""), h("button.icon-btn", { type: "button", "aria-label": t("ui.close"), onclick: close }, XN.icon("close"))));
        box.appendChild(h("div.drawer-body", o.body || null));
        if (o.actions && o.actions.length) { box.appendChild(h("div.drawer-foot", o.actions.map(function (a) { return action(Object.assign({}, a, { onClick: function () { if (a.onClick) { a.onClick({ close: close }); } if (a.close !== false) { close(); } } })); }))); }
        back.appendChild(box);
        back.addEventListener("mousedown", function (ev) { if (ev.target === back) { close(); } });
        document.addEventListener("keydown", onKey, true);
        document.body.appendChild(back);
        const first = box.querySelector("input, textarea, select, button.primary");
        if (first && first.focus) { first.focus(); }
        return { el: box, body: box.querySelector(".drawer-body"), close: close };
    };

    /* ---------- field: ui.field(label, control, {help, error, required}) - a labelled control with a help line and inline validation ----------
       The node it returns is also the handle: el.input is the control, el.setError(text | "") shows / clears the error and el.setHelp(text) changes the
       help, both WITHOUT rebuilding anything (the input keeps the focus while the user types). */
    const baseField = ui.field;
    ui.field = function (label, control, o) {
        if (!o) { return baseField(label, control); }
        const id = XN.util.uid("f");
        let help = o.help || "";
        let err = o.error || "";
        const msg = h("small.field-msg", { id: id + "-m", "aria-live": "polite" });
        const el = h("label.field", h("span", label, o.required ? h("i.req", { title: t("ui.required") }, " *") : null), control, msg);
        function paint() {
            msg.textContent = err || help;
            msg.className = "field-msg" + (err ? " err" : "");
            el.className = "field" + (err ? " invalid" : "");
            if (control && control.setAttribute) {
                control.setAttribute("aria-invalid", err ? "true" : "false");
                control.setAttribute("aria-describedby", err || help ? id + "-m" : "");
            }
        }
        el.el = el;
        el.input = control;
        el.setError = function (text) { err = text || ""; paint(); };
        el.setHelp = function (text) { help = text || ""; paint(); };
        paint();
        return el;
    };

    /* ---------- stepper: ui.stepper(steps, at, {vertical, label}) - numbered steps of a wizard; steps [string | {label, onClick, disabled, done}], at = current index ----------
       The steps before `at` are done (a check), the current one is filled; a step with onClick is a button. vertical = a column (side of a wizard). */
    ui.stepper = function (steps, at, o) {
        o = o || {};
        return h("ol.stepper" + (o.vertical ? ".vertical" : ""), { "aria-label": o.label || t("ui.steps") }, steps.map(function (st, i) {
            st = typeof st === "string" ? { label: st } : st;
            const done = st.done !== undefined ? st.done : i < at;
            const now = i === at;
            const body = [h("span.n", done ? XN.icon("check") : String(i + 1)), h("span.t", st.label)];
            return h("li", { class: now ? "now" : done ? "done" : "", "aria-current": now ? "step" : null },
                st.onClick ? h("button", { type: "button", disabled: !!st.disabled, onclick: st.onClick }, body) : h("span.step", body));
        }));
    };

    /* ---------- danger confirmation: ui.confirmDanger(title, text, onYes, label) - a destructive action is always confirmed, in red ---------- */
    ui.confirmDanger = function (title, text, onYes, label) {
        ui.modal({ title: title, width: 440, body: h("p", text), actions: [{ label: t("ui.cancel") }, { label: label || t("ui.delete"), onClick: onYes, danger: true }] });
    };

    /* ---------- menus: always on the top layer (a child of body, above modals and drawers), so no card or scroll box cuts them.
       ui.placeMenu(menu, anchor) keeps one inside the window and above the demo bar: under the anchor, over it when there is no room,
       else as high as needed (it scrolls when taller than the window). ui.menu applies it by itself. ---------- */
    ui.placeMenu = function (menu, anchor) {
        const a = anchor.getBoundingClientRect();
        const box = menu.getBoundingClientRect();
        const bar = document.querySelector(".pocbar");
        const bottom = window.innerHeight - ((bar && bar.offsetHeight) || 0) - 8;
        const height = Math.min(box.height, bottom - 8);
        let top = a.bottom + 4;
        if (top + height > bottom) { top = a.top - height - 4 >= 8 ? a.top - height - 4 : Math.max(8, bottom - height); }
        const left = Math.max(8, Math.min(a.left, window.innerWidth - box.width - 8));
        menu.style.maxHeight = (bottom - 8) + "px";
        menu.style.top = (top + (window.scrollY || 0)) + "px";
        menu.style.left = (left + (window.scrollX || 0)) + "px";
    };
    const baseMenu = ui.menu;
    ui.menu = function (anchor, items) {
        const menu = baseMenu(anchor, items);
        if (window.innerHeight) { ui.placeMenu(menu, anchor); }
        return menu;
    };

    /* ---------- section: ui.section(title, ...children) - a titled group inside a panel or a page (h3 + a hairline) ---------- */
    ui.section = function (title, actions) {
        const kids = Array.prototype.slice.call(arguments, 2);
        return h("section.sec", h("div.sec-head", h("h3", title), actions ? h("div.sec-actions", [].concat(actions).map(function (a) { return action(a); })) : null), kids);
    };
})();
