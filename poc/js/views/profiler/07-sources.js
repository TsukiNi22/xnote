/* xnote POC - Profiler > Sources: list with filters, and the detail of one source (#/profiler/sources/<id>): URL or file, fake sha256
   fingerprint, date, reliability, everything that cites it, and the archived link opened in the cleaned reader (XN.viewers.reader).
   The archive date plus the fingerprint form the evidence. On a sensitive base the link preview is OFF until the user loads it.
   Nothing is fetched: the reader text is fake data. View id: profiler.sources */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const lib = pr.lib;
    const KINDS = ["registry", "document", "statement", "export", "press", "web", "rumor", "lookup"];

    function reference(s) {
        if (s.url) { return h("span.mono.small.pr-ref", { title: s.url }, XN.icon("link"), s.url); }
        if (s.file) { return h("span.mono.small.pr-ref", XN.icon("pdf"), s.file); }
        return null;
    }

    /* ---------- list ---------- */
    function sortRows(d, rows, sort) {
        const dir = sort.dir === "desc" ? -1 : 1;
        const key = {
            id: function (s) { return Number(String(s.id).replace(/\D/g, "")) || 0; },
            title: function (s) { return lib.fold(pr.pick(s.title)); },
            kind: function (s) { return KINDS.indexOf(s.kind); },
            date: function (s) { return s.date; },
            rel: function (s) { return lib.REL_ORDER.indexOf(s.reliability); },
            cited: function (s) { return lib.citationCount(d, s.id); },
        }[sort.key] || function (s) { return s.date; };
        return rows.slice().sort(function (a, b) { const ka = key(a); const kb = key(b); return (ka < kb ? -1 : ka > kb ? 1 : 0) * dir; });
    }
    function listView(ctx) {
        const d = ctx.data;
        const st = ctx.local;
        st.rel = st.rel || "";
        st.sort = st.sort || { key: "date", dir: "desc" };
        if (lib.REL_ORDER.indexOf(ctx.params[0]) >= 0 && st.appliedRel !== ctx.params[0]) { st.rel = ctx.params[0]; }
        st.appliedRel = ctx.params[0];
        const results = h("div");
        let bar = null;
        function reset() { st.rel = ""; st.kind = ""; st.q = ""; ctx.refresh(); }
        function draw() {
            XN.clear(results);
            const found = sortRows(d, d.sources.filter(function (s) { return (!st.rel || s.reliability === st.rel) && (!st.kind || s.kind === st.kind) && (!st.q || lib.fold(pr.pick(s.title) + " " + (s.url || s.file) + " " + pr.pick(s.note)).indexOf(lib.fold(st.q)) >= 0); }), st.sort);
            const c = bar && bar.querySelector(".tb-count");
            if (c) { c.textContent = pr.plural("pr.src.count", found.length); }
            results.appendChild(ui.panel({ flush: true }, ui.table({
                caption: XN.t("pr.nav.sources"), rows: found, sort: st.sort, rowId: function (s) { return s.id; },
                onSort: function (key, dir) { st.sort = { key: key, dir: dir }; draw(); },
                onRow: function (s) { ctx.go(XN.router.href("profiler.sources", s.id)); },
                cols: [
                    { key: "id", label: "ID", sortable: true, render: function (s) { return h("b.mono", s.id); } },
                    { key: "title", label: XN.t("pr.src.title"), sortable: true, render: function (s) { return h("div", h("div", pr.pick(s.title)), h("div.muted.xs.pr-ref-line", s.url || s.file)); } },
                    { key: "kind", label: XN.t("pr.src.kind"), sortable: true, render: function (s) { return XN.t("profiler.source.kind." + s.kind); } },
                    { key: "date", label: XN.t("pr.sheet.date"), sortable: true, render: function (s) { return h("span.nowrap", pr.date(s.date)); } },
                    { key: "rel", label: XN.t("pr.sheet.reliability"), sortable: true, render: function (s) { return pr.relBadge(s.reliability); } },
                    { key: "fp", label: XN.t("pr.src.fingerprint"), render: function (s) { return h("span.cluster", h("span.mono.xs", lib.shortHash(s.sha256)), ui.copyButton(s.sha256, XN.t("pr.src.fingerprint"))); } },
                    { key: "cited", label: XN.t("pr.src.cited"), align: "num", sortable: true, render: function (s) { return String(lib.citationCount(d, s.id)); } },
                ],
                empty: ui.state({ kind: "empty", icon: "archive", title: XN.t("pr.src.none"), text: XN.t("ui.no_results_text"), action: { label: XN.t("ui.reset"), icon: "refresh", onClick: reset } }),
            })));
        }
        const counts = { verified: 0, probable: 0, rumor: 0 };
        d.sources.forEach(function (s) { counts[s.reliability] += 1; });
        const tabs = { options: [{ value: "", label: XN.t("ui.all") + " " + d.sources.length }].concat(lib.REL_ORDER.map(function (r) { return { value: r, label: XN.t("profiler.reliability." + r) + " " + counts[r] }; })), value: st.rel, onChange: function (v) { st.rel = v; ctx.refresh(); } };
        const kind = h("select", { "aria-label": XN.t("pr.src.kind"), onchange: function (ev) { st.kind = ev.target.value; draw(); } }, h("option", { value: "" }, XN.t("pr.src.any_kind")),
            KINDS.map(function (k) { return h("option", { value: k, selected: st.kind === k }, XN.t("profiler.source.kind." + k)); }));
        bar = ui.toolbar({ search: { value: st.q || "", placeholder: XN.t("pr.src.search"), onInput: function (v) { st.q = v; draw(); } }, filters: [kind], count: "" });
        draw();
        return pr.page({ title: XN.t("pr.nav.sources"), lead: XN.t("pr.src.lead"), tabs: tabs }, bar, results);
    }

    /* ---------- detail ---------- */
    function citedPanel(d, s) {
        const c = lib.citations(d, s.id);
        const items = [];
        c.attrs.forEach(function (x) { items.push({ title: x.entity.name, sub: pr.keyLabel(x.row.key) + ": " + pr.pick(x.row.value), icon: pr.typeIcon(x.entity.type), href: XN.router.href("profiler.entity", x.entity.id), meta: pr.date(x.row.date) }); });
        c.relations.forEach(function (r) {
            const a = pr.entity(r.from);
            const b = pr.entity(r.to);
            items.push({ title: a.name + " → " + b.name, sub: pr.relLabel(r.type), icon: "graph", href: XN.router.href("profiler.graph", r.from), meta: pr.date(r.since) });
        });
        c.events.forEach(function (t) { items.push({ title: pr.pick(t.title), sub: XN.t("profiler.kind." + t.kind), icon: "clock", href: XN.router.href("profiler.timeline", t.id), meta: pr.date(t.date) }); });
        c.media.forEach(function (m) { items.push({ title: m.title, sub: XN.t("media.type." + m.type), icon: XN.viewers.icon(m.type), meta: XN.t("pr.src.media"), onClick: function () { XN.viewers.open(m); } }); });
        return ui.panel({ title: XN.t("pr.src.cited_by") + " " + items.length, icon: "link", flush: true },
            ui.list(items, { dense: true, empty: ui.state({ kind: "empty", icon: "archive", title: XN.t("pr.src.not_cited") }) }));
    }

    function evidencePanel(ctx, s) {
        const st = ctx.local;
        const flags = pr.flags();
        const isLink = !!s.url;
        function archive() {
            s.archive = { date: pr.today(), blocked: s.blocked || 6, sha256: lib.fingerprint("archive:" + s.id + ":" + pr.today()) };
            pr.touch();
            ui.toast(XN.t("pr.src.archived_toast", { date: pr.date(s.archive.date) }));
            ctx.refresh();
        }
        const verify = { label: XN.t("pr.src.verify"), icon: "shield", onClick: function () { ui.toast(XN.t("pr.src.verify_ok")); } };
        const kids = [];
        if (s.archive) {
            kids.push(h("div.callout.ok.pr-evidence", h("b", XN.t("pr.src.evidence")), ui.props([{ k: XN.t("pr.src.archive_date"), v: pr.date(s.archive.date) }, { k: XN.t("pr.src.archive_hash"), v: s.archive.sha256, mono: true, copy: true }]),
                h("p.small.muted", { style: { margin: "6px 0 0" } }, XN.t("pr.src.evidence_text"))));
        } else if (isLink) {
            kids.push(h("div.callout.warn", XN.t("pr.src.not_archived")));
        }
        const bm = { title: pr.pick(s.title), site: s.site, saved: s.archive ? s.archive.date : pr.today(), reader: pr.pick(s.reader) || [], blocked: s.blocked };
        const actions = [];
        if (isLink) {
            if (flags.sensitive && !st.preview) {
                kids.push(h("div.callout.warn", XN.icon("fingerprint"), " " + XN.t("pr.src.preview_off"), h("div", { style: { marginTop: "8px" } }, ui.action({ label: XN.t("pr.src.load_preview"), icon: "eye", onClick: function () { st.preview = true; ctx.refresh(); } }))));
            } else {
                kids.push(XN.viewers.reader(bm, { preview: !!st.preview, archive: s.archive ? { date: s.archive.date, sha256: s.archive.sha256 } : null, onArchive: s.archive ? null : archive }));
            }
            if (!s.archive) { actions.push({ label: XN.t("pr.src.archive_now"), icon: "archive", primary: true, onClick: archive }); }
            actions.push(verify, { label: XN.t("pr.src.open_live"), icon: "external", onClick: function () { ui.toast(XN.t("ui.external_blocked", { url: s.url }), "warn"); } });
        } else {
            kids.push(h("p.muted.small", { style: { margin: 0 } }, XN.t("pr.src.file_note")));
            if (/\.pdf$/.test(s.file)) { actions.push({ label: XN.t("pr.src.open_file"), icon: "pdf", onClick: function () { XN.viewers.open({ id: "src-" + s.id, type: "pdf", title: s.file, ext: "pdf", size: s.size, pages: 3, seed: "src-" + s.id }); } }); }
            actions.push(verify);
        }
        return ui.panel({ title: XN.t("pr.src.archive"), icon: "archive", actions: actions }, h("div.stack-l", kids));
    }

    function detailView(ctx, s) {
        const d = ctx.data;
        const props = [
            { k: XN.t("pr.src.kind"), v: XN.t("profiler.source.kind." + s.kind) },
            { k: s.url ? "URL" : XN.t("pr.src.file"), v: reference(s) || "-", copy: s.url || s.file || false },
            { k: XN.t("pr.sheet.date"), v: pr.date(s.date) },
            { k: XN.t("pr.sheet.reliability"), v: pr.relBadge(s.reliability) },
            s.size ? { k: XN.t("pr.src.size"), v: pr.fmtSize(s.size) } : null,
            { k: XN.t("pr.src.fingerprint"), v: h("span", h("span.mono.xs.pr-hash", s.sha256), h("div.muted.xs", XN.t("pr.src.fake_hash"))), copy: s.sha256 },
        ];
        return pr.page({ eyebrow: XN.t("pr.nav.sources") + " · " + s.id, title: pr.pick(s.title), lead: pr.pick(s.note), secondary: [{ label: XN.t("pr.src.back"), icon: "left", href: XN.router.href("profiler.sources") }] },
            h("div.pr-cols", h("div.pr-col", ui.panel({ title: XN.t("pr.src.details"), icon: "info" }, ui.props(props)), evidencePanel(ctx, s)), h("div.pr-col", citedPanel(d, s))));
    }

    XN.views.register("profiler.sources", {
        titleKey: "pr.nav.sources", icon: "archive", section: "analysis", order: 40, count: function (ctx) { return ctx.data.sources.length; },
        render: function (ctx) {
            const isRel = lib.REL_ORDER.indexOf(ctx.params[0]) >= 0;
            const s = ctx.params[0] && !isRel ? pr.source(ctx.params[0]) : null;
            if (ctx.params[0] && !isRel && !s) {
                return pr.page({ title: XN.t("pr.src.missing"), primary: { label: XN.t("pr.nav.sources"), icon: "archive", href: XN.router.href("profiler.sources") } }, ui.state({ kind: "error", title: XN.t("pr.src.missing"), text: XN.t("pr.src.missing_text", { id: ctx.params[0] }) }));
            }
            if (s) {
                if (ctx.local.previewFor !== s.id) { ctx.local.previewFor = s.id; ctx.local.preview = false; }
                return detailView(ctx, s);
            }
            return listView(ctx);
        },
    });
})();
