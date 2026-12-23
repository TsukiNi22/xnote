/* xnote POC - Notebook > Wiki: page tree by section (collapsible, with counts), index table, reading view (breadcrumbs, page
   header, languages, readable column, table of contents, backlinks). The editor is 02a-wiki-editor.js.
   Routes: #/notebook/wiki, /wiki/<id>, /wiki/<id>/at/<heading>, /wiki/<id>/edit, /wiki/new/<title> (from a missing link).
   View id: notebook.wiki */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;
    const lib = nb.wikiLib;

    function closed() { return XN.state.get("nbWikiClosed") || []; }
    function setClosed(list) { XN.state.set({ nbWikiClosed: list }); }

    /* ---------- Page tree (role tree): Up / Down move, Right opens, Left closes or goes to the section ---------- */
    function tree(ctx, current) {
        const st = ctx.local;
        const box = h("div.nb-tree", { "data-scroll-key": "nb-tree", role: "tree", "aria-label": t("nb.wiki.tree") });
        const count = h("span.muted.xs", { "aria-live": "polite" });

        function items() { return Array.prototype.slice.call(box.querySelectorAll("[role=treeitem]")); }
        function roving(item) { items().forEach(function (el) { el.setAttribute("tabindex", el === item ? "0" : "-1"); }); }
        function focus(item) { if (item) { roving(item); item.focus(); } }
        function toggle(section, open) {
            const list = closed().filter(function (x) { return x !== section; });
            if (!open) { list.push(section); }
            setClosed(list);
            draw();
            nb.kit.focusKey("sec:" + section);
        }
        function draw() {
            XN.clear(box);
            const query = String(st.treeQuery || "").trim();
            const pages = XN.searchApi.rank({ id: "nb.wiki", kinds: "pages", q: query, list: ctx.data.pages, idOf: function (p) { return p.id; },
                local: function () { return query ? nb.kit.rank(query, ctx.data.pages, function (p) { return p.title + " " + p.tags.join(" "); }) : ctx.data.pages; },
                redraw: function () { if (String(st.treeQuery || "").trim() === query && box.isConnected !== false) { draw(); } } });
            count.textContent = t("ui.of_total", { n: pages.length, total: ctx.data.pages.length });
            if (!pages.length) { box.appendChild(ui.state({ kind: "noresults", query: query, onClear: function () { st.treeQuery = ""; ctx.refresh(); } })); return; }
            lib.tree(pages, ctx.data.sections).forEach(function (section) {
                const open = !!query || closed().indexOf(section.folder) < 0 || !!(current && current.folder === section.folder && !st.touched);
                box.appendChild(h("button.nb-tree-sec", { type: "button", role: "treeitem", "aria-expanded": String(open), "aria-level": "1", "data-fk": "sec:" + section.folder, "data-section": section.folder,
                    onclick: function () { st.touched = true; toggle(section.folder, !open); } },
                    XN.icon(open ? "down" : "right"), h("span.nb-tree-name", section.folder), h("span.nb-tree-count", { "aria-label": t("nb.wiki.section_count", { n: section.count }) }, String(section.count))));
                if (!open) { return; }
                box.appendChild(h("div", { role: "group" }, section.pages.map(function (p) {
                    const on = current && current.id === p.id;
                    return h("a.nb-tree-page" + (on ? ".on" : ""), { role: "treeitem", "aria-level": "2", "aria-current": on ? "page" : null, "data-section": section.folder, "data-fk": "page:" + p.id, href: XN.router.href("notebook.wiki", p.id) },
                        XN.icon(p.pinned ? "star" : "wiki"), h("span.nb-tree-name", p.title));
                })));
            });
            const list = items();
            roving(list.filter(function (el) { return el.getAttribute("aria-current") === "page"; })[0] || list[0]);
        }
        box.addEventListener("keydown", function (ev) {
            const list = items();
            const at = list.indexOf(document.activeElement);
            if (at < 0) { return; }
            const item = list[at];
            const isSection = item.hasAttribute("aria-expanded");
            const open = item.getAttribute("aria-expanded") === "true";
            let to = null;
            if (ev.key === "ArrowDown") { to = list[Math.min(list.length - 1, at + 1)]; }
            else if (ev.key === "ArrowUp") { to = list[Math.max(0, at - 1)]; }
            else if (ev.key === "Home") { to = list[0]; }
            else if (ev.key === "End") { to = list[list.length - 1]; }
            else if (ev.key === "ArrowRight") { if (isSection && !open) { ev.preventDefault(); st.touched = true; toggle(item.getAttribute("data-section"), true); return; } to = list[at + 1]; }
            else if (ev.key === "ArrowLeft") {
                if (isSection && open) { ev.preventDefault(); st.touched = true; toggle(item.getAttribute("data-section"), false); return; }
                to = list.filter(function (el) { return el.hasAttribute("aria-expanded") && el.getAttribute("data-section") === item.getAttribute("data-section"); })[0];
            } else if (ev.key === " " && !isSection) { ev.preventDefault(); item.click(); return; }
            else { return; }
            ev.preventDefault();
            focus(to);
        });
        const search = ui.searchField({ server: { field: "word", kinds: "pages", mode: "notebook" }, value: st.treeQuery || "", placeholder: t("nb.wiki.filter"), onInput: function (v) { st.treeQuery = v; draw(); } });
        const all = function (open) { st.touched = true; setClosed(open ? [] : lib.tree(ctx.data.pages, ctx.data.sections).map(function (s) { return s.folder; })); draw(); };
        draw();
        return h("nav.nb-wiki-tree", { "aria-label": t("nb.wiki.tree") },
            h("div.nb-tree-head", search,
                h("button.icon-btn.sq", { type: "button", title: t("nb.wiki.expand_all"), "aria-label": t("nb.wiki.expand_all"), onclick: function () { all(true); } }, XN.icon("down")),
                h("button.icon-btn.sq", { type: "button", title: t("nb.wiki.collapse_all"), "aria-label": t("nb.wiki.collapse_all"), onclick: function () { all(false); } }, XN.icon("up"))),
            h("a.nb-tree-all" + (current ? "" : ".on"), { href: XN.router.href("notebook.wiki"), "aria-current": current ? null : "page" }, XN.icon("list"), h("span.nb-tree-name", t("nb.wiki.all")), count),
            box);
    }

    function crumbs(ctx, page) {
        const sep = function () { return h("span.nb-crumb-sep", { "aria-hidden": "true" }, "/"); };
        return h("nav.nb-crumbs", { "aria-label": t("nb.wiki.crumbs") },
            h("a", { href: XN.router.href("notebook.wiki"), onclick: function () { ctx.local.folder = null; ctx.local.tag = null; } }, t("nb.nav.wiki")), sep(),
            h("a", { href: XN.router.href("notebook.wiki"), onclick: function () { ctx.local.folder = page.folder; ctx.local.tag = null; } }, page.folder), sep(),
            h("span", { "aria-current": "page" }, page.title));
    }

    /* language switch of a page: a missing translation is greyed and says so */
    nb.langTabs = function (page, current, onPick) {
        return h("div.nb-langs", { role: "group", "aria-label": t("nb.lang.label") }, lib.langs(page).map(function (lang) {
            const has = lib.translated(page, lang);
            return h("button.nb-lang" + (lang === current ? ".on" : "") + (has ? "" : ".missing"), { type: "button", "aria-pressed": String(lang === current), "data-fk": "lang:" + lang, onclick: function () { onPick(lang); } },
                h("span", nb.langName(lang)), has ? (lang === lib.sourceLang(page) ? h("span.nb-lang-mark", t("nb.lang.source")) : null) : h("span.nb-lang-mark", t("nb.lang.missing")));
        }));
    };

    function tagButtons(ctx, tags) {
        return h("span.cluster", tags.map(function (tag) {
            return h("a.nb-tag", { href: XN.router.href("notebook.wiki"), onclick: function () { ctx.local.tag = tag; ctx.local.folder = null; } }, "#" + tag);
        }));
    }

    function actions(ctx, page, back) {
        const copy = function () { XN.util.copyText("[[" + page.title + "]]"); ui.toast(t("ui.copied")); };
        const duplicate = function () {
            const title = t("nb.wiki.copy_of", { title: page.title });
            const dup = Object.assign({}, page, { id: nb.slugFor(title), title: title, tags: page.tags.slice(), authors: (page.authors || []).slice(), pinned: false, tr: undefined, created: XN.util.today(), updated: XN.util.today() });
            ctx.data.pages.unshift(dup);
            nb.touch();
            ui.toast(t("nb.wiki.duplicated"));
            ctx.go(XN.router.href("notebook.wiki", dup.id));
        };
        const remove = function () {
            ui.confirmDanger(t("nb.wiki.delete_title", { title: page.title }), t("nb.wiki.delete_text", { n: back.pages.length }), function () {
                ctx.data.pages.splice(ctx.data.pages.indexOf(page), 1);
                nb.touch(); ui.toast(t("nb.wiki.deleted")); ctx.go(XN.router.href("notebook.wiki"));
            }, t("nb.wiki.delete"));
        };
        return h("div.nb-page-actions",
            h("button.btn" + (page.pinned ? ".on" : ""), { type: "button", "aria-pressed": String(!!page.pinned), "data-fk": "pin", onclick: function () { page.pinned = !page.pinned; nb.touch(); nb.kit.redraw(ctx.refresh); } }, XN.icon("star"), h("span", t("nb.wiki.pin"))),
            h("button.btn", { type: "button", "aria-haspopup": "menu", onclick: function (ev) {
                nb.kit.menu(ev.currentTarget, [
                    { label: t("nb.wiki.copy_ref"), icon: "copy", onClick: copy },
                    { label: t("nb.wiki.duplicate"), icon: "plus", onClick: duplicate },
                    { label: t("nb.wiki.in_graph"), icon: "graph", onClick: function () { ctx.go(XN.router.href("notebook.graph", page.id)); } },
                    { label: t("hist.button"), icon: "clock", onClick: function () { nb.openHistory("pages", page.id, page.title, ctx); } },
                    "-",
                    { label: t("nb.wiki.delete"), icon: "trash", onClick: remove },
                ]);
            } }, XN.icon("settings"), h("span", t("nb.wiki.more"))),
            ui.action({ label: t("ui.edit"), icon: "edit", primary: true, href: XN.router.href("notebook.wiki", page.id, "edit") }));
    }

    function linkedFrom(page, back) {
        const items = back.pages.map(function (p) {
            const ctxLine = nb.context(p, page.title);
            return { icon: "wiki", kind: p.folder, title: p.title, text: ctxLine.text, heading: ctxLine.heading, href: XN.router.href("notebook.wiki", p.id) };
        })
            .concat(back.journal.map(function (j) { return { icon: "journal", kind: t("nb.wiki.in_journal"), title: XN.i18n.date(j.date, "long"), text: XN.md.strip(j.body).slice(0, 140), href: XN.router.href("notebook.journal", j.date) }; }))
            .concat(back.tasks.map(function (x) { return { icon: "tasks", kind: t("nb.wiki.in_tasks"), title: x.title, text: "", href: XN.router.href("notebook.tasks", x.id) }; }))
            .concat(back.rows.map(function (x) { return { icon: "table", kind: t("nb.wiki.in_table") + " - " + XN.i18n.pick(x.table.name), title: String(x.row.cells[x.table.columns[0].id]), text: "", href: XN.router.href("notebook.tables", x.table.id, x.row.id) }; }));
        if (!items.length) { return { n: 0, node: h("p.muted.small", t("nb.wiki.no_backlinks")) }; }
        return { n: items.length, node: h("ul.nb-backlinks", items.map(function (it) {
            return h("li", h("a.nb-backlink", { href: it.href },
                h("span.nb-backlink-head", XN.icon(it.icon), h("b", it.title), h("span.muted.xs", it.kind)),
                it.text ? h("span.nb-backlink-text", it.text) : null,
                it.heading ? h("span.muted.xs", t("nb.wiki.at_heading", { heading: it.heading })) : null));
        })) };
    }

    function scrollToHeading(id) {
        const el = document.getElementById(id);
        if (el) { el.setAttribute("tabindex", "-1"); el.scrollIntoView({ block: "start" }); el.focus(); }
    }

    function readPage(ctx, page, anchor) {
        const st = ctx.local;
        st.lang = st.lang || {};
        const preferred = st.lang[page.id] || XN.i18n.lang;
        const source = lib.sourceLang(page);
        /* the settings decide what stands in for a missing translation (default language, any, or nothing) */
        const picked = XN.content.pick(lib.bodies(page), preferred);
        const shown = lib.text(page, picked.lang || source);
        const hidden = !picked.lang;
        const headings = [];
        const body = h("div.nb-prose");
        nb.kit.body(body, hidden ? "" : shown.body.replace(/^\s*# .*\n/, ""), { headings: headings });
        const back = nb.backlinks(page);
        const out = nb.outgoing(page);
        const related = XN.search.engine("notebook").related("page:" + page.id, 5).filter(function (r) { return r.doc.section === "pages"; });
        const isOrphan = nb.orphans().indexOf(page) >= 0;
        const links = linkedFrom(page, back);
        const outline = headings.length || hidden ? headings : lib.headings(shown.body).filter(function (x) { return x.level > 1; }).map(function (x) { return { level: x.level, text: x.text, id: "wk-" + XN.util.slug(x.text) }; });

        const notice = picked.translated ? null : h("div.callout.nb-untranslated",
            XN.ui.langTag(picked),
            h("span", hidden ? XN.t("content.hidden", { lang: preferred.toUpperCase() }) : t("nb.lang.show_source", { lang: nb.langName(preferred), source: nb.langName(picked.lang) })),
            ui.action({ label: t("nb.lang.translate"), icon: "edit", sm: true, onClick: function () { st.editLang = preferred; ctx.go(XN.router.href("notebook.wiki", page.id, "edit")); } }));

        const head = h("header.nb-page-head",
            crumbs(ctx, page),
            h("div.nb-page-title.pg-head", h("h1", shown.title), actions(ctx, page, back)),
            h("div.nb-page-meta",
                nb.kit.authors(page.authors),
                h("span", XN.icon("clock"), t("nb.wiki.updated", { date: XN.i18n.date(page.updated) })),
                h("span", XN.icon("book"), t("nb.wiki.read_time", { n: lib.minutes(shown.body) })),
                isOrphan ? ui.tag(t("nb.wiki.orphan"), "warn") : null,
                tagButtons(ctx, page.tags)),
            nb.langTabs(page, preferred, function (lang) { st.lang[page.id] = lang; nb.kit.redraw(ctx.refresh); }));

        const missingLinks = out.filter(function (p) { return p.missing; });
        const outgoing = out.length ? h("ul.nb-chips-list", out.map(function (p) {
            return h("li", p.missing ? h("a.nb-ref.missing", { href: XN.router.href("notebook.wiki", "new", p.title), title: t("nb.wiki.missing") }, XN.icon("plus"), p.title)
                : h("a.nb-ref", { href: XN.router.href("notebook.wiki", p.id) }, XN.icon("wiki"), p.title));
        })) : h("p.muted.small", t("nb.wiki.no_outgoing"));

        const article = h("article.nb-page-main", head, notice, body,
            h("section.nb-page-foot", { "aria-label": t("nb.wiki.backlinks") }, h("h2", t("nb.wiki.backlinks"), h("span.tag", String(links.n))), links.node),
            h("section.nb-page-foot", h("h2", t("nb.wiki.outgoing"), h("span.tag", String(out.length)), missingLinks.length ? ui.tag(t("nb.wiki.missing") + " " + missingLinks.length, "warn") : null), outgoing));

        const rail = h("aside.nb-rail",
            h("section", h("h2", t("nb.wiki.toc")), outline.length ? h("ul.nb-toc", outline.map(function (x) {
                return h("li", h("button.nb-toc-item.l" + Math.min(3, x.level), { type: "button", onclick: function () { scrollToHeading(x.id); } }, x.text));
            })) : h("p.muted.small", t("nb.wiki.no_outline"))),
            h("section", h("h2", t("nb.wiki.related")), related.length ? h("ul.nb-toc", related.map(function (r) {
                return h("li", h("a.nb-toc-item", { href: r.doc.route }, r.doc.title));
            })) : h("p.muted.small", t("nb.wiki.no_related"))),
            h("section.nb-rail-id", h("code", page.id), ui.copyButton(page.id, "ID")));

        if (anchor) { setTimeout(function () { scrollToHeading("wk-" + anchor); }, 0); }
        return h("div.nb-read", article, rail);
    }

    /* ---------- Index: every page in a table, filtered by section, tag and words ---------- */
    function listAll(ctx) {
        const st = ctx.local;
        st.sort = st.sort || { key: "updated", dir: "desc" };
        const out = h("div");
        const clear = function () { st.filter = ""; st.tag = null; st.folder = null; ctx.refresh(); };
        function filtered() {
            const base = ctx.data.pages.filter(function (p) { return (!st.tag || p.tags.indexOf(st.tag) >= 0) && (!st.folder || p.folder === st.folder); });
            return nb.kit.rank(st.filter || "", base, function (p) { return p.title + " " + p.folder + " " + p.tags.join(" ") + " " + (p.authors || []).join(" "); });
        }
        let bar = null;
        function draw() {
            XN.clear(out);
            const rows = filtered().slice().sort(function (a, b) {
                const k = st.sort.key;
                const av = String(k === "authors" ? (a.authors || []).join() : k === "tags" ? a.tags.join() : a[k]);
                const bv = String(k === "authors" ? (b.authors || []).join() : k === "tags" ? b.tags.join() : b[k]);
                return av.localeCompare(bv) * (st.sort.dir === "desc" ? -1 : 1);
            });
            if (bar) { bar.setCount(t("ui.of_total", { n: rows.length, total: ctx.data.pages.length })); }
            out.appendChild(ui.table({
                caption: t("nb.nav.wiki"), rows: rows, rowId: function (r) { return r.id; }, sort: st.sort, onSort: function (key, dir) { st.sort = { key: key, dir: dir }; draw(); },
                onRow: function (r) { ctx.go(XN.router.href("notebook.wiki", r.id)); },
                cols: [
                    { key: "title", label: t("nb.wiki.col_title"), sortable: true, render: function (r) { return h("a.nb-index-title" + (r.pinned ? ".is-gold" : ""), { href: XN.router.href("notebook.wiki", r.id) }, XN.icon(r.pinned ? "star" : "wiki"), h("span", r.title)); } },
                    { key: "folder", label: t("nb.wiki.folder"), sortable: true },
                    { key: "tags", label: t("nb.wiki.tags"), sortable: true, render: function (r) { return h("span.nb-index-tags", r.tags.map(function (x) { return ui.tag("#" + x); })); } },
                    { key: "langs", label: t("nb.wiki.col_langs"), render: function (r) { return h("span.nb-index-tags", lib.langs(r).map(function (l) { return h("span.nb-langmark" + (lib.translated(r, l) ? "" : ".missing"), { title: nb.langName(l) + ": " + t(lib.translated(r, l) ? "nb.lang.done" : "nb.lang.missing") }, l.toUpperCase()); })); } },
                    { key: "authors", label: t("nb.wiki.authors"), sortable: true, render: function (r) { return (r.authors || [])[0] + ((r.authors || []).length > 1 ? " +" + (r.authors.length - 1) : ""); } },
                    { key: "updated", label: t("nb.wiki.updated_k"), sortable: true, align: "num", render: function (r) { return h("span.nb-index-date", XN.i18n.date(r.updated)); } },
                ],
                query: st.filter || (st.tag ? "#" + st.tag : "") || st.folder || "", onClear: clear,
                empty: st.filter || st.tag || st.folder ? null : ui.state({ kind: "empty", title: t("nb.wiki.none"), text: t("nb.wiki.none_text"), action: { label: t("nb.wiki.new"), icon: "plus", href: XN.router.href("notebook.templates") } }),
            }));
        }
        const tags = nb.tagCounts();
        const chips = Object.keys(tags).sort(function (a, b) { return tags[b] - tags[a] || a.localeCompare(b); }).slice(0, 7).map(function (x) {
            return h("button.chip" + (st.tag === x ? ".on" : ""), { type: "button", "aria-pressed": String(st.tag === x), "data-fk": "tag:" + x, onclick: function () { st.tag = st.tag === x ? null : x; nb.kit.redraw(ctx.refresh); } }, "#" + x);
        });
        bar = ui.toolbar({ search: { value: st.filter || "", placeholder: t("nb.wiki.search_pages"), onInput: function (v) { st.filter = v; draw(); } },
            selects: [{ label: t("nb.wiki.folder"), value: st.folder || "", options: [{ value: "", label: t("nb.wiki.all") }].concat(lib.tree(ctx.data.pages, ctx.data.sections).map(function (s) { return { value: s.folder, label: s.folder + " (" + s.count + ")" }; })),
                onChange: function (v) { st.folder = v || null; ctx.refresh(); } }],
            chips: chips, count: "" });
        draw();
        return h("div.nb-index", bar, ui.panel({ flush: true }, out));
    }

    XN.views.register("notebook.wiki", {
        titleKey: "nb.nav.wiki", icon: "wiki", section: "main", order: 10, wide: true, count: function (ctx) { return ctx.data.pages.length; },
        render: function (ctx) {
            const p = ctx.params;
            const st = ctx.local;
            if (p[0] === "new" && p[1]) { const created = nb.createPage(p[1], "blank"); XN.router.replace(XN.router.href("notebook.wiki", created.id, "edit")); return null; }
            const page = p[0] ? nb.page(p[0]) : null;
            const wanted = XN.state.get("nbWikiSection");
            if (wanted) { st.folder = wanted; st.tag = null; XN.state.set({ nbWikiSection: null }); }
            const tagged = XN.state.get("nbWikiTag");
            if (tagged) { st.tag = tagged; st.folder = null; XN.state.set({ nbWikiTag: null }); }
            const current = page ? page.id : null;
            if (st.current !== current) { st.current = current; st.touched = false; }
            const editing = page && p[1] === "edit";
            const primary = { label: t("nb.wiki.new"), icon: "plus", href: XN.router.href("notebook.templates") };
            let main;
            if (editing) { main = nb.wikiEditor(ctx, page); }
            else if (page) { main = readPage(ctx, page, p[1] === "at" ? p[2] : null); }
            else if (p[0]) { main = ui.state({ kind: "error", title: t("nb.wiki.not_found"), icon: "wiki", action: { label: t("nb.nav.wiki"), href: XN.router.href("notebook.wiki") } }); }
            else { main = listAll(ctx); }
            const layout = h("div.nb-wiki" + (editing ? ".editing" : ""), editing ? null : tree(ctx, page), h("div.nb-wiki-main", main));
            if (page) { return h("div.page.wide.nb-wiki-page", layout); }
            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.wiki"), lead: t("nb.wiki.lead"), wide: true, primary: primary, secondary: [{ label: t("nb.nav.graph"), icon: "graph", href: XN.router.href("notebook.graph") }] }, layout);
        },
    });
})();
