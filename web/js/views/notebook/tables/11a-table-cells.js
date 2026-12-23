/* xnote POC - Notebook tables, values: how a value shows (tags, stars, links, pages, files), the picker popover of the choice
   columns and the form control of the row drawer. Namespace: XN.notebook.tcell. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;
    const tbl = nb.tbl;
    const tcell = (nb.tcell = {});
    const pick = XN.i18n.pick;

    const TONES = 6; // tag tones of the choices, by position in the options
    tcell.tone = function (col, value) { const i = (col.options || []).indexOf(value); return i < 0 ? 0 : i % TONES; };
    tcell.label = function (col, value) { return tbl.display(col, value, nb.valueLabel); };
    tcell.title = function (table, row) { return String(row.cells[table.columns[0].id] || t("nb.table.new_item")); };

    function choiceTag(col, value) { return h("span.nb-opt.o" + tcell.tone(col, value), value); }
    function personTag(value) {
        return h("span.nb-author", h("i.nb-avatar", { "aria-hidden": "true" }, String(value).split(/\s+/).map(function (w) { return w.charAt(0); }).slice(0, 2).join("")), value);
    }
    /* the choices of a column: [{value, label}] */
    tcell.choices = function (col) {
        const data = nb.data();
        if (col.type === "relation") { return data.pages.map(function (p) { return { value: p.id, label: p.title }; }); }
        if (col.type === "file") { return data.media.map(function (m) { return { value: m.id, label: nb.valueLabel(col, m.id) }; }); }
        const list = col.options && col.options.length ? col.options : (col.type === "person" ? data.people || [] : []);
        return list.map(function (o) { return { value: o, label: o }; });
    };

    /* the node of a value. opts {inner: tabindex of what can be focused inside, rate(n): stars become buttons} */
    tcell.show = function (col, value, opts) {
        const o = opts || {};
        const inner = o.inner === undefined ? null : o.inner;
        if (col.type === "checkbox") { return h("span.nb-checkmark" + (value ? ".on" : ""), { role: "img", "aria-label": t("nb.table.bool." + !!value) }, value ? XN.icon("check") : null); }
        if (col.type === "rating") {
            const stars = nb.kit.rating(value, pick(col.name), o.rate);
            if (inner !== null) { Array.prototype.slice.call(stars.querySelectorAll("button")).forEach(function (b) { b.setAttribute("tabindex", String(inner)); }); }
            return stars;
        }
        if (tbl.isEmpty(value)) { return h("span.nb-empty", { "aria-label": t("nb.table.no_value") }, ""); }
        if (col.type === "select") { return choiceTag(col, value); }
        if (col.type === "multiselect") { return h("span.nb-vals", value.map(function (v) { return choiceTag(col, v); })); }
        if (col.type === "person") { return personTag(value); }
        if (col.type === "date") { return h("span", XN.i18n.date(value)); }
        if (col.type === "url") {
            const link = nb.kit.link(value);
            if (inner !== null) { Array.prototype.slice.call(link.querySelectorAll("a, button, [tabindex]")).forEach(function (el) { el.setAttribute("tabindex", String(inner)); }); }
            return link;
        }
        if (col.type === "relation") {
            return h("span.nb-vals", value.map(function (id) {
                return h("a.nb-ref", { href: XN.router.href("notebook.wiki", id), tabindex: inner === null ? null : String(inner), onclick: function (ev) { ev.stopPropagation(); } }, XN.icon("wiki"), nb.valueLabel(col, id));
            }));
        }
        if (col.type === "file") {
            return h("span.nb-vals", value.map(function (id) {
                const m = nb.media(id);
                return h("button.nb-ref", { type: "button", tabindex: inner === null ? null : String(inner), onclick: function (ev) { ev.stopPropagation(); if (m) { XN.viewers.open(m); } } }, XN.icon(m ? XN.viewers.icon(m.type) : "alert"), nb.valueLabel(col, id));
            }));
        }
        return h("span", String(value));
    };

    /* follow what a value points at (Ctrl+Enter); false when there is nothing to follow */
    tcell.follow = function (ctx, col, value) {
        if (tbl.isEmpty(value)) { return false; }
        if (col.type === "url") { ui.toast(t("ui.external_blocked", { url: value })); return true; }
        if (col.type === "relation") { ctx.go(XN.router.href("notebook.wiki", value[0])); return true; }
        if (col.type === "file") { const m = nb.media(value[0]); if (m) { XN.viewers.open(m); } return !!m; }
        return false;
    };

    function addOption(col, text) {
        const value = text.trim();
        if (!value) { return ""; }
        col.options = col.options || tcell.choices(col).map(function (c) { return c.value; });
        if (col.options.indexOf(value) < 0) { col.options.push(value); }
        return value;
    }

    /* the picker of a choice column beside its cell: one value (select, person) or several (the lists). done(changed) */
    tcell.choose = function (anchor, col, row, done) {
        const multi = tbl.isList(col);
        const current = function () { const v = row.cells[col.id]; return multi ? (v || []) : v; };
        const list = h("div.nb-picklist", { role: multi ? "group" : "radiogroup", "aria-label": pick(col.name) });
        let changed = false;
        let api = null;
        function set(value) {
            if (multi) {
                const cur = current().slice();
                const at = cur.indexOf(value);
                if (at < 0) { cur.push(value); } else { cur.splice(at, 1); }
                row.cells[col.id] = cur;
            } else { row.cells[col.id] = value; }
            changed = true;
        }
        function draw(focus) {
            XN.clear(list);
            tcell.choices(col).forEach(function (c) {
                const on = multi ? current().indexOf(c.value) >= 0 : current() === c.value;
                const item = h("button.nb-pick", { type: "button", role: multi ? "checkbox" : "radio", "aria-checked": String(on), "data-value": c.value,
                    onclick: function () { set(c.value); if (multi) { draw(c.value); } else { api.close(); } } },
                    h("span.nb-pickmark" + (on ? ".on" : ""), { "aria-hidden": "true" }, on ? XN.icon("check") : null), col.type === "select" || col.type === "multiselect" ? choiceTag(col, c.value) : h("span", c.label));
                list.appendChild(item);
                if (focus === c.value) { item.focus(); }
            });
        }
        list.addEventListener("keydown", function (ev) {
            const items = Array.prototype.slice.call(list.querySelectorAll(".nb-pick"));
            const at = items.indexOf(document.activeElement);
            const to = ev.key === "ArrowDown" ? at + 1 : ev.key === "ArrowUp" ? at - 1 : ev.key === "Home" ? 0 : ev.key === "End" ? items.length - 1 : null;
            if (to === null || !items.length) { return; }
            ev.preventDefault();
            items[(to + items.length) % items.length].focus();
        });
        const extra = [];
        if (col.type === "select" || col.type === "multiselect" || col.type === "person") {
            const input = h("input.nb-newopt", { type: "text", placeholder: t("nb.table.new_option"), "aria-label": t("nb.table.new_option") });
            input.addEventListener("keydown", function (ev) {
                if (ev.key !== "Enter") { return; }
                ev.preventDefault();
                const value = addOption(col, input.value);
                if (!value) { return; }
                input.value = "";
                if (!multi || current().indexOf(value) < 0) { set(value); }
                if (multi) { draw(value); } else { api.close(); }
            });
            extra.push(input);
        }
        draw();
        const actions = [{ label: t("nb.table.clear_value"), onClick: function () { row.cells[col.id] = tbl.emptyValue(col); changed = true; } }];
        if (multi) { actions.push({ label: t("nb.table.done"), icon: "check", primary: true, onClick: function () { return true; } }); }
        api = nb.kit.popover(anchor, { title: t("nb.table.choose", { name: pick(col.name) }), width: 280, body: h("div.stack", list, extra), actions: actions,
            onClose: function () { setTimeout(function () { done(changed); }, 0); } });
        const on = list.querySelector("[aria-checked=\"true\"]") || list.querySelector(".nb-pick");
        if (on) { on.focus(); }
        return api;
    };

    /* the form control of a column in the row drawer; onChange() after each edit */
    tcell.control = function (col, row, onChange) {
        const value = row.cells[col.id];
        const set = function (v) { row.cells[col.id] = v; onChange(); };
        const label = pick(col.name);
        if (col.type === "checkbox") {
            const box = h("input", { type: "checkbox", checked: !!value, "aria-label": label });
            box.addEventListener("change", function () { set(box.checked); });
            return box;
        }
        if (col.type === "rating") {
            const holder = h("div");
            const draw = function (focus) {
                XN.clear(holder);
                holder.appendChild(nb.kit.rating(row.cells[col.id], label, function (n) { set(n); draw(n || 1); }, "dr:" + col.id));
                if (focus) { nb.kit.focusKey("dr:" + col.id + ":" + focus); }
            };
            draw();
            return holder;
        }
        if (col.type === "select" || col.type === "person") {
            const select = h("select", { "aria-label": label }, h("option", { value: "" }, "-"), tcell.choices(col).map(function (c) { return h("option", { value: c.value, selected: c.value === value }, c.label); }));
            select.addEventListener("change", function () { set(select.value); });
            return select;
        }
        if (tbl.isList(col)) {
            return h("div.nb-picklist.compact", { role: "group", "aria-label": label }, tcell.choices(col).map(function (c) {
                const box = h("input", { type: "checkbox", checked: (value || []).indexOf(c.value) >= 0 });
                box.addEventListener("change", function () {
                    const cur = (row.cells[col.id] || []).filter(function (v) { return v !== c.value; });
                    if (box.checked) { cur.push(c.value); }
                    set(cur);
                });
                return h("label.nb-pick", box, h("span", c.label));
            }));
        }
        const input = h("input", { type: col.type === "number" ? "number" : col.type === "date" ? "date" : col.type === "url" ? "url" : "text", value: tbl.isEmpty(value) ? "" : value, "aria-label": label });
        input.addEventListener("change", function () {
            const parsed = tbl.parse(col, input.value);
            if (parsed === undefined) { ui.toast(t("nb.table.invalid")); return; }
            set(parsed);
        });
        return input;
    };
})();
