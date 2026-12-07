/* xnote POC - the search engine in the widgets (wraps XN.ui.searchField / list / table of 06a-ui-layout.js, same signatures).
   searchField: an nvim-like completion popup under the field (Up / Down or Ctrl+P / Ctrl+N move, PageUp / PageDown jump, Tab or Enter
   accept, Esc closes; match highlighted, kind icon, source on the right, count). The popup is a child of <body>: never clipped.
     ui.searchField({... , items: [string | {label, value, sub, icon, source, keywords}] | () => items, source, onPick(item), complete: false})
     Without items the candidates are the rows of the list / table the field filters.
     ui.completion(input, opts) puts the same popup on any other text input.
     opts.server: {field, kinds, prop, table, mode}: on a base served by the API (XN.searchApi.base(mode)), the words, titles, tags or
     filter values of GET /b/{b}/complete join the candidates (debounced; the last word of the field is completed).
   list / table: {filter: "text"} filters and ranks with XN.search (a sorted table keeps its order) and highlights; {query: "text"}
   (rows already filtered by the view) only highlights. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const PAGE = 8;
    const LIMIT = 40;
    let current = null; // the open popup: {close()}

    /* ---------- Candidates ---------- */
    function asItem(v) { return typeof v === "string" ? { label: v } : v; }
    function textOf(node) { return node ? node.textContent.replace(/\s+/g, " ").trim() : ""; }
    /* the title alone out of a cell that also holds tags or badges: the first run of text (matched characters in <mark> are part of it) */
    function titleOf(node) {
        if (!node) { return ""; }
        const kids = Array.prototype.slice.call(node.childNodes);
        function inline(c) { return c.nodeType === 3 || String(c.tagName).toLowerCase() === "mark"; }
        if (kids.some(function (c) { return inline(c) && c.textContent.trim(); })) {
            const from = kids.findIndex(function (c) { return inline(c) && c.textContent.trim(); });
            let to = from;
            while (to < kids.length && inline(kids[to])) { to += 1; }
            return kids.slice(from, to).map(function (c) { return c.textContent; }).join("").replace(/\s+/g, " ").trim();
        }
        for (let i = 0; i < kids.length; i += 1) {
            const found = kids[i].nodeType === 1 && String(kids[i].tagName).toLowerCase() !== "svg" ? titleOf(kids[i]) : "";
            if (found) { return found; }
        }
        return "";
    }
    /* the rows of the nearest block that holds a list or a table: the items the field filters */
    function rowsAround(input) {
        for (let n = input.parentNode; n && n.querySelectorAll; n = n.parentNode) {
            const out = [];
            n.querySelectorAll("[data-search-label]").forEach(function (el) { out.push({ label: el.getAttribute("data-search-label") }); });
            n.querySelectorAll(".list .row").forEach(function (row) {
                const title = row.querySelector(".title");
                if (row.getAttribute("data-search-label")) { return; }
                out.push({ label: titleOf(title), sub: textOf(row.querySelector(".sub")), icon: row.querySelector("svg") });
            });
            n.querySelectorAll(".dt tbody tr").forEach(function (tr) {
                if (/(^| )grp( |$)/.test(tr.className || "") || tr.getAttribute("data-search-label")) { return; }
                const cells = Array.prototype.filter.call(tr.querySelectorAll("td"), textOf);
                if (cells.length) { out.push({ label: tr.getAttribute("data-label") || titleOf(cells[0]), sub: textOf(cells[1]), icon: cells[0].querySelector("svg") }); }
            });
            if (out.length) { return out.filter(function (x) { return x.label; }); }
            if (/(^| )(content-inner|modal|drawer)( |$)/.test(n.className || "")) { break; }
        }
        return [];
    }
    function defaultSource() {
        const view = XN.router && XN.router.current ? XN.views.get(XN.router.current.viewId) : null;
        return view && view.titleKey ? XN.t(view.titleKey) : "";
    }

    function completion(input, opts) {
        opts = opts || {};
        const id = XN.util.uid("xs");
        const seen = new Map(); // candidates read from the screen: kept when the view filters its rows
        let pop = null;
        let rows = [];
        let found = 0;
        let total = 0;
        let sel = 0;
        let silent = false; // the value was just accepted: do not open again for it
        let served = []; // candidates of the server for the current value
        let timer = null;

        function own() {
            if (opts.items) { return (typeof opts.items === "function" ? opts.items(input.value) : opts.items).map(asItem); }
            rowsAround(input).forEach(function (it) { const key = it.label + "\n" + (it.sub || ""); if (!seen.has(key)) { seen.set(key, it); } });
            return Array.from(seen.values());
        }
        function candidates() {
            const list = own();
            const labels = new Set(list.map(function (it) { return XN.search.normalize(it.label); }));
            return list.concat(served.filter(function (it) { return !labels.has(XN.search.normalize(it.label)); }));
        }
        /* GET /b/{b}/complete for the value; the popup opens again with them when the value did not change meanwhile */
        function ask() {
            const base = opts.server ? XN.searchApi.base(opts.server.mode || XN.state.get("mode")) : "";
            const value = input.value;
            if (!base || !value.trim()) { served = []; return; }
            if (timer) { clearTimeout(timer); }
            timer = setTimeout(function () {
                timer = null;
                const field = opts.server.field || "word";
                XN.searchApi.complete(base, value, { field: field, kinds: opts.server.kinds, prop: opts.server.prop, table: opts.server.table, limit: 10 }).then(function (items) {
                    if (input.value !== value) { return; }
                    const head = field === "word" ? value.replace(/\S*$/, "") : "";
                    served = items.map(function (it) { return { label: head + it.text, icon: field === "title" ? XN.searchApi.icon(it.kind) : field === "tag" ? "tag" : "search", source: it.count !== null && it.count !== undefined ? String(it.count) : "" }; });
                    if (document.activeElement === input) { open(); }
                }, function () { served = []; });
            }, 100);
        }
        function close() {
            if (!pop) { return; }
            pop.remove();
            pop = null;
            if (current && current.input === input) { current = null; }
            input.setAttribute("aria-expanded", "false");
            input.removeAttribute("aria-activedescendant");
        }
        function accept(i) {
            const hit = rows[i];
            if (!hit) { return; }
            const item = hit.item;
            close();
            if (opts.onPick) { opts.onPick(item); return; }
            silent = true;
            input.value = item.value !== undefined ? item.value : item.label;
            input.dispatchEvent(new Event("input", { bubbles: true }));
            silent = false;
        }
        function mark(i) {
            sel = Math.max(0, Math.min(rows.length - 1, i));
            if (!pop) { return; }
            pop.querySelectorAll(".xs-item").forEach(function (el, k) {
                el.classList.toggle("kb-active", k === sel);
                el.setAttribute("aria-selected", k === sel ? "true" : "false");
                if (k === sel && el.scrollIntoView) { el.scrollIntoView({ block: "nearest" }); }
            });
            input.setAttribute("aria-activedescendant", id + "-" + sel);
            const count = pop.querySelector(".xs-count");
            if (count) { count.textContent = XN.t("search.count", { i: sel + 1, n: found, total: total }); }
        }
        function row(hit, i) {
            const it = hit.item;
            const icon = it.icon && it.icon.cloneNode ? it.icon.cloneNode(true) : XN.icon(typeof it.icon === "string" ? it.icon : "text");
            const source = it.source || opts.source || defaultSource();
            return h("div.xs-item", { id: id + "-" + i, role: "option", "aria-selected": "false",
                onclick: function () { accept(i); }, onmousemove: function () { if (sel !== i) { mark(i); } } },
                icon,
                h("span.xs-text", h("span.xs-label", XN.search.markNodes(it.label, hit.ranges.label)), it.sub ? h("span.xs-sub", XN.search.markNodes(it.sub, hit.ranges.sub)) : null),
                source ? h("span.xs-source", source) : null);
        }
        function open() {
            const query = input.value.trim();
            if (!query || input.isConnected === false) { close(); return; }
            const all = candidates();
            total = all.length;
            const ranked = XN.search.rank(all, query, { fields: [{ key: "label" }, { key: "keywords", weight: 0.85 }, { key: "sub", weight: 0.7 }] });
            found = ranked.length;
            rows = ranked.slice(0, LIMIT);
            /* nothing to complete: no match, or the only match is what is already typed */
            if (!rows.length || (rows.length === 1 && XN.search.normalize(rows[0].item.label) === XN.search.normalize(query))) { close(); return; }
            if (current && current.input !== input) { current.close(); }
            if (!pop) {
                pop = h("div.xs-pop", { id: id, role: "listbox", "aria-label": XN.t("search.completions"), onmousedown: function (ev) { ev.preventDefault(); } });
                document.body.appendChild(pop);
                current = { input: input, close: close };
            }
            XN.clear(pop);
            pop.style.width = Math.max(300, input.offsetWidth || 0) + "px";
            const list = h("div.xs-list", rows.map(row));
            pop.appendChild(list);
            pop.appendChild(h("div.xs-foot", h("span.xs-count", { "aria-live": "polite" }), h("span", h("kbd", "Tab"), " ", XN.t("search.hint.accept"))));
            input.setAttribute("aria-expanded", "true");
            mark(0);
            /* placeMenu allows the whole window: the popup keeps its own height limit on top of it */
            if (window.innerHeight && ui.placeMenu) { pop.style.maxHeight = ""; ui.placeMenu(pop, input); pop.style.maxHeight = "min(340px, " + pop.style.maxHeight + ")"; }
        }

        input.setAttribute("role", "combobox");
        input.setAttribute("aria-autocomplete", "list");
        input.setAttribute("aria-expanded", "false");
        input.setAttribute("autocomplete", "off");
        input.addEventListener("focus", function () { if (!opts.items) { candidates(); } });
        input.addEventListener("input", function () { if (silent) { return; } sel = 0; open(); ask(); });
        input.addEventListener("blur", close);
        input.addEventListener("keydown", function (ev) {
            const ctrl = ev.ctrlKey && !ev.altKey && !ev.metaKey;
            const down = ev.key === "ArrowDown" || (ctrl && (ev.key === "n" || ev.key === "N"));
            const up = ev.key === "ArrowUp" || (ctrl && (ev.key === "p" || ev.key === "P"));
            if (!pop) {
                if (down) { ev.preventDefault(); open(); }
                return;
            }
            if (down || up) { mark((sel + (down ? 1 : rows.length - 1)) % rows.length); }
            else if (ev.key === "PageDown") { mark(sel + PAGE); }
            else if (ev.key === "PageUp") { mark(sel - PAGE); }
            else if ((ev.key === "Tab" && !ev.shiftKey) || ev.key === "Enter") { accept(sel); }
            else if (ev.key === "Escape") { close(); }
            else { return; }
            ev.preventDefault();
            ev.stopPropagation();
        });
        return { open: open, close: close };
    }
    ui.completion = completion;

    /* Esc closes the popup first, before the drawer / modal behind it hears it (this listener is registered at load, so it runs first) */
    document.addEventListener("keydown", function (ev) {
        if (ev.key === "Escape" && current) {
            current.close();
            ev.preventDefault();
            ev.stopImmediatePropagation();
        }
    }, true);
    XN.bus.on("route", function () { if (current) { current.close(); } });
    if (window.addEventListener) { window.addEventListener("resize", function () { if (current) { current.close(); } }); }

    const baseSearchField = ui.searchField;
    ui.searchField = function (opts) {
        const node = baseSearchField(opts);
        if (opts.complete !== false) {
            const input = node.querySelector("input");
            completion(input, opts);
            const clear = node.querySelector(".sf-clear");
            if (clear) { clear.addEventListener("click", function () { if (current && current.input === input) { current.close(); } }); }
        }
        return node;
    };

    /* ---------- list / table ---------- */
    function marked(text, query) {
        if (typeof text !== "string" || !query) { return text; }
        const ranges = XN.search.ranges(query, text);
        return ranges.length ? XN.search.markNodes(text, ranges) : text;
    }
    const baseList = ui.list;
    ui.list = function (items, opts) {
        opts = opts || {};
        const query = String(opts.filter || opts.query || "").trim();
        if (!query) { return baseList(items, opts); }
        let rows = items;
        if (opts.filter) {
            rows = XN.search.filter(items, query, { fields: [{ key: "title" }, { key: "keywords", weight: 0.85 }, { key: "sub", weight: 0.8 }, { key: "meta" }, { key: "badge" }] });
        }
        return baseList(rows.map(function (it) { return Object.assign({}, it, { title: marked(it.title, query), sub: marked(it.sub, query) }); }), Object.assign({}, opts, { query: query }));
    };

    const baseTable = ui.table;
    ui.table = function (opts) {
        const query = String(opts.filter || opts.query || "").trim();
        if (!query) { return baseTable(opts); }
        const next = Object.assign({}, opts, { query: query });
        if (opts.filter) {
            const fields = opts.searchFields || opts.cols.map(function (c, i) {
                return { key: c.key, weight: i === 0 ? 1 : 0.8, get: function (row) { const v = c.sortValue ? c.sortValue(row) : row[c.key]; return typeof v === "number" ? String(v) : v; } };
            });
            const run = function (rows) { return XN.search.filter(rows, query, { fields: fields, keepOrder: !!opts.sort }); };
            if (opts.groups) { next.groups = opts.groups.map(function (g) { return Object.assign({}, g, { rows: run(g.rows), count: undefined }); }); }
            else { next.rows = run(opts.rows); }
        }
        next.cols = opts.cols.map(function (c) {
            return c.render ? c : Object.assign({}, c, { render: function (row) { const v = row[c.key]; return typeof v === "string" ? marked(v, query) : v; } });
        });
        return baseTable(next);
    };
})();
