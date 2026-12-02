/* xnote POC - styles page: the four GUI styles, each as a mini xnote screen with fake data (sidebar, a note, a profile card, a vault
   list, a table, buttons, badges, inputs, a dialog, toasts). The four layouts are really different: Graphite (Qt desktop: full
   sidebar, cards with head strips), Console (terminal-first: boxes, text buttons, function keys), Cluster (the xcluster web: 40 px bar,
   rounded list + cards, veil dialog), Ops (dense: strips, zebra tables, status bar). Colours / sizes come from styles.css. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const t = function (k, p) { return XN.t(k, p); };
    const G = (XN.gui = {});

    G.IDS = ["graphite", "console", "cluster", "ops"];
    G.THEMES = ["dark", "light"];

    const NAV = [
        ["g.nav.notebook", [["g.nav.notes", "wiki", 12, true], ["g.nav.journal", "journal", 31], ["g.nav.tasks", "tasks", 7], ["g.nav.web", "globe", 4]]],
        ["g.nav.profiler", [["g.nav.entities", "users", 8], ["g.nav.graph", "graph"]]],
        ["g.nav.vault", [["g.nav.entries", "key", 6], ["g.nav.audit", "shield"]]],
    ];
    const FINDINGS = [
        ["directory.example", "email", "alex@example.org", "92"], ["social.example", "handle", "@alex_e", "81"], ["registry.example", "domain", "example.org", "77"],
        ["isp.example", "ip", "198.51.100.23", "64"], ["pages.example", "phone", "+1 555-0142", "41"],
    ];
    const VAULT = [
        ["mail.example", "alex@example.org", "strong", "ok"], ["bank.example", "alex.e", "reused", "warn"], ["forum.example", "alex_e", "weak", "danger"],
        ["vpn.example", "alex@example.org", "strong", "ok"], ["cloud.example", "alex", "strong", "ok"],
    ];
    const LOGO = "<svg viewBox='0 0 32 32' fill='none' aria-hidden='true'><rect x='3' y='3' width='26' height='26' rx='3' fill='currentColor' opacity='.18'/><rect x='6.5' y='7' width='19' height='14' rx='1' stroke='currentColor' stroke-width='1.6'/><path d='M11 11l10 6M21 11 11 17' stroke='currentColor' stroke-width='1.8' stroke-linecap='square' stroke-linejoin='miter'/><path d='M12 25h8' stroke='currentColor' stroke-width='1.6'/></svg>";

    function logo() { const s = h("span.logo"); s.innerHTML = LOGO; return s; }
    function btn(kind, label, icon) { return h("button.c-btn" + (kind ? "." + kind : ""), { type: "button" }, icon ? XN.icon(icon) : null, label); }
    function badge(tone, text) { return h("span.c-badge" + (tone ? "." + tone : ""), text); }
    function field(label, value, kind) { return h("label.c-field", h("span", label), h("input.c-input" + (kind ? "." + kind : ""), { type: kind === "pass" ? "password" : "text", value: value, readonly: true, tabindex: "-1" })); }
    function kv(rows) { return h("dl.c-kv", rows.map(function (r) { return [h("dt", r[0]), h("dd" + (r[2] ? "." + r[2] : ""), r[1])]; })); }
    function kvRows() {
        return [[t("g.kv.name"), "Alex Example"], [t("g.kv.mail"), "alex@example.org"], [t("g.kv.phone"), "+1 555-0142"], [t("g.kv.host"), "198.51.100.23"], [t("g.kv.level"), t("g.level.restricted"), "warn"]];
    }
    function table(sel, cls) {
        return h("table.c-tbl" + (cls ? "." + cls : ""),
            h("thead", h("tr", [t("tty.col.source"), t("tty.col.type"), t("tty.col.value"), "%"].map(function (c, i) { return h("th" + (i === 3 ? ".num" : ""), c); }))),
            h("tbody", FINDINGS.map(function (r, i) { return h("tr" + (i === sel ? ".sel" : ""), r.map(function (c, k) { return h("td" + (k === 3 ? ".num" : k === 2 ? ".mono" : ""), c); })); })));
    }
    function noteBody() {
        return [h("p", t("g.note.p1")), h("ul", [t("g.note.b1"), t("g.note.b2"), t("g.note.b3")].map(function (x) { return h("li", x); })),
            h("pre.c-code", h("code", "$ xnote export --format csv\n> entries.csv  (6 rows)"))];
    }
    function navList(cls) {
        return NAV.map(function (g) {
            return h("div.nav-group", h("div.nav-title", t(g[0])), g[1].map(function (i) {
                return h("a.nav-item" + (i[3] ? ".on" : ""), { href: "#", tabindex: "-1", onclick: function (e) { e.preventDefault(); } }, XN.icon(i[1]), h("span.grow", t(i[0])), i[2] ? h("span.count", String(i[2])) : null);
            }));
        });
        void cls;
    }
    function dialog(cls) {
        return h("div.c-dialog" + (cls ? "." + cls : ""), { role: "dialog", "aria-label": t("g.dlg.title") },
            h("div.dlg-head", t("g.dlg.title")), h("p", t("g.dlg.text")), h("div.dlg-row", field(t("g.dlg.field"), "demo.xnote", "")),
            h("div.dlg-foot", btn("ghost", t("g.btn.cancel")), btn("danger", t("g.btn.delete"))));
    }
    function toasts() {
        return h("div.c-toasts", h("div.c-toast", t("g.toast.copied")), h("div.c-toast.warn", t("g.toast.locked")));
    }
    function stage(inner) { return h("div.c-stage", inner || dialog(), toasts()); }
    function seg(theme) {
        return h("div.c-seg", { role: "group" }, ["auto", "light", "dark"].map(function (k) { return h("button" + (k === theme ? ".on" : ""), { type: "button" }, t("pg.theme." + k)); }));
    }
    function levels() { return h("div.c-row", badge("ok", t("g.level.open")), badge("warn", t("g.level.restricted")), badge("accent", t("g.level.custom")), badge("danger", t("g.level.locked")), badge("", "3 " + t("g.findings"))); }
    function buttons() { return h("div.c-row", btn("primary", t("g.btn.save"), "check"), btn("", t("g.btn.export"), "download"), btn("danger", t("g.btn.delete"), "trash"), btn("ghost", t("g.btn.cancel"))); }

    /* ---------- Graphite: the Qt desktop look (xdesk / xmouse) ---------- */
    function graphite(theme) {
        return h("div.g-gr",
            h("aside.g-side",
                h("div.g-brand", logo(), h("b", "xnote"), h("span.ver", "poc")),
                h("div.g-base", h("span.mono", "demo.xnote"), badge("ok", t("g.level.open"))),
                h("nav", navList()), h("div.grow"), seg(theme)),
            h("main.g-main",
                h("header.g-pagehead", h("div", h("div.subtitle", t("g.nav.notebook")), h("h3.title", t("g.note.title"))), h("div.c-row", btn("ghost", t("g.btn.cancel")), btn("primary", t("g.btn.save"), "check"))),
                h("div.g-banner", XN.icon("alert"), t("g.banner")),
                h("div.g-grid",
                    h("section.card.accent", h("header.card-head", t("g.card.note")), h("div.card-body.md", noteBody())),
                    h("section.card", h("header.card-head", t("g.card.profile")), h("div.card-body", kv(kvRows()), levels())),
                    h("section.card.wide", h("header.card-head", t("g.card.findings")), table(1)),
                    h("section.card", h("header.card-head", t("g.card.vault")), h("ul.c-list", VAULT.map(function (v) { return h("li", h("span.mono", v[0]), h("span.muted", v[1]), badge(v[3], v[2])); }))),
                    h("section.card", h("header.card-head", t("g.card.controls")), h("div.card-body", field(t("g.search"), "sourdough", ""), h("div.sp"), field(t("g.pass"), "correct-horse", "pass"), h("div.sp"), buttons()))),
                stage()));
    }

    /* ---------- Console: terminal-first, mono everywhere, boxes with their label in the border ---------- */
    function box(title, body, cls) { return h("section.co-box" + (cls ? "." + cls : ""), h("span.co-legend", title), body); }
    function consoleScreen() {
        return h("div.g-co",
            h("div.co-top", h("span.co-prompt", "xnote@demo.xnote:~/notebook$"), h("span.co-cursor", "█"), h("span.grow"), h("span", "[" + t("g.level.open") + "]"), h("span", "[" + t("g.level.sensitive") + "]")),
            h("div.co-cols",
                h("nav.co-nav", NAV.map(function (g) {
                    return h("div", h("div.co-title", "# " + t(g[0]).toLowerCase()), g[1].map(function (i) { return h("div.co-item" + (i[3] ? ".on" : ""), (i[3] ? "> " : "  ") + t(i[0]).toLowerCase() + (i[2] ? " [" + i[2] + "]" : "")); }));
                })),
                h("div.co-main",
                    box(t("g.card.note"), h("div.md", noteBody())),
                    h("div.co-two",
                        box(t("g.card.profile"), h("div", kv(kvRows()), levels())),
                        box(t("g.card.vault"), h("ul.c-list", VAULT.map(function (v) { return h("li", h("span", v[0]), h("span.muted", v[1]), badge(v[3], v[2])); })))),
                    box(t("g.card.findings"), table(1)),
                    box(t("g.card.controls"), h("div", h("div.co-line", h("span.co-ps", "?"), h("input.c-input", { value: "sourdough", readonly: true, tabindex: "-1" })), h("div.sp"), buttons())),
                    stage(h("div.c-dialog", h("div.dlg-head", "┤ " + t("g.dlg.title") + " ├"), h("p", t("g.dlg.text")), h("div.dlg-foot", btn("ghost", t("g.btn.cancel")), btn("danger", t("g.btn.delete"))))))),
            h("div.co-keys", ["F1 " + t("g.key.help"), "F2 " + t("g.btn.save"), "F3 " + t("g.search"), "F5 " + t("g.btn.export"), "F8 " + t("g.btn.delete"), "F10 " + t("g.key.quit")].map(function (k) { return h("span", h("b", k.split(" ")[0]), " " + k.split(" ").slice(1).join(" ")); })),
            h("div.co-status", h("b", "demo.xnote"), h("span", t("g.level.restricted")), h("span", "198.51.100.0/24"), h("span.grow"), h("span", "2026-12-02")));
    }

    /* ---------- Cluster: the xcluster web page (40 px bar, rounded list and cards, veil + 12 px dialog) ---------- */
    function cluster() {
        return h("div.g-cl",
            h("div.cl-bar", h("b", "xnote"), h("span.muted", t("g.nav.notebook").toLowerCase()), h("span.cl-state", h("i"), t("g.level.open")), h("span.grow"), btn("", t("g.search")), btn("", t("g.btn.export")), btn("", t("g.logout"))),
            h("div.cl-body",
                h("aside.cl-list", [["Q4 planning", "12 " + t("g.min"), true], ["Sourdough log", "2 h", false], ["Alex Example", t("g.card.profile"), false], ["mail.example", t("g.card.vault"), false], ["Trip to Lyon", "3 d", false]].map(function (r) {
                    return h("div.cl-item" + (r[2] ? ".on" : ""), h("i"), h("div", h("b", r[0]), h("span.muted", r[1])));
                })),
                h("main.cl-main",
                    h("section.cl-card", h("h4", t("g.note.title")), h("div.md", noteBody())),
                    h("div.cl-tiles", VAULT.slice(0, 3).map(function (v) { return h("div.cl-tile", h("b", v[0]), h("span.muted", v[1]), badge(v[3], v[2])); })),
                    h("section.cl-card", h("h4", t("g.card.profile")), kv(kvRows()), levels()),
                    h("section.cl-card", h("h4", t("g.card.findings")), table(1)),
                    h("section.cl-card", h("h4", t("g.card.controls")), field(t("g.search"), "sourdough", ""), h("div.sp"), buttons()))),
            h("div.c-veil", dialog("cl"), toasts()));
    }

    /* ---------- Ops: dense graphite, strips, tables first, a status bar ---------- */
    function panel(title, body, extra) { return h("section.op-panel", h("header.op-strip", h("b", title), h("span.grow"), extra || null), body); }
    function ops() {
        return h("div.g-op",
            h("div.op-bar", logo(), h("b", "xnote"), h("span.mono.muted", "demo.xnote"), badge("ok", t("g.level.open")), h("span.op-search", XN.icon("search"), h("span", t("g.search") + "…"), h("kbd", "Ctrl K")), h("span.grow"), btn("", t("g.btn.export")), btn("primary", t("g.btn.save"))),
            h("div.op-body",
                h("aside.op-side", navList()),
                h("main.op-main",
                    h("div.op-head", h("h3", t("g.note.title")), h("span.mono.muted", t("g.nav.notebook") + " / " + t("g.nav.notes"))),
                    h("div.op-split",
                        panel(t("g.card.findings") + " (5)", table(1, "dense"), badge("accent", "5")),
                        h("div.op-stack", panel(t("g.card.profile"), h("div.op-pad", kv(kvRows()), levels())), panel(t("g.card.note"), h("div.op-pad.md", noteBody())))),
                    panel(t("g.card.vault") + " (5)", h("table.c-tbl.dense", h("thead", h("tr", [t("g.col.site"), t("g.col.user"), t("g.col.strength")].map(function (c) { return h("th", c); }))),
                        h("tbody", VAULT.map(function (v, i) { return h("tr" + (i === 2 ? ".sel" : ""), h("td.mono", v[0]), h("td.mono", v[1]), h("td", badge(v[3], v[2]))); })))),
                    panel(t("g.card.controls"), h("div.op-pad", h("div.c-row", field(t("g.search"), "sourdough", ""), field(t("g.pass"), "correct-horse", "pass")), h("div.sp"), buttons())),
                    stage(dialog("op")))),
            h("div.op-status", h("b", t("g.nav.notebook")), h("span", "#/notebook/wiki"), h("span", "6 docs · 412 terms"), h("span.grow"), h("span", t("g.level.restricted")), h("span", "2026-12-02")));
    }

    G.screen = function (id, theme) {
        const root = { graphite: graphite, console: consoleScreen, cluster: cluster, ops: ops }[id](theme);
        const wrap = h("div.sty", { "data-sty": id, "data-th": theme }, root);
        return wrap;
    };
    G.section = function (id) {
        return h("section.gui-sec", { id: "gui-" + id },
            h("header.sec-head", h("h2", t("gui." + id + ".name")), h("p.lead", t("gui." + id + ".desc")), h("p.src.mono", t("gui." + id + ".src"))),
            h("div.gui-frames", G.THEMES.map(function (th) { return h("figure.frame", h("figcaption", t("pg.theme." + th)), G.screen(id, th)); })));
    };
})();
