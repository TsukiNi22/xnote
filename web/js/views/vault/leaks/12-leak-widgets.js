/* xnote POC - Vault password audit widgets, shared by the audit view, the entry page and the add / edit form:
   vault.leakResult(result)   score, level, breakdown and the matched list words of one check
   vault.leakCheck(opts)      the "Check" button + its inline result for a typed password (never blocks anything)
   Only existing components and CSS variables (css/vault.css, components.css). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const lk = vault.leaks;
    const D = XN.vaultLists;

    const LEVEL_TONE = { critical: "danger", weak: "warn", fair: "accent", strong: "ok" };
    lk.levelBadge = function (level) { return XN.ui.tag(XN.t("vault.lk.level." + level), LEVEL_TONE[level]); };
    function fmtInt(n) { return new Intl.NumberFormat(XN.i18n.locale()).format(n); }
    lk.fmtInt = fmtInt;

    lk.tfText = function (tf) {
        if (!tf || !tf.length) { return XN.t("vault.lk.tf.none"); }
        return tf.map(function (t) { return XN.t("vault.lk.tf." + t.t, { v: t.v }); }).join(", ");
    };
    lk.listName = function (id) { const l = D.byId[id]; return l ? XN.i18n.pick(l.name) : id; };
    function penaltyParams(p) {
        const q = p.p || {};
        if (p.id === "leaked") { return { n: fmtInt(q.count || 0) }; }
        if (p.id === "near") { return { word: q.word, sim: q.sim }; }
        if (p.id === "entropy") { return { bits: vault.num(q.bits) }; }
        return q;
    }

    /* ring + score + level + the sentence on the lists */
    function head(r) {
        const ring = vault.ring({ size: 72, stroke: 8 });
        ring.set(r.score / 100);
        const tone = r.level === "strong" ? "ok" : (r.level === "fair" ? "mid" : "bad");
        const lines = [];
        lines.push(r.leaked ? h("div.callout.warn.small", XN.icon("alert"), " ", XN.t("vault.lk.leaked_n", { n: fmtInt(r.leakCount) })) : h("p.small.muted", XN.icon("check"), " ", XN.t("vault.lk.not_leaked")));
        if (r.hibp) {
            lines.push(h("p.small.muted", XN.icon("fingerprint"), " ", XN.t("vault.lk.hibp", { prefix: r.hibp.prefix, n: r.hibp.returned, found: XN.t(r.hibp.found ? "vault.lk.hibp.found" : "vault.lk.hibp.not_found") })));
        } else if (!lk.hibpOn()) {
            lines.push(h("p.small.muted", XN.icon("info"), " ", XN.t("vault.lk.hibp_off")));
        }
        return h("div.vault-lk-head", h("div.vault-score." + tone, { role: "img", "aria-label": XN.t("vault.lk.score_aria", { n: r.score, level: XN.t("vault.lk.level." + r.level) }) },
            ring.svg, h("div.num", String(r.score)), h("div", h("b", XN.t("vault.lk.score", { n: r.score })), h("div", lk.levelBadge(r.level)))), h("div.stack", lines));
    }
    function breakdown(r) {
        const rows = r.penalties.filter(function (p) { return p.points !== 0; });
        const body = rows.length ? h("div.vault-lk-scroll", h("table.tbl", h("thead", h("tr", h("th", { scope: "col" }, XN.t("vault.lk.col.factor")), h("th", { scope: "col" }, XN.t("vault.lk.col.detail")), h("th.num", { scope: "col" }, XN.t("vault.lk.col.points")))),
            h("tbody", rows.map(function (p) {
                return h("tr", h("td", XN.t("vault.lk.pen." + p.id)), h("td", XN.t("vault.lk.pen." + p.id + ".d", penaltyParams(p))), h("td.num", String(p.points)));
            })))) : h("p.small.muted", XN.icon("check"), " ", XN.t("vault.lk.pen.none"));
        return h("div.stack", h("h3", XN.t("vault.lk.breakdown")), body);
    }
    function matches(r, opts) {
        const list = r.matches.slice(0, (opts && opts.max) || 8);
        const body = list.length ? h("div.vault-lk-scroll", h("table.tbl.vault-lk-matches", h("thead", h("tr", ["word", "list", "kind", "dist", "tf", "seen"].map(function (k) { return h("th", { scope: "col" }, XN.t("vault.lk.col." + k)); }))),
            h("tbody", list.map(function (m) {
                const src = D.byId[m.list];
                return h("tr", h("td", h("code", m.word)), h("td", lk.listName(m.list)), h("td", XN.ui.tag(XN.t("vault.lk.kind." + m.kind), m.kind === "exact" ? "danger" : (m.kind === "normalized" ? "warn" : "accent"))),
                    h("td.num", m.dist === null || m.dist === undefined ? "-" : vault.num(m.dist)), h("td", lk.tfText(m.tf)), h("td.num", m.kind === "exact" && src && src.leak ? fmtInt(m.count) : "-"));
            })))) : h("p.small.muted", XN.icon("check"), " ", XN.t("vault.lk.no_match"));
        return h("div.stack", h("h3", XN.t("vault.lk.matches")), body,
            r.matchCount > list.length ? h("p.small.muted", XN.t("vault.lk.more", { n: r.matchCount - list.length })) : null,
            list.length ? h("p.xs.muted", XN.t("vault.lk.dist_help")) : null,
            list.length && list[0].masked ? h("p.xs.muted", XN.icon("lock"), " ", XN.t("vault.lk.words_masked")) : null);
    }
    /* the two halves of a result, for a page that puts the score in a side column and the details in the main one */
    vault.leakSummary = function (r) { return head(r); };
    vault.leakDetails = function (r, opts) { return h("div.vault-lk-details", breakdown(r), matches(r, opts)); };
    vault.leakResult = function (r, opts) {
        return h("div.stack-l.vault-lk-result", head(r), breakdown(r), matches(r, opts));
    };

    /* ---------- "Check" button for a typed password ----------
       opts: {get() -> string, entry?, label?}; the result is drawn under the button; nothing is stored, only a warning is given */
    vault.leakCheck = function (opts) {
        const out = h("div.vault-lk-out", { "aria-live": "polite" });
        let last = null;
        function run() {
            const pw = opts.get();
            XN.clear(out);
            last = null;
            if (!pw) { out.appendChild(h("p.small.warn-text", XN.t("vault.lk.check_empty"))); return null; }
            last = lk.check(pw, opts.entry);
            out.appendChild(vault.leakResult(last));
            out.appendChild(h("p.xs.muted", XN.t("vault.lk.check_warn")));
            return last;
        }
        const btn = h("button.btn", { type: "button", onclick: run }, XN.icon("shield"), XN.t(opts.again ? "vault.lk.check_again" : "vault.lk.check"));
        const node = h("div.stack.vault-lk-check", h("div.cluster", btn, h("span.small.muted", XN.t("vault.lk.check_note"))), out);
        node.run = run;
        node.last = function () { return last; };
        node.reset = function () { XN.clear(out); last = null; };
        return node;
    };
})();
