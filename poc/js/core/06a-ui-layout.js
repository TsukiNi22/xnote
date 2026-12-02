/* xnote POC - Graphite layout primitives (XN.ui.*): the building blocks every view uses, so every screen has the same layout.
   page, panel, props, copyButton, toolbar, searchField, split, list, table, dot, tag, kpi, dash, state, drawer, field, section.
   Every function returns a DOM node; every text is already translated by the caller (the helpers only add their own fixed labels).
   The rules of use (which primitive for which need) are in ARCHITECTURE.md, "Layout and ergonomics guide". The older helpers of 06-ui.js
   (modal, confirm, toast, menu, seg, tabs, badge, chip, levelBadge, pageHeader, card, empty, coming, field) keep working. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const t = function (k, p) { return XN.t(k, p); };

    /* a button spec {label, icon, onClick | href, primary, danger, title, disabled} -> a node */
    function action(a, extra) {
        if (a instanceof Node) { return a; }
        const cls = ".btn" + (a.primary ? ".primary" : "") + (a.danger ? ".danger" : "") + (a.ghost ? ".ghost" : "") + (a.sm ? ".sm" : "") + (extra || "");
        const kids = [a.icon ? XN.icon(a.icon) : null, a.label ? h("span", a.label) : null];
        if (a.href) { return h("a" + cls, { href: a.href, title: a.title || null }, kids); }
        return h("button" + cls, { type: "button", title: a.title || null, "aria-label": a.label ? null : (a.title || null), disabled: a.disabled, onclick: a.onClick }, kids);
    }
    ui.action = action;

    /* ---------- copy button: ui.copyButton(text, what) - copies, then toasts "<what> copied" ---------- */
    ui.copyButton = function (text, what) {
        const label = what ? t("ui.copy_value", { what: what }) : t("ui.copy");
        return h("button.icon-btn.sq.copy-btn", { type: "button", title: label, "aria-label": label,
            onclick: function () { XN.util.copyText(text); ui.toast(what ? t("ui.copied_what", { what: what }) : t("ui.copied")); } }, XN.icon("copy"));
    };

    /* ---------- page: ui.page({title, lead, eyebrow, primary, secondary: [], tabs: {options, value, onChange}, wide}, ...children) ----------
       The title on the left, the ONE primary action top right (then the secondary ones), the tabs under the header, the children below. */
    ui.page = function (opts) {
        const kids = Array.prototype.slice.call(arguments, 1);
        const acts = [].concat(opts.secondary || [], opts.primary ? [Object.assign({ primary: true }, opts.primary)] : []).map(function (a) { return action(a); });
        const head = h("header.page-head.pg-head",
            h("div.pg-title", opts.eyebrow ? h("div.eyebrow", opts.eyebrow) : null, h("h1", opts.title), opts.lead ? h("p.lead", opts.lead) : null),
            acts.length ? h("div.pg-actions", acts) : null);
        return h("div.page" + (opts.wide ? ".wide" : ""), head, opts.tabs ? ui.tabs(opts.tabs.options, opts.tabs.value, opts.tabs.onChange) : null, kids);
    };

    /* ---------- panel: ui.panel({title, icon, actions: [], footer, flush, id, tone}, ...body) ----------
       A card: a 40 px head (small caps title + actions), a body, an optional footer. flush = no padding (tables, lists). */
    ui.panel = function (opts) {
        opts = opts || {};
        const kids = Array.prototype.slice.call(arguments, 1);
        const head = opts.title || opts.actions ? h("div.panel-head", opts.icon ? XN.icon(opts.icon) : null, h("h2", opts.title || ""), opts.actions && opts.actions.length ? h("div.panel-actions", opts.actions.map(function (a) { return action(a); })) : null) : null;
        return h("section.panel" + (opts.flush ? ".flush" : "") + (opts.tone ? "." + opts.tone : "") + (opts.id ? "#" + opts.id : ""), head, h("div.panel-body", kids), opts.footer ? h("div.panel-foot", opts.footer) : null);
    };

    /* ---------- props: ui.props([{k, v, copy, mono, tone}]) - a property list, one row per fact, a copy button on the values worth copying ---------- */
    ui.props = function (rows) {
        return h("dl.props", rows.filter(Boolean).map(function (r) {
            const val = r.v instanceof Node ? r.v : h("span" + (r.mono ? ".mono" : "") + (r.tone ? "." + r.tone : ""), r.v === null || r.v === undefined || r.v === "" ? "-" : String(r.v));
            return h("div.prop", h("dt", r.k), h("dd", val, r.copy ? ui.copyButton(typeof r.copy === "string" ? r.copy : String(r.v), r.k) : null));
        }));
    };

    /* ---------- search field: ui.searchField({value, placeholder, onInput, label}) - an input with a magnifier and a clear button ---------- */
    ui.searchField = function (opts) {
        const input = h("input", { type: "search", value: opts.value || "", placeholder: opts.placeholder || t("ui.search"), "aria-label": opts.label || opts.placeholder || t("ui.search"),
            oninput: function () { clear.hidden = !input.value; if (opts.onInput) { opts.onInput(input.value); } } });
        const clear = h("button.sf-clear", { type: "button", title: t("ui.search_clear"), "aria-label": t("ui.search_clear"), hidden: !opts.value,
            onclick: function () { input.value = ""; clear.hidden = true; if (opts.onInput) { opts.onInput(""); } input.focus(); } }, XN.icon("close"));
        clear.hidden = !opts.value;
        return h("div.searchfield", XN.icon("search"), input, clear);
    };

    /* ---------- toolbar: ui.toolbar({search: {value, placeholder, onInput}, filters: [nodes], seg: node, view: {value, onChange}, count, actions: []}) ----------
       Above every list / table: search first, filters next, the view toggle and the count on the right, then the actions. */
    ui.toolbar = function (opts) {
        const view = opts.view ? ui.seg([{ value: "list", label: "", icon: "list", title: t("ui.view_list") }, { value: "grid", label: "", icon: "cards", title: t("ui.view_grid") }], opts.view.value, opts.view.onChange, t("ui.view_list")) : null;
        return h("div.toolbar.tb", { role: "toolbar" },
            opts.search ? ui.searchField(opts.search) : null, opts.filters || null, opts.seg || null, h("span.grow"),
            opts.count !== undefined && opts.count !== null ? h("span.tb-count.muted.xs", { "aria-live": "polite" }, String(opts.count)) : null, view,
            opts.actions ? opts.actions.map(function (a) { return action(a); }) : null);
    };

    /* ---------- split: ui.split({side, main, empty, sideWidth}) - the list on the left, the detail on the right (stacked on a phone) ---------- */
    ui.split = function (opts) {
        return h("div.split2", { style: opts.sideWidth ? { "--side-w": opts.sideWidth } : null },
            h("div.split2-side", opts.side), h("div.split2-main", opts.main || opts.empty || null));
    };

    /* ---------- list: ui.list(items, {dense, empty}) - items [{id, title, sub, meta, icon, badge, selected, href, onClick, actions}] ----------
       A dense list: icon, title (+ sub), badge, meta on the right; the selected row has the accent bar. */
    ui.list = function (items, opts) {
        opts = opts || {};
        if (!items.length) { return opts.empty || ui.state({ kind: "empty", title: t("ui.nothing_yet") }); }
        return h("ul.list.dl" + (opts.dense ? ".dense" : ""), items.map(function (it) {
            const body = [it.icon ? XN.icon(it.icon) : null, h("span.text", h("span.title", it.title), it.sub ? h("span.sub", it.sub) : null), it.badge instanceof Node ? it.badge : (it.badge ? ui.tag(it.badge) : null), it.meta ? h("span.meta", it.meta) : null];
            const row = it.href ? h("a.row" + (it.selected ? ".on" : ""), { href: it.href, "aria-current": it.selected ? "true" : null }, body)
                : h("button.row" + (it.selected ? ".on" : ""), { type: "button", "aria-pressed": it.selected ? "true" : "false", onclick: it.onClick }, body);
            return h("li", row);
        }));
    };

    /* ---------- table: ui.table({cols, rows, sort, onSort, selected, onRow, actions, empty, caption}) ----------
       cols [{key, label, align: "num"|"end", sortable, render(row), mono, width}]; sort {key, dir: "asc"|"desc"}; actions(row) -> [button specs] shown on hover / focus. */
    ui.table = function (opts) {
        const cols = opts.cols;
        if (!opts.rows.length) { return opts.empty || ui.state({ kind: "empty", title: t("ui.no_results"), text: t("ui.no_results_text") }); }
        const head = h("tr", cols.map(function (c) {
            const cls = (c.align === "num" || c.align === "end" ? "num" : "");
            const on = opts.sort && opts.sort.key === c.key;
            const mark = on ? (opts.sort.dir === "desc" ? "down" : "up") : null;
            const th = h("th" + (cls ? "." + cls : ""), { scope: "col", "aria-sort": on ? (opts.sort.dir === "desc" ? "descending" : "ascending") : (c.sortable ? "none" : null), style: c.width ? { width: c.width } : null });
            if (c.sortable && opts.onSort) {
                th.appendChild(h("button.th-sort", { type: "button", title: t("ui.sort_by", { col: c.label }), onclick: function () { opts.onSort(c.key, on && opts.sort.dir === "asc" ? "desc" : "asc"); } }, h("span", c.label), mark ? XN.icon(mark) : XN.icon("sort")));
            } else { th.appendChild(document.createTextNode(c.label)); }
            return th;
        }).concat(opts.actions ? [h("th.row-actions-h", { scope: "col" }, h("span.sr", t("ui.more")))] : []));
        const body = opts.rows.map(function (row, i) {
            const id = opts.rowId ? opts.rowId(row, i) : i;
            const tr = h("tr" + (opts.selected !== undefined && opts.selected === id ? ".sel" : ""), { tabindex: opts.onRow ? "0" : null, "aria-selected": opts.onRow ? String(opts.selected === id) : null,
                onclick: opts.onRow ? function (ev) { if (!ev.target.closest || !ev.target.closest("button, a, input")) { opts.onRow(row, id); } } : null,
                onkeydown: opts.onRow ? function (ev) { if ((ev.key === "Enter" || ev.key === " ") && ev.target === tr) { ev.preventDefault(); opts.onRow(row, id); } } : null },
                cols.map(function (c) {
                    const v = c.render ? c.render(row, i) : row[c.key];
                    return h("td" + (c.align === "num" || c.align === "end" ? ".num" : "") + (c.mono ? ".mono" : ""), v instanceof Node || Array.isArray(v) ? v : (v === null || v === undefined || v === "" ? "-" : String(v)));
                }).concat(opts.actions ? [h("td.row-actions", h("div.ra", opts.actions(row, i).map(function (a) { return action(Object.assign({ ghost: true, sm: true }, a)); })))] : []));
            return tr;
        });
        return h("div.table-wrap.tw", h("table.tbl.dt", opts.caption ? h("caption.sr", opts.caption) : null, h("thead", head), h("tbody", body)));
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

    /* ---------- state: ui.state({kind: "empty"|"loading"|"error", title, text, icon, action: {label, onClick, icon}, secondary}) ----------
       An empty / loading / error block: one icon, one line, one sentence, ONE primary action. */
    ui.state = function (o) {
        const kind = o.kind || "empty";
        const icon = o.icon || { empty: "inbox", loading: "refresh", error: "alert" }[kind];
        const title = o.title || (kind === "loading" ? t("ui.loading") : kind === "error" ? t("ui.error") : t("ui.nothing_yet"));
        const act = o.action || (kind === "error" && o.onRetry ? { label: t("ui.retry"), icon: "refresh", onClick: o.onRetry } : null);
        return h("div.state." + kind, { role: kind === "error" ? "alert" : (kind === "loading" ? "status" : null), "aria-busy": kind === "loading" ? "true" : null },
            h("span.state-icon", XN.icon(icon)), h("h3", title), o.text ? h("p.muted", o.text) : null,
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

    /* ---------- field with help and inline validation: ui.field(label, control, {help, error, required}) ---------- */
    const baseField = ui.field;
    ui.field = function (label, control, o) {
        if (!o) { return baseField(label, control); }
        const id = XN.util.uid("f");
        const msg = o.error ? h("small.field-msg.err", { id: id + "-m", role: "alert" }, o.error) : (o.help ? h("small.field-msg", { id: id + "-m" }, o.help) : null);
        if (control && control.setAttribute) { control.setAttribute("aria-describedby", msg ? id + "-m" : ""); if (o.error) { control.setAttribute("aria-invalid", "true"); } }
        return h("label.field" + (o.error ? ".invalid" : ""), h("span", label, o.required ? h("i.req", { title: t("ui.required") }, " *") : null), control, msg);
    };

    /* ---------- danger confirmation: ui.confirmDanger(title, text, onYes, label) - a destructive action is always confirmed, in red ---------- */
    ui.confirmDanger = function (title, text, onYes, label) {
        ui.modal({ title: title, width: 440, body: h("p", text), actions: [{ label: t("ui.cancel") }, { label: label || t("ui.delete"), onClick: onYes, danger: true }] });
    };

    /* ---------- section: ui.section(title, ...children) - a titled group inside a panel or a page (h3 + a hairline) ---------- */
    ui.section = function (title, actions) {
        const kids = Array.prototype.slice.call(arguments, 2);
        return h("section.sec", h("div.sec-head", h("h3", title), actions ? h("div.sec-actions", [].concat(actions).map(function (a) { return action(a); })) : null), kids);
    };
})();
