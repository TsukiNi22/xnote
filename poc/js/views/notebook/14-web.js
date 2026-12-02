/* xnote POC - Web search view: a search bar built into the app, six tabs (Web, Words, Knowledge, Images, Places, Archive), simulated
   on fixed fake data (see 13-web-model.js). Nothing is sent while typing: a search starts only on Enter or the Search button.
   Routes: #/notebook/web[/<tab>[/<query>[/go]]] and #/profiler/web[...] ("go" = run the search at once, used by the palette scope).
   View ids: notebook.web, profiler.web. Never registered for the Vault. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const web = XN.web;

    function tabLabel(tab) { return XN.t("web.tab." + tab); }
    function proxied() { return !!XN.net.proxy(); }

    /* ---------- Page chooser (clip, insert, add a point) ---------- */
    function pickPage(opts) {
        const pages = web.pages();
        const choose = h("select", { "aria-label": XN.t("web.pick.page") });
        if (opts.mapOnly) { choose.appendChild(h("option", { value: "" }, XN.t("web.pick.map_only"))); }
        const def = web.defaultPage();
        pages.forEach(function (p) { choose.appendChild(h("option", { value: p.id, selected: !opts.mapOnly && p.id === def }, p.title)); });
        choose.appendChild(h("option", { value: "new:" + opts.newTitle }, XN.t("web.pick.new", { title: opts.newTitle })));
        if (!opts.mapOnly) { choose.value = def; }
        XN.ui.modal({
            title: opts.title, width: 560,
            body: h("div.stack", XN.ui.field(XN.t("web.pick.page"), choose), h("div.muted.small", XN.t("web.pick.preview")), h("pre.web-preview", opts.text.trim())),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("web.pick.add"), primary: true, onClick: function () { opts.onPick(choose.value); } }],
        });
    }

    function openReader(r) {
        XN.ui.modal({ title: r.title, width: 880, body: h("div.stack-l", h("div.cluster", XN.app.netJsBadge()), XN.viewers.reader(web.readerPage(r), { preview: true, onArchive: function () { XN.ui.toast(XN.t("reader.archived_on", { date: XN.i18n.date(XN.util.today()) })); } })) });
    }
    function clipTo(r, titleKey) {
        pickPage({ title: XN.t(titleKey), text: web.clipText(r), newTitle: r.title, onPick: function (id) {
            const page = web.clip(r, id);
            if (page) { XN.ui.toast(XN.t("web.toast.clipped", { page: page.title })); }
        } });
    }
    function cite(r) { XN.util.copyText(web.citation(r)); XN.ui.toast(XN.t("web.toast.cited")); }
    function saveImage(r) { web.saveImage(r); XN.ui.toast(XN.t("web.toast.saved")); }
    function viewImage(r) { XN.viewers.open({ id: r.id, type: "image", title: r.title, ext: "jpg", size: r.size, seed: r.seed, caption: r.license + " - " + r.author, tags: [r.license] }); }
    function newPage(r) { const page = web.createPageFrom(r); XN.ui.toast(XN.t("web.toast.newpage", { page: page.title })); }
    function addPoint(r, redraw) {
        pickPage({ title: XN.t("web.act.point"), text: web.pointText(r), newTitle: r.title, mapOnly: true, onPick: function (id) {
            const page = web.addPoint(r, id);
            XN.ui.toast(page ? XN.t("web.toast.clipped", { page: page.title }) : XN.t("web.toast.point"));
            redraw();
        } });
    }

    function btn(icon, label, fn, primary) { return h("button.btn.sm" + (primary ? ".primary" : ""), { type: "button", onclick: fn }, XN.icon(icon), label); }
    function actionRow(items) { return h("div.cluster.web-actions", items); }

    /* ---------- Result renderers (one per tab) ---------- */
    function webList(items) {
        return h("ul.list.web-list", items.map(function (r) {
            return h("li.web-res", h("div.web-title", r.title), h("div.web-url", r.url), h("p.web-snip", r.snippet), h("div.muted.xs", XN.i18n.date(r.date)),
                actionRow([btn("book", XN.t("web.act.reader"), function () { openReader(r); }, true), btn("copy", XN.t("web.act.clip"), function () { clipTo(r, "web.act.clip"); }), btn("link", XN.t("web.act.cite"), function () { cite(r); })]));
        }));
    }
    function wordsCard(r) {
        return h("section.card.web-word",
            h("div.cluster", h("h2", { style: { margin: 0 } }, r.title), XN.ui.badge(r.pos), h("span.muted", r.ipa)),
            h("h3", XN.t("web.words.definitions")), h("ol", r.definitions.map(function (d) { return h("li", d); })),
            h("h3", XN.t("web.words.etymology")), h("p", r.etymology),
            h("h3", XN.t("web.words.translations")),
            h("dl.kv", r.translations.map(function (t) { return [h("dt", XN.t("web.words.lang." + t[0])), h("dd", t[1])]; })),
            h("div.web-url", r.url),
            actionRow([btn("copy", XN.t("web.act.insert"), function () { clipTo(r, "web.act.insert"); }, true), btn("link", XN.t("web.act.cite"), function () { cite(r); })]));
    }
    function knowledgeCard(r) {
        return h("section.card.web-know",
            h("h2", { style: { marginTop: 0 } }, r.title), h("p", r.summary),
            h("h3", XN.t("web.know.facts")), h("dl.kv", r.facts.map(function (f) { return [h("dt", XN.t(f[0])), h("dd", f[1])]; })),
            h("h3", XN.t("web.know.related")), h("div.cluster", r.related.map(function (t) { return XN.ui.chip(t); })),
            h("div.muted.xs", { style: { marginTop: "10px" } }, XN.t("web.know.src")), h("div.web-url", r.url),
            actionRow([btn("copy", XN.t("web.act.clip"), function () { clipTo(r, "web.act.clip"); }, true), btn("plus", XN.t("web.act.newpage"), function () { newPage(r); }),
                btn("book", XN.t("web.act.reader"), function () { openReader(r); }), btn("link", XN.t("web.act.cite"), function () { cite(r); })]));
    }
    function imageGrid(items) {
        return h("div.grid.web-imgs", { style: { "--min": "190px" } }, items.map(function (r) {
            return h("div.tile.web-img", XN.viewers.thumb({ id: r.id, type: "image", seed: r.seed, ext: "jpg" }),
                h("div.title.web-img-title", r.title),
                h("div.cluster.xs", XN.ui.badge(r.license, "ok"), h("span.muted", XN.t("web.img.author") + ": " + r.author)),
                h("div.muted.xs", r.source), h("div.web-url", r.url),
                actionRow([btn("eye", XN.t("web.act.view"), function () { viewImage(r); }), btn("download", XN.t("web.act.save"), function () { saveImage(r); }, true), btn("link", XN.t("web.act.cite"), function () { cite(r); })]));
        }));
    }
    /* the inline SVG map: the results (numbered) and the points already added to the base (hollow) */
    function mapSvg(items, selId) {
        const W = 420;
        const Ht = 270;
        const pad = 28;
        const added = web.points();
        const all = items.map(function (p) { return { lat: p.lat, lon: p.lon }; }).concat(added);
        const lat = all.map(function (p) { return p.lat; });
        const lon = all.map(function (p) { return p.lon; });
        const minLat = Math.min.apply(null, lat);
        const minLon = Math.min.apply(null, lon);
        const spanLat = Math.max(0.002, Math.max.apply(null, lat) - minLat);
        const spanLon = Math.max(0.003, Math.max.apply(null, lon) - minLon);
        const px = function (p) { return pad + ((p.lon - minLon) / spanLon) * (W - 2 * pad); };
        const py = function (p) { return Ht - pad - ((p.lat - minLat) / spanLat) * (Ht - 2 * pad); };
        const svg = XN.s("svg", { viewBox: "0 0 " + W + " " + Ht, class: "web-map", role: "img", "aria-label": XN.t("web.place.aria") });
        const rnd = XN.util.rng("map:" + items.map(function (p) { return p.id; }).join());
        svg.appendChild(XN.s("rect", { x: 0, y: 0, width: W, height: Ht, class: "web-map-bg" }));
        svg.appendChild(XN.s("path", { d: "M0 " + (Ht * 0.72) + " C 110 " + (Ht * 0.62) + ", 220 " + (Ht * 0.9) + ", " + W + " " + (Ht * 0.7) + " L " + W + " " + Ht + " L 0 " + Ht + " Z", class: "web-map-water" }));
        for (let i = 0; i < 6; i += 1) {
            svg.appendChild(XN.s("path", { d: "M" + Math.round(rnd() * W) + " 0 Q " + Math.round(rnd() * W) + " " + Math.round(Ht / 2) + " " + Math.round(rnd() * W) + " " + Ht, class: "web-map-road" }));
        }
        for (let i = 0; i < 3; i += 1) { svg.appendChild(XN.s("path", { d: "M0 " + Math.round(rnd() * Ht * 0.6) + " L " + W + " " + Math.round(rnd() * Ht * 0.6), class: "web-map-road" })); }
        added.forEach(function (p) { svg.appendChild(XN.s("circle", { cx: px(p).toFixed(1), cy: py(p).toFixed(1), r: 6, class: "web-pt-added" })); });
        items.forEach(function (p, i) {
            const g = XN.s("g", { class: "web-pt" + (p.id === selId ? " sel" : "") });
            g.appendChild(XN.s("circle", { cx: px(p).toFixed(1), cy: py(p).toFixed(1), r: 11 }));
            g.appendChild(XN.s("text", { x: px(p).toFixed(1), y: (py(p) + 4).toFixed(1), "text-anchor": "middle" }, String(i + 1)));
            svg.appendChild(g);
        });
        return svg;
    }
    function placesView(items, st, redraw) {
        const sel = st.place || items[0].id;
        const points = web.points();
        return h("div.web-split",
            h("ul.list.web-list", items.map(function (r, i) {
                return h("li.web-res" + (r.id === sel ? ".on" : ""), h("button.web-place", { type: "button", onclick: function () { st.place = r.id; redraw(); } }, h("span.web-pin", String(i + 1)), h("span.text", h("div.web-title", r.title), h("div.muted.small", r.address))),
                    h("div.web-url", r.url + " - " + r.lat + ", " + r.lon),
                    actionRow([btn("pin", XN.t("web.act.point"), function () { addPoint(r, redraw); }, true), btn("copy", XN.t("web.act.clip"), function () { clipTo(r, "web.act.clip"); }), btn("link", XN.t("web.act.cite"), function () { cite(r); })]));
            })),
            h("div.stack", h("section.card", h("h3", { style: { marginTop: 0 } }, XN.t("web.place.map")), mapSvg(items, sel)),
                h("section.card", h("h3", { style: { marginTop: 0 } }, XN.t("web.place.points")),
                    points.length ? h("div.cluster", points.map(function (p) { return XN.ui.chip(p.title, { icon: "pin" }); })) : h("p.muted.small", XN.t("web.place.none_points")))));
    }
    function archiveView(items) {
        return h("div.stack",
            h("div.cluster.small", h("span.muted", XN.t("web.arch.url")), h("code", items[0].target), XN.ui.badge(XN.t("web.arch.n", { n: items.length }))),
            h("ul.list.web-list", items.map(function (r) {
                return h("li.web-res", h("div.cluster", h("div.web-title", XN.i18n.date(r.date, "long")), XN.ui.badge(String(r.status), r.status === 200 ? "ok" : "warn"), h("span.muted.xs", XN.util.fmtSize(r.size))),
                    h("div.web-url", r.url),
                    actionRow([btn("archive", XN.t("web.act.copy_past"), function () { openReader(r); }, true), btn("copy", XN.t("web.act.clip"), function () { clipTo(r, "web.act.clip"); }), btn("link", XN.t("web.act.cite"), function () { cite(r); })]));
            })));
    }

    /* ---------- The view ---------- */
    function render(ctx) {
        const st = ctx.local;
        if (!st.tab) { st.tab = "web"; st.q = ""; st.res = {}; st.token = 0; st.loading = null; }
        const parts = ctx.params;
        let autorun = false;
        if (st.route !== ctx.route && parts[0] && web.TABS.indexOf(parts[0]) >= 0) {
            st.tab = parts[0];
            if (parts[1] !== undefined) { st.q = parts[1]; }
            autorun = parts[2] === "go";
        }
        st.route = ctx.route;
        const tab = st.tab;
        const allowed = XN.net.allowed();
        const out = h("div.web-out", { "aria-live": "polite" });

        function names(t) { return t === "web" ? XN.t("web.engine.searx", { url: XN.net.searxng() }) : web.sourceNames(t, true); }
        function resultsView(res) {
            const items = res.items;
            if (!items.length) { return XN.ui.empty(XN.t("web.none", { q: res.q }), "search"); }
            const head = h("div.cluster.small.muted.web-head", XN.i18n.tn("web.results", items.length), "-", XN.t("web.from", { sources: names(tab) }), "-", XN.t("web.simulated"));
            let body;
            if (tab === "words") { body = wordsCard(items[0]); }
            else if (tab === "knowledge") { body = knowledgeCard(items[0]); }
            else if (tab === "images") { body = imageGrid(items); }
            else if (tab === "places") { body = placesView(items, st, drawOut); }
            else if (tab === "archive") { body = archiveView(items); }
            else { body = webList(items); }
            return h("div.stack", head, body);
        }
        function drawOut() {
            XN.clear(out);
            if (!allowed.ok) { return; }
            if (!web.sources(tab, true).length) { out.appendChild(h("div.callout.warn", XN.t("web.no_source"))); return; }
            if (st.loading && st.loading.tab === tab) { out.appendChild(h("div.web-loading", { role: "status" }, h("span.web-spin"), XN.t("web.searching", { sources: names(tab) }))); return; }
            const res = st.res[tab];
            if (res) { out.appendChild(resultsView(res)); }
            else if (st.q.trim()) { out.appendChild(XN.ui.empty(XN.t("web.not_run", { q: st.q.trim(), tab: tabLabel(tab) }), "search")); }
            else { out.appendChild(XN.ui.empty(XN.t("web.empty"), "search")); }
        }
        st.redraw = drawOut;

        function startRun() {
            st.token += 1;
            const token = st.token;
            const q = st.q.trim();
            const run = web.run(q, tab, function (items) {
                if (st.token !== token) { return; }
                st.loading = null;
                st.res[tab] = { q: q, items: items };
                if (st.redraw) { st.redraw(); }
                if (st.refreshRecent) { st.refreshRecent(); }
            });
            st.loading = run.ok ? { tab: tab, q: q } : null;
            if (!run.ok && run.reason === "no-source") { XN.ui.toast(XN.t("web.no_source"), "warn"); }
            drawOut();
        }
        /* a search is sent only from here: Enter or the Search button (or the palette entry that was chosen) */
        function submit() {
            const q = st.q.trim();
            if (!q) { return; }
            if (!XN.net.allowed().ok) { XN.ui.toast(XN.t("web.off.blocked"), "warn"); return; }
            if (XN.app.netBlocked()) { return; }
            if (!web.needsConfirm()) { startRun(); return; }
            XN.ui.modal({ title: XN.t("web.confirm.title"), width: 460, body: h("p", XN.t("web.confirm.direct", { sources: names(tab) })),
                actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("web.confirm.send"), primary: true, onClick: startRun }] });
        }

        /* policy on a sensitive base */
        let policy = null;
        if (XN.state.flags().sensitive) {
            if (!allowed.ok) {
                policy = h("div.callout.warn", h("b", XN.t("web.off.title")), h("p", XN.t("web.off.text")),
                    h("button.btn.primary", { type: "button", onclick: function () {
                        XN.ui.modal({ title: XN.t("web.off.confirm_title"), width: 460, body: h("p", XN.t("web.off.confirm", { route: XN.t("web.route." + XN.net.route()) })),
                            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("web.off.turn_on"), primary: true, onClick: function () { XN.net.setSensitiveOn(true); ctx.refresh(); } }] });
                    } }, XN.icon("shield"), XN.t("web.off.turn_on")));
            } else {
                policy = h("div.callout.ok.cluster", XN.icon("shield"), h("span", XN.t("web.off.is_on")),
                    h("button.btn.sm", { type: "button", onclick: function () { XN.net.setSensitiveOn(false); ctx.refresh(); } }, XN.t("web.off.turn_off")));
            }
        }

        const input = h("input", { type: "search", class: "grow web-input", "aria-label": XN.t("web.q.label"), placeholder: XN.t("web.q.placeholder"), value: st.q, disabled: !allowed.ok, autocomplete: "off", spellcheck: "false",
            oninput: function (ev) { st.q = ev.target.value; }, onkeydown: function (ev) { if (ev.key === "Enter") { ev.preventDefault(); submit(); } } });
        const go = h("button.btn.primary", { type: "button", disabled: !allowed.ok, onclick: submit }, XN.icon("search"), XN.t("web.btn.search"));
        const routes = XN.app.netRouteSeg(ctx, XN.t("web.route"));
        const engine = tab === "web"
            ? h("span", XN.t("web.engine.searx", { url: XN.net.searxng() }))
            : h("span", web.sources(tab).map(function (s) { return s.name + " (" + s.license + ")" + (XN.net.enabled(s.id) ? "" : " - " + XN.t("web.sources.off")); }).join(", "));
        const bar = h("section.card.web-card",
            h("div.toolbar.web-bar", input, go),
            h("div.cluster.web-meta", h("span.muted.small", XN.t("web.route")), routes, XN.ui.badge(web.routeLabel(), proxied() ? "ok" : "warn")),
            XN.app.netExtras(ctx), h("div.cluster", XN.app.netBadges()),
            h("div.cluster.small.muted", h("b", XN.t("web.engine") + ":"), engine),
            tab === "web" && XN.net.isPublicSearx() ? h("div.callout.warn", XN.t("web.engine.public")) : null,
            h("div.muted.xs", XN.t("web.hint.enter")));
        const tabs = XN.ui.tabs(web.tabs().map(function (t) { return { value: t, icon: web.icon(t), label: tabLabel(t) }; }), tab, function (v) { st.tab = v; ctx.refresh(); });

        /* recent searches: kept in memory, masked on a sensitive base; picking one fills the bar and sends nothing */
        const recentBox = h("section.card.web-recent");
        function drawRecent() {
            XN.clear(recentBox);
            const list = web.recent();
            recentBox.appendChild(h("div.card-head", h("h2", XN.t("web.recent")), list.length ? h("button.btn.sm", { type: "button", onclick: function () { web.clearRecent(); drawRecent(); } }, XN.icon("trash"), XN.t("web.recent.clear")) : null));
            recentBox.appendChild(list.length
                ? h("div.cluster", list.map(function (r) { return h("button.chip", { type: "button", onclick: function () { st.q = r.q; st.tab = r.tab; ctx.refresh(); } }, XN.icon(web.icon(r.tab)), web.recentLabel(r)); }))
                : h("p.muted.small", XN.t("web.recent.none")));
            recentBox.appendChild(h("div.muted.xs", { style: { marginTop: "8px" } }, XN.t("web.recent.note")));
        }
        st.refreshRecent = drawRecent;
        drawRecent();
        drawOut();

        if (autorun && st.q.trim()) { setTimeout(submit, 0); }
        return h("div.web-page", XN.ui.pageHeader({ eyebrow: XN.t("mode." + ctx.mode), title: XN.t("web.nav"), lead: XN.t("web.lead") }), policy, bar, h("div.muted.small.web-tabhint", XN.t("web.tabhint." + tab)), tabs, out, recentBox);
    }

    XN.views.register("notebook.web", { titleKey: "web.nav", icon: "globe", section: "library", order: 50, wide: true, render: render });
    XN.views.register("profiler.web", { titleKey: "web.nav", icon: "globe", section: "analysis", order: 45, wide: true, render: render });
})();
