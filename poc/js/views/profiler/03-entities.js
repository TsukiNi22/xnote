/* xnote POC - Profiler > Entities: every profile of the case in one sortable table (name, kind, reliability, last change, media),
   with the filters above it (text, kind, reliability, tag, with media). Route: #/profiler/entities[/<kind>]. View id: profiler.entities */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const lib = pr.lib;
    const TYPES = ["person", "org", "place", "account", "email", "phone", "domain", "ip"];

    function matches(d, e, st) {
        if (st.type && e.type !== st.type) { return false; }
        if (st.rel && lib.entityReliability(d, e) !== st.rel) { return false; }
        if (st.tag && e.tags.indexOf(st.tag) < 0) { return false; }
        if (st.media && !lib.mediaOf(d, e.id).length) { return false; }
        if (st.q) {
            const hay = lib.fold(e.name + " " + e.aliases.join(" ") + " " + e.tags.join(" ") + " " + pr.pick(e.summary) + " " + e.attrs.map(function (a) { return pr.pick(a.value); }).join(" "));
            return lib.fold(st.q).split(/\s+/).every(function (w) { return hay.indexOf(w) >= 0; });
        }
        return true;
    }
    /* the sort keys of the table columns */
    function sorted(d, list, sort) {
        const dir = sort.dir === "desc" ? -1 : 1;
        const key = {
            name: function (e) { return lib.fold(e.name); },
            type: function (e) { return TYPES.indexOf(e.type); },
            rel: function (e) { return lib.REL_ORDER.indexOf(lib.entityReliability(d, e)); },
            last: function (e) { const l = lib.lastChange(e); return l ? l.date : ""; },
            media: function (e) { return lib.mediaOf(d, e.id).length; },
        }[sort.key] || function (e) { return lib.fold(e.name); };
        return list.slice().sort(function (a, b) { const ka = key(a); const kb = key(b); return (ka < kb ? -1 : ka > kb ? 1 : (lib.fold(a.name) < lib.fold(b.name) ? -1 : 1)) * dir; });
    }

    XN.views.register("profiler.entities", {
        titleKey: "pr.nav.entities", icon: "users", section: "main", order: 10, count: function (ctx) { return ctx.data.entities.length; },
        render: function (ctx) {
            const d = ctx.data;
            const st = ctx.local;
            st.sort = st.sort || { key: "name", dir: "asc" };
            if (ctx.params[0] !== st.appliedType) { st.type = TYPES.indexOf(ctx.params[0]) >= 0 ? ctx.params[0] : ""; st.appliedType = ctx.params[0]; }
            const counts = {};
            d.entities.forEach(function (e) { counts[e.type] = (counts[e.type] || 0) + 1; });
            const tags = {};
            d.entities.forEach(function (e) { e.tags.forEach(function (t) { tags[t] = (tags[t] || 0) + 1; }); });

            const results = h("div");
            let bar = null;
            function clearFilters() { st.q = ""; st.rel = ""; st.tag = ""; st.media = false; ctx.refresh(); }
            function drawList() {
                XN.clear(results);
                const found = sorted(d, d.entities.filter(function (e) { return matches(d, e, st); }), st.sort);
                const tbc = bar && bar.querySelector(".tb-count");
                if (tbc) { tbc.textContent = pr.plural("pr.ent.count", found.length); }
                results.appendChild(ui.panel({ flush: true }, ui.table({
                    caption: XN.t("pr.nav.entities"), rows: found, sort: st.sort, rowId: function (e) { return e.id; },
                    onSort: function (key, dir) { st.sort = { key: key, dir: dir }; drawList(); },
                    onRow: function (e) { ctx.go(XN.router.href("profiler.entity", e.id)); },
                    cols: [
                        { key: "name", label: XN.t("pr.ent.col.name"), sortable: true, render: function (e) {
                            return h("div.pr-name", XN.icon(pr.typeIcon(e.type)), h("span.text", h("a.pr-ent", { href: XN.router.href("profiler.entity", e.id) }, h("span", e.name)), pr.sensMark(),
                                e.aliases.length ? h("span.muted.xs", e.aliases.slice(0, 2).join(", ")) : null));
                        } },
                        { key: "type", label: XN.t("pr.ent.col.type"), sortable: true, render: function (e) { return pr.typeLabel(e.type); } },
                        { key: "rel", label: XN.t("pr.ent.col.rel"), sortable: true, render: function (e) { return pr.entRel(e); } },
                        { key: "last", label: XN.t("pr.ent.col.last"), sortable: true, render: function (e) {
                            const l = lib.lastChange(e);
                            return l ? h("span", h("span.nowrap", pr.date(l.date)), h("span.muted.xs.pr-by", " " + l.author)) : "-";
                        } },
                        { key: "media", label: XN.t("pr.ent.col.media"), align: "num", sortable: true, render: function (e) { const n = lib.mediaOf(d, e.id).length; return n ? String(n) : "-"; } },
                    ],
                    empty: ui.state({ kind: "empty", icon: "search", title: XN.t("pr.ent.none"), text: XN.t("ui.no_results_text"), action: { label: XN.t("ui.reset"), icon: "refresh", onClick: clearFilters } }),
                })));
            }

            const select = function (label, options, value, onChange) {
                return h("select", { "aria-label": label, onchange: function (ev) { onChange(ev.target.value); drawList(); } }, options.map(function (o) { return h("option", { value: o.value, selected: o.value === value }, o.label); }));
            };
            const relSel = select(XN.t("pr.ent.filter_rel"), [{ value: "", label: XN.t("pr.ent.any_rel") }].concat(lib.REL_ORDER.map(function (r) { return { value: r, label: XN.t("profiler.reliability." + r) }; })), st.rel || "", function (v) { st.rel = v; });
            const tagSel = select(XN.t("pr.ent.filter_tag"), [{ value: "", label: XN.t("pr.ent.any_tag") }].concat(Object.keys(tags).sort().map(function (t) { return { value: t, label: "#" + t }; })), st.tag || "", function (v) { st.tag = v; });
            const media = h("label.small.nowrap", h("input", { type: "checkbox", checked: !!st.media, onchange: function (ev) { st.media = ev.target.checked; drawList(); } }), " " + XN.t("pr.ent.with_media"));
            const tabs = { options: [{ value: "", label: XN.t("ui.all") + " " + d.entities.length }].concat(TYPES.filter(function (t) { return counts[t]; }).map(function (t) {
                return { value: t, label: pr.typeLabel(t) + " " + counts[t], icon: pr.typeIcon(t) };
            })), value: st.type || "", onChange: function (v) { XN.router.go(v ? XN.router.href("profiler.entities", v) : XN.router.href("profiler.entities")); } };
            bar = ui.toolbar({ search: { value: st.q || "", placeholder: XN.t("pr.ent.search"), onInput: function (v) { st.q = v; drawList(); } }, filters: [relSel, tagSel, media], count: "" });
            drawList();
            return pr.page({ title: XN.t("pr.nav.entities"), lead: XN.t("pr.ent.lead"), tabs: tabs, primary: { label: XN.t("pr.home.new_lookup"), icon: "search", href: XN.router.href("profiler.lookups") } }, bar, results);
        },
    });
})();
