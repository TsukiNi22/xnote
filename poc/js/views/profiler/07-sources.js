/* xnote POC - Profiler > Sources: list with filters, and the detail of one source (#/profiler/sources/<id>): URL or file, fake sha256
   fingerprint, date, reliability, everything that cites it, and the archived link opened in the cleaned reader (XN.viewers.reader).
   The archive date plus the fingerprint form the evidence. On a sensitive base the link preview is OFF until the user loads it.
   Nothing is fetched: the reader text is fake data. View id: profiler.sources */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const pr = XN.profiler;
    const lib = pr.lib;
    const KINDS = ["registry", "document", "statement", "export", "press", "web", "rumor", "lookup"];

    function reference(s) {
        if (s.url) { return h("span.mono.small.pr-ref", { title: s.url }, XN.icon("link"), s.url); }
        if (s.file) { return h("span.mono.small.pr-ref", XN.icon("pdf"), s.file); }
        return null;
    }

    /* ---------- list ---------- */
    function listView(ctx) {
        const d = ctx.data;
        const st = ctx.local;
        st.rel = st.rel || "";
        const list = h("div");
        function draw() {
            XN.clear(list);
            const found = d.sources.filter(function (s) { return (!st.rel || s.reliability === st.rel) && (!st.kind || s.kind === st.kind) && (!st.q || lib.fold(pr.pick(s.title) + " " + (s.url || s.file) + " " + pr.pick(s.note)).indexOf(lib.fold(st.q)) >= 0); })
                .sort(function (a, b) { return a.date < b.date ? 1 : -1; });
            if (!found.length) { list.appendChild(XN.ui.empty(XN.t("pr.src.none"), "archive")); return; }
            list.appendChild(h("div.card.pr-listcard", h("div.table-wrap", h("table.tbl",
                h("thead", h("tr", h("th", "ID"), h("th", XN.t("pr.src.title")), h("th", XN.t("pr.src.kind")), h("th", XN.t("pr.sheet.date")), h("th", XN.t("pr.sheet.reliability")), h("th", XN.t("pr.src.fingerprint")), h("th", XN.t("pr.src.cited")))),
                h("tbody", found.map(function (s) {
                    return h("tr.pr-click", { tabindex: "0", onclick: function () { ctx.go(XN.router.href("profiler.sources", s.id)); }, onkeydown: function (ev) { if (ev.key === "Enter") { ctx.go(XN.router.href("profiler.sources", s.id)); } } },
                        h("td", h("b", s.id)), h("td", h("div", pr.pick(s.title)), h("div.muted.xs", s.url || s.file)), h("td", XN.t("profiler.source.kind." + s.kind)), h("td.nowrap", pr.date(s.date)),
                        h("td", pr.relBadge(s.reliability)), h("td.mono.xs", lib.shortHash(s.sha256)), h("td.num", String(lib.citationCount(d, s.id))));
                }))))));
        }
        const counts = { verified: 0, probable: 0, rumor: 0 };
        d.sources.forEach(function (s) { counts[s.reliability] += 1; });
        const tabs = XN.ui.tabs([{ value: "", label: XN.t("ui.all") + " " + d.sources.length }].concat(lib.REL_ORDER.map(function (r) { return { value: r, label: XN.t("profiler.reliability." + r) + " " + counts[r] }; })), st.rel, function (v) { st.rel = v; ctx.refresh(); });
        const kind = h("select", { "aria-label": XN.t("pr.src.kind"), onchange: function (ev) { st.kind = ev.target.value; draw(); } }, h("option", { value: "" }, XN.t("pr.src.any_kind")),
            KINDS.map(function (k) { return h("option", { value: k, selected: st.kind === k }, XN.t("profiler.source.kind." + k)); }));
        const q = h("input", { type: "search", class: "grow", placeholder: XN.t("pr.src.search"), "aria-label": XN.t("pr.src.search"), value: st.q || "", oninput: function (ev) { st.q = ev.target.value; draw(); } });
        draw();
        return h("div", pr.head({ title: XN.t("pr.nav.sources"), lead: XN.t("pr.src.lead") }), pr.sensBanner(), tabs, h("div.toolbar", q, kind), list);
    }

    /* ---------- detail ---------- */
    function citedCard(d, s) {
        const c = lib.citations(d, s.id);
        const rows = [];
        c.attrs.forEach(function (x) { rows.push(h("li", h("a.row", { href: XN.router.href("profiler.entity", x.entity.id) }, XN.icon(pr.typeIcon(x.entity.type)), h("span.text", h("div.title", x.entity.name), h("div.sub", pr.keyLabel(x.row.key) + ": " + pr.pick(x.row.value))), h("span.meta", pr.date(x.row.date))))); });
        c.relations.forEach(function (r) {
            const a = pr.entity(r.from);
            const b = pr.entity(r.to);
            rows.push(h("li", h("a.row", { href: XN.router.href("profiler.graph", r.from) }, XN.icon("graph"), h("span.text", h("div.title", a.name + " → " + b.name), h("div.sub", pr.relLabel(r.type))), h("span.meta", pr.date(r.since)))));
        });
        c.events.forEach(function (t) { rows.push(h("li", h("a.row", { href: XN.router.href("profiler.timeline", t.id) }, XN.icon("clock"), h("span.text", h("div.title.wrap", pr.pick(t.title)), h("div.sub", XN.t("profiler.kind." + t.kind))), h("span.meta", pr.date(t.date))))); });
        c.media.forEach(function (m) { rows.push(h("li", h("button.row", { type: "button", onclick: function () { XN.viewers.open(m); } }, XN.icon(XN.viewers.icon(m.type)), h("span.text", h("div.title", m.title), h("div.sub", XN.t("media.type." + m.type))), h("span.meta", XN.t("pr.src.media"))))); });
        return XN.ui.card(XN.t("pr.src.cited_by") + " " + rows.length, rows.length ? h("ul.list", rows) : XN.ui.empty(XN.t("pr.src.not_cited"), "archive"));
    }

    function evidenceCard(ctx, s) {
        const st = ctx.local;
        const flags = pr.flags();
        const isLink = !!s.url;
        function archive() {
            s.archive = { date: pr.today(), blocked: s.blocked || 6, sha256: lib.fingerprint("archive:" + s.id + ":" + pr.today()) };
            pr.touch();
            XN.ui.toast(XN.t("pr.src.archived_toast", { date: pr.date(s.archive.date) }));
            ctx.refresh();
        }
        const kids = [];
        if (s.archive) {
            kids.push(h("div.callout.ok.pr-evidence", h("b", XN.t("pr.src.evidence")), h("dl.kv", h("dt", XN.t("pr.src.archive_date")), h("dd", pr.date(s.archive.date)), h("dt", XN.t("pr.src.archive_hash")), h("dd.mono.pr-hash", s.archive.sha256)),
                h("p.small.muted", { style: { margin: "6px 0 0" } }, XN.t("pr.src.evidence_text"))));
        } else if (isLink) {
            kids.push(h("div.callout.warn", XN.t("pr.src.not_archived")));
        }
        const canRead = isLink && s.reader && (s.archive || !flags.sensitive || st.preview);
        const bm = { title: pr.pick(s.title), site: s.site, saved: s.archive ? s.archive.date : pr.today(), reader: pr.pick(s.reader) || [], blocked: s.blocked };
        if (isLink) {
            if (flags.sensitive && !st.preview) {
                kids.push(h("div.callout.warn", XN.icon("fingerprint"), " " + XN.t("pr.src.preview_off"), h("div", { style: { marginTop: "8px" } },
                    h("button.btn", { type: "button", onclick: function () { st.preview = true; ctx.refresh(); } }, XN.icon("eye"), XN.t("pr.src.load_preview")))));
            } else if (canRead || !s.archive) {
                kids.push(XN.viewers.reader(bm, { preview: !!st.preview, archive: s.archive ? { date: s.archive.date, sha256: s.archive.sha256 } : null, onArchive: s.archive ? null : archive }));
            }
            kids.push(h("div.cluster",
                !s.archive ? h("button.btn.primary", { type: "button", onclick: archive }, XN.icon("archive"), XN.t("pr.src.archive_now")) : null,
                h("button.btn", { type: "button", onclick: function () { XN.ui.toast(XN.t("pr.src.verify_ok")); } }, XN.icon("shield"), XN.t("pr.src.verify")),
                h("button.btn", { type: "button", onclick: function () { XN.ui.toast(XN.t("ui.external_blocked", { url: s.url }), "warn"); } }, XN.icon("external"), XN.t("pr.src.open_live"))));
        } else {
            kids.push(h("p.muted.small", XN.t("pr.src.file_note")), h("div.cluster", /\.pdf$/.test(s.file) ? h("button.btn", { type: "button", onclick: function () { XN.viewers.open({ id: "src-" + s.id, type: "pdf", title: s.file, ext: "pdf", size: s.size, pages: 3, seed: "src-" + s.id }); } }, XN.icon("pdf"), XN.t("pr.src.open_file")) : null,
                h("button.btn", { type: "button", onclick: function () { XN.ui.toast(XN.t("pr.src.verify_ok")); } }, XN.icon("shield"), XN.t("pr.src.verify"))));
        }
        return XN.ui.card(XN.t("pr.src.archive"), h("div.stack-l", kids));
    }

    function detailView(ctx, s) {
        const d = ctx.data;
        const meta = h("dl.kv",
            h("dt", XN.t("pr.src.kind")), h("dd", XN.t("profiler.source.kind." + s.kind)),
            h("dt", s.url ? "URL" : XN.t("pr.src.file")), h("dd", reference(s)),
            h("dt", XN.t("pr.sheet.date")), h("dd", pr.date(s.date)),
            h("dt", XN.t("pr.sheet.reliability")), h("dd", pr.relBadge(s.reliability)),
            s.size ? [h("dt", XN.t("pr.src.size")), h("dd", pr.fmtSize(s.size))] : null,
            h("dt", XN.t("pr.src.fingerprint")), h("dd", h("span.mono.xs.pr-hash", s.sha256), " ", h("button.btn.sm.ghost", { type: "button", "aria-label": XN.t("ui.copy"), onclick: function () { XN.util.copyText(s.sha256); XN.ui.toast(XN.t("ui.copied")); } }, XN.icon("copy")), h("div.muted.xs", XN.t("pr.src.fake_hash"))));
        return h("div", pr.head({ eyebrow: XN.t("pr.nav.sources") + " · " + s.id, title: pr.pick(s.title), lead: pr.pick(s.note),
            actions: h("a.btn", { href: XN.router.href("profiler.sources") }, XN.icon("left"), XN.t("pr.src.back")) }), pr.sensBanner(),
            h("div.pr-sheet-grid", h("div.pr-col", XN.ui.card(XN.t("pr.src.details"), meta), evidenceCard(ctx, s)), h("div.pr-col", citedCard(d, s))));
    }

    XN.views.register("profiler.sources", {
        titleKey: "pr.nav.sources", icon: "archive", section: "analysis", order: 40, count: function (ctx) { return ctx.data.sources.length; },
        render: function (ctx) {
            const s = ctx.params[0] ? pr.source(ctx.params[0]) : null;
            if (ctx.params[0] && !s) { return h("div", pr.head({ title: XN.t("pr.src.missing") }), XN.ui.empty(XN.t("pr.src.missing_text", { id: ctx.params[0] }), "alert"), h("a.btn", { href: XN.router.href("profiler.sources") }, XN.t("pr.nav.sources"))); }
            if (s) {
                if (ctx.local.previewFor !== s.id) { ctx.local.previewFor = s.id; ctx.local.preview = false; }
                return detailView(ctx, s);
            }
            return listView(ctx);
        },
    });
})();
