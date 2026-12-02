/* xnote POC - application screens: the base list (picker, launch) and the keyboard of the choice tiles.
   app.baseList: a listbox of fixed-height rows. One tab stop; a click selects, a double-click or Enter opens; arrows,
   Home / End, PageUp / PageDown move, letters jump to a name (type-ahead), Delete asks to remove from the list.
   app.radios: a radiogroup with one tab stop and the arrows. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const TYPE_PAUSE = 700;

    /* the bases of an install still listed: not destroyed, not removed from the list */
    app.listedBases = function (inst) {
        return inst.bases.filter(function (b) { return !app.session.destroyed[b.id] && !app.session.removed[b.id]; });
    };

    /* ---------- one base as a row item, and the actions shared by the two lists ---------- */
    app.basePath = function (base, inst) { return (inst ? inst.path.replace(/\/+$/, "") : "") + "/" + base.folder; };
    app.baseItem = function (base, label, inst) {
        const enc = app.isEncrypted(base);
        const used = app.session.failures[base.id] !== undefined ? app.session.failures[base.id] : base.failures || 0;
        return {
            id: base.id, base: base, inst: inst, label: label, encrypted: enc,
            icon: enc ? "lock" : app.modeIcon(base.mode),
            mark: enc ? app.clearMark(base) : null,
            path: app.basePath(base, inst),
            appName: enc ? XN.ui.dot("warn", XN.t("app.picker.locked")) : XN.ui.dot("ok", app.modeName(base.mode)),
            tags: [XN.ui.levelBadge(base.level),
                enc ? h("span.tag.bl-flag", XN.icon("lock"), XN.t("app.bl.encrypted")) : null,
                base.synced ? h("span.tag.bl-flag", XN.icon("refresh"), XN.t("app.bl.synced")) : null,
                enc && used > 0 ? h("span.tag.warn.bl-flag", { title: XN.t("app.picker.fails", { used: used, max: app.settingsOf(base).prot.maxFailures }), "aria-label": XN.t("app.picker.fails", { used: used, max: app.settingsOf(base).prot.maxFailures }) }, XN.icon("alert"), used + "/" + app.settingsOf(base).prot.maxFailures) : null],
            size: base.size,
            opened: XN.i18n.date(base.opened, "short"),
        };
    };
    /* what a search of the list reads: never the hidden name of a locked base */
    app.baseFields = [
        { key: "title", get: function (item) { return item.label; } },
        { key: "tags", get: function (item) { return [item.encrypted ? XN.t("app.picker.locked") : app.modeName(item.base.mode), XN.t("level." + item.base.level)]; } },
        { key: "meta", get: function (item) { return item.path; } },
    ];
    app.openReadOnly = function (base) {
        function done(b) {
            app.openBase(b);
            app.session.readOnly = b.id;
            XN.ui.toast(XN.t("app.bl.readonly_done", { name: app.label(b) }), "warn");
        }
        if (app.isEncrypted(base)) { app.askPassphrase(base, { onOpen: done }); } else { done(base); }
    };
    app.revealBase = function (base, inst) {
        const path = app.basePath(base, inst);
        XN.ui.modal({ title: XN.t("app.bl.reveal"), width: 520,
            body: h("div.stack-l", h("p.muted", XN.t("app.bl.reveal_text")), h("div.cluster", h("code", path), XN.ui.copyButton(path, XN.t("app.picker.path")))),
            actions: [{ label: XN.t("ui.close"), primary: true }] });
    };

    /* the name with the matched characters marked (XN.search when there) */
    function named(label, query) {
        const ranges = query && XN.search.ranges ? XN.search.ranges(query, label) : [];
        return ranges.length ? XN.search.markNodes(label, ranges) : label;
    }

    /* app.baseList({label, groups: [{id, title, items}], selected, compact, query, onSelect(item), onOpen(item), onRemove(item)})
       item: {id, label, icon, mark, path, appName (node), tags: [nodes], size, opened}
       Returns the node; node.select(id, focus), node.focusList(), node.selected() */
    app.baseList = function (o) {
        const groups = o.groups.filter(function (g) { return g.items.length; });
        const items = [];
        groups.forEach(function (g) { g.items.forEach(function (it) { items.push(it); }); });
        const rows = [];
        const labels = items.map(function (it) { return it.label; });
        let at = items.findIndex(function (it) { return it.id === o.selected; });
        let typed = "";
        let typedAt = 0;

        function row(it) {
            const i = rows.length;
            const el = h("div.bl-row", { role: "option", "data-id": it.id, "aria-selected": "false", tabindex: "-1" },
                h("span.bl-ico", XN.icon(it.icon)),
                h("span.bl-main",
                    h("span.bl-name", h("b", named(it.label, o.query)), it.mark || null),
                    h("span.bl-path", { title: it.path }, it.path)),
                o.compact ? null : h("span.bl-app", it.appName || null),
                h("span.bl-tags", it.tags || null),
                o.compact ? null : h("span.bl-size", it.size),
                h("span.bl-date", it.opened));
            el.addEventListener("click", function () { choose(i, true); });
            el.addEventListener("dblclick", function () { choose(i, true); if (o.onOpen) { o.onOpen(it); } });
            rows.push(el);
            return el;
        }
        function paint() {
            rows.forEach(function (el, i) {
                const on = i === at;
                el.classList.toggle("on", on);
                el.setAttribute("aria-selected", on ? "true" : "false");
                el.setAttribute("tabindex", on || (at < 0 && i === 0) ? "0" : "-1");
            });
        }
        function choose(i, focus) {
            if (i < 0 || i >= items.length) { return; }
            const changed = i !== at;
            at = i;
            paint();
            if (focus) { rows[i].focus(); if (rows[i].scrollIntoView) { rows[i].scrollIntoView({ block: "nearest" }); } }
            if (changed && o.onSelect) { o.onSelect(items[i]); }
        }
        function typeAhead(key) {
            const now = Date.now();
            typed = now - typedAt > TYPE_PAUSE ? key : typed + key;
            typedAt = now;
            choose(app.typeAhead(labels, at, typed), true);
        }
        function onKey(ev) {
            const move = app.listMove(ev.key, at, items.length);
            if (ev.ctrlKey || ev.metaKey || ev.altKey) { return; }
            if (move >= 0) { choose(move, true); }
            else if (ev.key === "Enter") { if (at < 0) { choose(0, true); } if (at >= 0 && o.onOpen) { o.onOpen(items[at]); } }
            else if (ev.key === " ") { choose(at < 0 ? 0 : at, true); }
            else if (ev.key === "Delete" && o.onRemove && at >= 0) { o.onRemove(items[at]); }
            else if (ev.key.length === 1 && ev.key !== "/" && ev.key !== "?") { typeAhead(ev.key); }
            else { return; }
            ev.preventDefault();
            ev.stopPropagation();
        }

        const node = h("div.bl" + (o.compact ? ".compact" : ""), { role: "listbox", "aria-label": o.label, onkeydown: onKey },
            groups.map(function (g) {
                return h("div.bl-group", { role: "group", "aria-label": g.title || o.label },
                    g.title ? h("div.bl-head", { "aria-hidden": "true" }, h("span", g.title), h("span.tag", String(g.items.length))) : null,
                    g.items.map(row));
            }));
        paint();
        node.select = function (id, focus) { choose(items.findIndex(function (it) { return it.id === id; }), focus); };
        node.focusList = function () { const i = at < 0 ? 0 : at; if (rows[i]) { choose(i, true); } };
        node.selected = function () { return at < 0 ? null : items[at].id; };
        return node;
    };

    /* app.radios(label, tiles, {cls}) : the tiles (app.optTile) as one radiogroup, one tab stop, arrows / Home / End select */
    app.radios = function (label, tiles, o) {
        const list = tiles.filter(Boolean);
        const enabled = function () { return list.filter(function (t) { return !t.disabled && !t.hasAttribute("disabled"); }); };
        const checked = list.filter(function (t) { return t.getAttribute("aria-checked") === "true"; })[0];
        const stop = checked && !checked.disabled ? checked : enabled()[0];
        list.forEach(function (t) { t.setAttribute("tabindex", t === stop ? "0" : "-1"); });
        return h("div." + ((o && o.cls) || "app-opts"), { role: "radiogroup", "aria-label": label, onkeydown: function (ev) {
            const on = enabled();
            const key = { ArrowLeft: "ArrowUp", ArrowRight: "ArrowDown" }[ev.key] || ev.key;
            const to = app.listMove(key, on.indexOf(ev.target), on.length, on.length);
            if (to < 0 || ev.ctrlKey || ev.metaKey || ev.altKey) { return; }
            ev.preventDefault();
            ev.stopPropagation();
            on[to].focus();
            on[to].click();
        } }, list);
    };

    /* a view redrawn by ctx.refresh() keeps the keyboard focus on the same control (found again by its mark) */
    app.keepFocus = function (redraw) {
        const mark = focusMark(document.activeElement);
        redraw();
        if (!mark) { return; }
        const all = document.querySelectorAll("button, a, input, select, [data-focus]");
        for (let i = 0; i < all.length; i += 1) {
            if (focusMark(all[i]) === mark && all[i].focus) { all[i].focus(); return; }
        }
    };
    function focusMark(el) {
        if (!el || !el.getAttribute) { return null; }
        const name = el.getAttribute("data-focus") || el.getAttribute("aria-label");
        return name || (el.tagName === "BUTTON" || el.tagName === "A" ? el.tagName + ":" + el.textContent : null);
    }
})();
