/* xnote POC - Notebook model: helpers shared by the Notebook views (wiki links, backlinks, graph, page creation,
   search provider). Edits are kept in memory only (a reload restores the fake data). Namespace: XN.notebook. */
(function () {
    "use strict";

    const XN = window.XN;
    const fold = XN.search.core.fold;
    const nb = (XN.notebook = {});

    nb.data = function () { return XN.data.get("notebook"); };
    nb.touch = function () { XN.search.invalidate("notebook"); XN.bus.emit("data", { mode: "notebook" }); };
    /* sends what changed and says `message` once the server confirmed it; a waiting or refused change is told by the store.
       Resolves "ok", "pending" (kept and sent again) or "refused" */
    nb.commit = function (message) {
        nb.touch();
        return XN.store.sync("notebook").then(function (results) {
            if (results.some(function (r) { return !r.ok && !r.pending; })) { return "refused"; }
            if (results.some(function (r) { return !r.ok; })) { return "pending"; }
            if (message) { XN.ui.toast(message); }
            return "ok";
        });
    };

    /* ---------- Pages and links ---------- */
    nb.page = function (id) { return XN.util.byId(nb.data().pages, id); };
    nb.pageByTarget = function (target) {
        const key = fold(String(target).split("#")[0].trim());
        const pages = nb.data().pages;
        for (let i = 0; i < pages.length; i += 1) { if (fold(pages[i].title) === key || pages[i].id === key) { return pages[i]; } }
        return null;
    };
    /* the Markdown renderer hands the target HTML-escaped; "Page#Heading" opens the page at that heading */
    function unescapeText(text) { return String(text).replace(/&quot;/g, "\"").replace(/&#39;/g, "'").replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&amp;/g, "&"); }
    nb.resolve = function (raw) {
        const target = unescapeText(raw);
        const hash = target.indexOf("#");
        const heading = hash >= 0 ? target.slice(hash + 1).trim() : "";
        const page = nb.pageByTarget(target);
        if (!page) { return { href: XN.router.href("notebook.wiki", "new", target.split("#")[0].trim()), exists: false }; }
        if (!heading) { return { href: XN.router.href("notebook.wiki", page.id), exists: true }; }
        return { href: XN.router.href("notebook.wiki", page.id, "at", XN.util.slug(heading)), exists: true, label: XN.util.esc(target.split("#")[0].trim() + " \u203a " + heading) };
    };
    /* the line of a page that links to `title`, as plain text, and the heading it points at */
    nb.context = function (page, title) {
        const key = fold(title);
        const lines = String(page.body).split("\n");
        for (let i = 0; i < lines.length; i += 1) {
            const m = /\[\[([^\]|#]+)(#[^\]|]*)?(\|[^\]]+)?\]\]/g;
            let found;
            while ((found = m.exec(lines[i]))) {
                if (fold(found[1].trim()) === key) { return { text: XN.md.strip(lines[i]).slice(0, 140), heading: found[2] ? found[2].slice(1) : "" }; }
            }
        }
        return { text: "", heading: "" };
    };
    nb.outgoing = function (page) {
        const seen = {};
        return XN.md.links(page.body).map(function (t) { return nb.pageByTarget(t) || { id: null, title: t, missing: true }; })
            .filter(function (p) { const k = p.id || "?" + p.title; if (seen[k]) { return false; } seen[k] = true; return true; });
    };
    nb.backlinks = function (page) {
        const out = { pages: [], journal: [], tasks: [], rows: [] };
        const key = fold(page.title);
        nb.data().pages.forEach(function (p) {
            if (p.id !== page.id && XN.md.links(p.body).some(function (t) { return fold(t) === key; })) { out.pages.push(p); }
        });
        nb.data().journal.forEach(function (j) { if (XN.md.links(j.body).some(function (t) { return fold(t) === key; })) { out.journal.push(j); } });
        nb.data().tasks.forEach(function (t) { if (t.page && fold(t.page) === key) { out.tasks.push(t); } });
        nb.data().tables.forEach(function (table) {
            table.columns.filter(function (c) { return c.type === "relation"; }).forEach(function (c) {
                (table.rows || []).forEach(function (r) { if ((r.cells[c.id] || []).indexOf(page.id) >= 0) { out.rows.push({ table: table, row: r }); } });
            });
        });
        return out;
    };
    nb.slugFor = function (title) {
        const base = XN.util.slug(title) || "page";
        let id = base;
        let n = 2;
        while (nb.page(id)) { id = base + "-" + n; n += 1; }
        return id;
    };
    /* create a page from a template (id) in memory; returns the page */
    nb.createPage = function (title, templateId) {
        const tpl = XN.util.byId(nb.data().templates, templateId || "blank") || nb.data().templates[0];
        const body = tpl.body.replace(/\{\{title\}\}/g, title).replace(/\{\{date\}\}/g, XN.util.today());
        const page = { id: nb.slugFor(title), title: title, folder: "Inbox", tags: [], created: XN.util.today(), updated: XN.util.today(), template: tpl.id, body: body,
            authors: [XN.state.get("author") || "Anonymous"], lang: XN.state.get("lang") || "en" };
        nb.data().pages.unshift(page);
        nb.touch();
        return page;
    };
    nb.orphans = function () {
        const linked = {};
        nb.data().pages.forEach(function (p) { nb.outgoing(p).forEach(function (o) { if (o.id) { linked[o.id] = true; } }); });
        return nb.data().pages.filter(function (p) { return !linked[p.id] && p.id !== "home"; });
    };
    /* graph: nodes {id, title, tags, missing, deg}, edges [{from, to}] ; includes the missing targets as ghost nodes */
    nb.graph = function () {
        const nodes = {};
        const edges = [];
        nb.data().pages.forEach(function (p) { nodes[p.id] = { id: p.id, title: p.title, tags: p.tags, missing: false, deg: 0 }; });
        nb.data().pages.forEach(function (p) {
            nb.outgoing(p).forEach(function (o) {
                const id = o.id || "missing:" + fold(o.title);
                if (!nodes[id]) { nodes[id] = { id: id, title: o.title, tags: [], missing: true, deg: 0 }; }
                if (id !== p.id) { edges.push({ from: p.id, to: id }); nodes[id].deg += 1; nodes[p.id].deg += 1; }
            });
        });
        return { nodes: Object.keys(nodes).map(function (k) { return nodes[k]; }), edges: edges };
    };
    nb.tagCounts = function () {
        const out = {};
        nb.data().pages.forEach(function (p) { p.tags.forEach(function (t) { out[t] = (out[t] || 0) + 1; }); });
        return out;
    };
    nb.media = function (id) { return XN.util.byId(nb.data().media, id); };

    /* ---------- Tasks helpers ---------- */
    nb.taskState = function (task) {
        if (task.done) { return "done"; }
        if (!task.due) { return "someday"; }
        const d = XN.util.diffDays(task.due, XN.util.today());
        if (d < 0) { return "overdue"; }
        if (d === 0) { return "today"; }
        return d <= 7 ? "week" : "later";
    };

    /* ---------- Tables helpers (typed columns) ---------- */
    nb.table = function (id) { return XN.util.byId(nb.data().tables, id); };

    /* ---------- Search provider ---------- */
    XN.search.register("notebook", function (data) {
        const docs = [];
        const iso = XN.i18n;
        data.pages.forEach(function (p) {
            docs.push({ id: "page:" + p.id, section: "pages", title: p.title, tags: p.tags, route: XN.router.href("notebook.wiki", p.id), icon: "wiki", meta: p.folder,
                fields: { body: XN.md.strip(p.body + " " + Object.keys(p.tr || {}).map(function (l) { return p.tr[l].body; }).join(" ")),
                    alias: p.id.replace(/-/g, " ") + " " + Object.keys(p.tr || {}).map(function (l) { return p.tr[l].title; }).join(" ") } });
        });
        data.journal.forEach(function (j) {
            docs.push({ id: "journal:" + j.date, section: "journal", title: iso.date(j.date, "long"), route: XN.router.href("notebook.journal", j.date), icon: "journal", meta: j.date, tags: j.tags || [], fields: { body: XN.md.strip(j.body), alias: j.date } });
        });
        data.tasks.forEach(function (t) {
            docs.push({ id: "task:" + t.id, section: "tasks", title: t.title, tags: t.tags, route: XN.router.href("notebook.tasks", t.id), icon: "tasks", meta: t.due || "", fields: { body: t.page || "" } });
        });
        data.media.forEach(function (m) {
            docs.push({ id: "media:" + m.id, section: "media", title: m.title, tags: m.tags, route: XN.router.href("notebook.media", m.id), icon: XN.viewers.icon(m.type), meta: XN.t("media.type." + m.type), fields: { body: (m.caption || "") + " " + m.type + " " + (m.ext || "") } });
        });
        data.bookmarks.forEach(function (b) {
            docs.push({ id: "bm:" + b.id, section: "bookmarks", title: b.title, tags: b.tags, route: XN.router.href("notebook.bookmarks", b.id), icon: "bookmark", meta: b.site, fields: { body: b.excerpt + " " + (b.reader || []).join(" "), alias: b.site } });
        });
        data.snippets.forEach(function (s) {
            docs.push({ id: "snip:" + s.id, section: "snippets", title: s.title, tags: s.tags.concat([s.syntax]), route: XN.router.href("notebook.snippets", s.id), icon: "code", meta: s.syntax, fields: { body: s.desc + " " + s.code } });
        });
        data.tables.forEach(function (t) {
            docs.push({ id: "table:" + t.id, section: "tables", title: XN.i18n.pick(t.name), route: XN.router.href("notebook.tables", t.id), icon: "table", meta: XN.t("mode.notebook"), fields: { body: t.columns.map(function (c) { return XN.i18n.pick(c.name); }).join(" ") } });
            (t.rows || []).forEach(function (r) { // the rows are the server's: the search of their text is M5 (GET /search)
                const first = r.cells[t.columns[0].id];
                docs.push({ id: "row:" + t.id + ":" + r.id, section: "tables", title: String(first), route: XN.router.href("notebook.tables", t.id), icon: "table", meta: XN.i18n.pick(t.name),
                    fields: { body: Object.keys(r.cells).map(function (k) { return Array.isArray(r.cells[k]) ? r.cells[k].join(" ") : String(r.cells[k]); }).join(" ") } });
            });
        });
        return docs;
    });

    /* palette: "create a page" row when the query has no exact title match */
    XN.palette.addAction("notebook", function (query, scope) {
        if (scope || query.length < 2 || nb.pageByTarget(query)) { return []; }
        return [{ title: XN.t("nb.palette.create", { title: query }), icon: "plus", meta: XN.t("nb.palette.create_meta"), run: function () { const p = nb.createPage(query, "blank"); XN.router.go(XN.router.href("notebook.wiki", p.id, "edit")); } }];
    });
})();
