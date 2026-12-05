/* xnote POC - Notebook UI kit shared by the Notebook views: focus kept across redraws (data-fk), keyboard menus, popovers,
   rating stars, links and author field (the shared XN.ui.link / XN.ui.authorField), page bodies with embedded media
   and tables. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const t = XN.t;
    const kit = (nb.kit = {});

    /* ---------- Focus: give an element data-fk="key", redraw, and the focus comes back to it ---------- */
    kit.focusKey = function (key) {
        const all = document.querySelectorAll("[data-fk]");
        for (let i = 0; i < all.length; i += 1) {
            if (all[i].getAttribute("data-fk") === key) { all[i].focus(); return all[i]; }
        }
        return null;
    };
    kit.redraw = function (draw, key) {
        const active = document.activeElement;
        const fk = key || (active && active.getAttribute ? active.getAttribute("data-fk") : null);
        draw();
        if (fk) { kit.focusKey(fk); }
    };

    /* ---------- Menu with the keyboard: arrows, Home / End, Esc (back to the anchor) ---------- */
    kit.menu = function (anchor, items) {
        const menu = XN.ui.menu(anchor, items);
        if (menu.contains(document.activeElement)) { return menu; } // the shared menu already handles the keyboard
        const buttons = function () { return Array.prototype.slice.call(menu.querySelectorAll("button")); };
        menu.addEventListener("keydown", function (ev) {
            const list = buttons();
            const at = list.indexOf(document.activeElement);
            let to = null;
            if (ev.key === "ArrowDown") { to = (at + 1) % list.length; }
            else if (ev.key === "ArrowUp") { to = (at - 1 + list.length) % list.length; }
            else if (ev.key === "Home") { to = 0; }
            else if (ev.key === "End") { to = list.length - 1; }
            else if (ev.key === "Escape" || ev.key === "Tab") { ev.preventDefault(); ev.stopPropagation(); menu.remove(); anchor.focus(); return; }
            if (to === null) { return; }
            ev.preventDefault();
            ev.stopPropagation();
            list[to].focus();
        });
        const first = buttons()[0];
        if (first) { first.focus(); }
        return menu;
    };

    /* ---------- Search: the shared matcher (XN.search.rank), best first ---------- */
    kit.rank = function (query, items, getText, limit) {
        if (!String(query).trim()) { return items.slice(0, limit || items.length); }
        return XN.search.filter(items, query, { fields: [{ key: "title", get: getText }], limit: limit });
    };

    /* the text with the matches of a query in <mark> (for what ui.list / ui.table do not highlight themselves) */
    kit.mark = function (text, query) {
        const ranges = String(query || "").trim() ? XN.search.ranges(query, text) : [];
        return ranges.length ? XN.search.markNodes(text, ranges) : text;
    };

    /* ---------- Popover: a small dialog beside an element, a child of body; Esc or a click outside closes it ---------- */
    let current = null;
    kit.popover = function (anchor, opts) {
        if (current) { current.close(false); }
        const box = h("div.nb-pop", { role: "dialog", "aria-label": opts.title || "", style: { width: (opts.width || 340) + "px" } });
        const api = { el: box, close: close };
        function outside(ev) { if (!box.contains(ev.target)) { close(false); } }
        function close(restore) {
            if (!box.parentNode) { return; }
            box.remove();
            document.removeEventListener("mousedown", outside, true);
            current = null;
            if (opts.onClose) { opts.onClose(); }
            if (restore !== false && anchor && anchor.focus) { anchor.focus(); }
        }
        box.appendChild(h("div.nb-pop-head", h("h2", opts.title || ""), h("button.icon-btn", { type: "button", "aria-label": t("ui.close"), onclick: function () { close(); } }, XN.icon("close"))));
        box.appendChild(h("div.nb-pop-body", opts.body));
        if (opts.actions) {
            box.appendChild(h("div.nb-pop-foot", opts.actions.map(function (a) {
                return XN.ui.action(Object.assign({}, a, { sm: true, onClick: function () { if (a.onClick() === false) { return; } close(a.restore); } }));
            })));
        }
        box.addEventListener("keydown", function (ev) {
            if (ev.key === "Escape") { ev.preventDefault(); ev.stopPropagation(); close(); return; }
            if (ev.key !== "Tab") { return; }
            const list = Array.prototype.slice.call(box.querySelectorAll("button, input, select, textarea, a[href]")).filter(function (el) { return !el.disabled && !el.hidden; });
            if (!list.length) { return; }
            const at = list.indexOf(document.activeElement);
            if ((ev.shiftKey && at <= 0) || (!ev.shiftKey && at === list.length - 1)) { ev.preventDefault(); list[ev.shiftKey ? list.length - 1 : 0].focus(); }
        });
        document.body.appendChild(box);
        if (XN.ui.placeMenu && anchor && anchor.getBoundingClientRect) { XN.ui.placeMenu(box, anchor); }
        document.addEventListener("mousedown", outside, true);
        const first = box.querySelector(".nb-pop-body input, .nb-pop-body select, .nb-pop-body button") || box.querySelector(".nb-pop-foot button") || box.querySelector("button");
        if (first) { first.focus(); }
        current = api;
        return api;
    };
    kit.closePopover = function () { if (current) { current.close(false); } };
    XN.bus.on("route", kit.closePopover);

    /* ---------- Rating: five stars, filled when on; onSet(n) makes them buttons (the same value again clears) ---------- */
    kit.rating = function (value, label, onSet, fk) {
        const n = Number(value) || 0;
        const box = h("span.rating", { role: onSet ? "group" : "img", "aria-label": label + ": " + n + " / 5" });
        for (let i = 1; i <= 5; i += 1) {
            const cls = ".star" + (i <= n ? ".on" : "");
            box.appendChild(onSet ? h("button" + cls, { type: "button", "aria-label": i + " / 5", "aria-pressed": String(i === n), "data-fk": fk ? fk + ":" + i : null,
                onclick: (function (at) { return function (ev) { ev.stopPropagation(); onSet(n === at ? 0 : at); }; })(i) }, XN.icon("star")) : h("span" + cls, XN.icon("star")));
        }
        return box;
    };

    /* ---------- Links: the shared component (status, preview card, archive fallback) ---------- */
    kit.link = function (url, label) { return XN.ui.link(url, { label: label, quietOk: true }); };

    /* ---------- Author: the shared field; the default name comes from the settings ---------- */
    kit.defaultAuthor = function () { return XN.author.get(); };
    kit.authorField = function (value, onChange) {
        return XN.ui.authorField({ value: value, label: t("nb.wiki.author"), help: t("nb.wiki.author_help"), names: nb.data().people || [], onChange: onChange });
    };
    XN.author.addSource(function () { return ((XN.store.data("notebook") || {}).people || []).slice(); });
    /* author names as chips; a person with a page links to it */
    kit.authors = function (names) {
        return h("span.cluster", (names || []).map(function (name) {
            const page = nb.pageByTarget(name);
            const avatar = h("i.nb-avatar", { "aria-hidden": "true" }, name.split(/\s+/).map(function (w) { return w.charAt(0); }).slice(0, 2).join(""));
            return page ? h("a.nb-author", { href: XN.router.href("notebook.wiki", page.id) }, avatar, name) : h("span.nb-author", avatar, name);
        }));
    };

    /* the name of a content language */
    nb.langName = function (lang) { return XN.content.name(lang); };

    /* ---------- Page bodies: Markdown + embedded media (viewers) and tables ---------- */
    function tableEmbed(table) {
        const cols = table.columns.slice(0, 4);
        const labelOf = nb.valueLabel;
        const body = h("tbody");
        /* the first rows come from the server (GET /tables/{t}/rows): the preview fills in when they arrive */
        nb.rowsApi.query(table, null, { limit: 6, cols: cols.map(function (c) { return c.id; }) }).then(function (res) {
            res.rows.forEach(function (r) { body.appendChild(h("tr", cols.map(function (c) { return h("td", nb.tbl.display(c, r.cells[c.id], labelOf) || "-"); }))); });
        }, function () { /* the table is not readable now: the header alone */ });
        return h("div.table-wrap", h("table.tbl", h("thead", h("tr", cols.map(function (c) { return h("th", { scope: "col" }, XN.i18n.pick(c.name)); }))), body));
    }
    /* the figure of an embed: light = thumbnails only (live preview of the editor) */
    kit.embed = function (id, caption, light) {
        const isTable = id.indexOf("table-") === 0;
        const table = isTable ? nb.table(id.slice(6)) : null;
        const media = isTable ? null : nb.media(id);
        if (!table && !media) { return h("figure.nb-embed.is-missing", XN.icon("alert"), h("figcaption", t("nb.wiki.embed_missing", { id: id }))); }
        const title = table ? XN.i18n.pick(table.name) : media.title;
        const icon = table ? "table" : XN.viewers.icon(media.type);
        const open = table ? h("a.btn.ghost.sm", { href: XN.router.href("notebook.tables", table.id) }, XN.icon("external"), h("span", t("nb.wiki.embed_open")))
            : h("button.btn.ghost.sm", { type: "button", onclick: function () { XN.viewers.open(media); } }, XN.icon("fullscreen"), h("span", t("nb.wiki.embed_open")));
        let body;
        if (table) { body = tableEmbed(table); }
        else {
            try { body = light ? XN.viewers.thumb(media) : XN.viewers.frame(media); }
            catch (e) { body = h("div.thumb", XN.icon(icon, 44)); } // no preview: the icon
        }
        return h("figure.nb-embed.is-" + (table ? "table" : media.type),
            h("div.nb-embed-head", XN.icon(icon), h("span.nb-embed-title", title), open),
            h("div.nb-embed-body", body),
            caption ? h("figcaption", caption) : null);
    };
    /* render a page body into `node`; opts {headings, idPrefix, light} */
    kit.body = function (node, source, opts) {
        const o = opts || {};
        XN.md.mount(node, source, { resolveLink: nb.resolve, headings: o.headings, idPrefix: o.idPrefix || "wk-" });
        Array.prototype.slice.call(node.querySelectorAll("figure.md-media")).forEach(function (fig) {
            const caption = fig.querySelector("figcaption");
            const embed = kit.embed(fig.getAttribute("data-media"), caption ? caption.textContent : "", o.light);
            const holder = fig.parentNode && fig.parentNode.tagName === "P" && fig.parentNode.childNodes.length === 1 ? fig.parentNode : fig;
            holder.parentNode.insertBefore(embed, holder);
            holder.parentNode.removeChild(holder);
        });
        return node;
    };
    /* the name of a relation / file value */
    nb.valueLabel = function (col, value) {
        if (col.type === "relation") { const p = nb.page(value); return p ? p.title : value; }
        if (col.type === "file") { const m = nb.media(value); return m ? m.title + (m.ext ? "." + m.ext : "") : value; }
        return value;
    };
})();
