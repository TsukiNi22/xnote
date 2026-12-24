/* xnote POC - link component. Every check is SIMULATED: the status of an address is deterministic fake data, nothing is fetched,
   and the link has no href (not even a middle click can reach the network).
     XN.ui.link(url, {label, title, tag: false, quietOk, onReplace(archiveUrl)}) -> node: link + status tag + preview card.
     XN.links.check(url) -> {url, state: "ok"|"redirect"|"slow"|"gone"|"dead", status (state or "archived"), code, ms, title,
                             finalUrl, snapshot: {stamp, date, url} | null, checked (ISO date), href (the address to use)}
     XN.links.best(url) -> check(url).href      XN.links.fixture(url, {state, snapshot: stamp | null, title, finalUrl, ms})
   A dead link (404 gone, dead domain) with an Internet Archive snapshot is "archived": the snapshot address is used and copied.
   On a real server (XN.store.isLive) nothing is simulated: an address is "unknown" until the user asks for a check
   (links.recheck, set by views/app/net/00-live.js).
   The card opens on hover and on focus; Tab or ArrowDown enter it, Esc closes it. It is a child of <body>: never clipped. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const links = (XN.links = {});
    const OPEN_MS = 350;
    const CLOSE_MS = 200;
    const ARCHIVE = /^https?:\/\/web\.archive\.(?:org|example)\/web\/(\d{4,14})[a-z_]*\/(.+)$/i;
    const TAG_KIND = { ok: "ok", redirect: "accent", slow: "warn", gone: "danger", dead: "danger", archived: "warn", unknown: "accent" };
    const CODE = { ok: 200, redirect: 301, slow: 200, gone: 404, dead: 0 };
    const fixtures = {};
    let current = null; // the open card: {anchor, root, el, close()}

    /* ---------- Simulated check ---------- */
    function stampDate(stamp) { return stamp.slice(0, 4) + "-" + (stamp.slice(4, 6) || "01") + "-" + (stamp.slice(6, 8) || "01"); }
    function pad(n) { return (n < 10 ? "0" : "") + n; }
    function snapshotOf(url, stamp) { return { stamp: stamp, date: stampDate(stamp), url: "https://web.archive.org/web/" + stamp + "/" + url }; }
    function bare(url) { return String(url).replace(/^[a-z]+:\/\//i, "").replace(/\/+$/, ""); }
    function titleOf(url) {
        const parts = bare(url).split(/[?#]/)[0].split("/").filter(Boolean);
        const host = parts[0] || url;
        const words = parts.slice(1).filter(function (p) { return !/^\d+$/.test(p); }).pop();
        if (!words) { return host; }
        const text = words.replace(/\.[a-z0-9]{2,5}$/i, "").replace(/[-_+]+/g, " ");
        return text.charAt(0).toUpperCase() + text.slice(1) + " - " + host;
    }
    function rollState(roll) {
        if (roll < 62) { return "ok"; }
        if (roll < 74) { return "redirect"; }
        if (roll < 82) { return "slow"; }
        return roll < 92 ? "gone" : "dead";
    }
    links.fixture = function (url, data) { fixtures[url] = data; };
    links.check = function (url) {
        const text = String(url || "").trim();
        const own = ARCHIVE.exec(text);
        const fix = fixtures[text] || {};
        const rnd = XN.util.rng("link:" + text);
        const roll = Math.floor(rnd() * 100);
        const state = own ? "ok" : (fix.state || rollState(roll));
        const age = 40 + Math.floor(rnd() * 700);
        const taken = XN.util.addDays(XN.util.today(), -age).replace(/-/g, "");
        const stamp = taken + pad(Math.floor(rnd() * 24)) + pad(Math.floor(rnd() * 60)) + pad(Math.floor(rnd() * 60));
        const has = rnd() < 0.75;
        let snapshot = null;
        if (own) { snapshot = { stamp: own[1], date: stampDate(own[1]), url: text }; }
        else if (fix.snapshot !== undefined) { snapshot = fix.snapshot ? snapshotOf(text, String(fix.snapshot)) : null; }
        else if (has) { snapshot = snapshotOf(text, stamp); }
        const broken = state === "gone" || state === "dead";
        const status = own || (broken && snapshot) ? "archived" : state;
        let finalUrl = null;
        if (state === "redirect") { finalUrl = fix.finalUrl || text.replace(/\/+$/, "").replace(/^(https?:\/\/[^/]+)/, "$1/new"); }
        let ms = fix.ms;
        if (ms === undefined) { ms = state === "slow" ? 6000 + Math.floor(rnd() * 20000) : 40 + Math.floor(rnd() * 400); }
        return {
            url: text, state: state, status: status, code: CODE[state], ms: ms, title: fix.title || titleOf(own ? own[2] : text), finalUrl: finalUrl, snapshot: snapshot,
            checked: XN.util.addDays(XN.util.today(), -Math.floor(rnd() * 14)), href: status === "archived" && snapshot ? snapshot.url : text,
        };
    };
    links.best = function (url) { return links.check(url).href; };
    function describe(info) {
        if (info.status === "archived") { return XN.t(info.state === "ok" ? "link.desc.snapshot" : "link.desc.archived"); }
        const text = XN.t("link.desc." + info.state, { code: info.code, ms: info.ms });
        return (info.state === "gone" || info.state === "dead") ? text + " " + XN.t("link.no_snapshot") : text;
    }
    function stateTag(info) { return h("span.tag." + TAG_KIND[info.status] + ".xl-tag", { "data-state": info.status }, XN.t("link.state." + info.status)); }

    /* ---------- Preview card ---------- */
    function row(label, value, copy) {
        return h("div.xl-row", h("span.xl-k", label), h("span.xl-v", value), copy ? ui.copyButton(copy, label) : h("span"));
    }
    function buildCard(info, opts, id) {
        const shot = info.snapshot;
        const rows = [
            info.checked ? row(XN.t("link.checked"), XN.i18n.date(info.checked)) : null,
            shot && shot.date ? row(XN.t("link.snapshot"), XN.i18n.date(shot.date)) : null,
            row(XN.t("link.url"), info.url, info.url),
            info.finalUrl ? row(XN.t("link.final"), info.finalUrl, info.finalUrl) : null,
            shot && shot.url !== info.url ? row(XN.t("link.archive_url"), shot.url, shot.url) : null,
        ];
        const replace = opts.onReplace && info.status === "archived" && shot.url !== info.url
            ? h("button.btn.sm", { type: "button", onclick: function () { close(); opts.onReplace(shot.url); } }, XN.icon("archive"), XN.t("link.use_archive")) : null;
        const recheck = links.recheck ? h("button.btn.sm", { type: "button", onclick: function () { close(); links.recheck(info.url); } }, XN.icon("globe"), XN.t("link.check_now")) : null;
        return h("div.xl-card", { id: id, role: "dialog", "aria-label": XN.t("link.preview", { url: info.url }) },
            h("div.xl-head", stateTag(info), h("b.xl-title", opts.title || info.title)),
            h("p.xl-desc", describe(info)), rows, replace, recheck,
            h("div.xl-foot", links.recheck ? null : h("span", XN.t("link.simulated")), h("span", XN.t("link.hint"))));
    }
    function close() {
        if (!current) { return; }
        const c = current;
        current = null;
        c.el.remove();
        c.anchor.setAttribute("aria-expanded", "false");
    }
    function inside(node) { return !!current && !!node && (current.root.contains(node) || current.el.contains(node)); }

    function open(root, anchor, info, opts) {
        if (current && current.anchor === anchor) { return current; }
        close();
        const el = buildCard(info, opts, XN.util.uid("xl"));
        document.body.appendChild(el);
        current = { root: root, anchor: anchor, el: el, timer: null };
        anchor.setAttribute("aria-expanded", "true");
        if (window.innerHeight && ui.placeMenu) { ui.placeMenu(el, anchor); }
        el.addEventListener("keydown", function (ev) { inCard(ev, anchor); });
        el.addEventListener("focusout", leaveSoon);
        el.addEventListener("mouseenter", stay);
        el.addEventListener("mouseleave", leaveSoon);
        return current;
    }
    function stay() { if (current && current.timer) { clearTimeout(current.timer); current.timer = null; } }
    /* closes once neither the link nor the card holds the focus or the pointer */
    function leaveSoon() {
        if (!current) { return; }
        stay();
        const mine = current;
        mine.timer = setTimeout(function () {
            if (current === mine && !inside(document.activeElement)) { close(); }
        }, CLOSE_MS);
    }
    function buttons() { return current ? Array.prototype.slice.call(current.el.querySelectorAll("button")) : []; }
    /* back to the link without opening the card again */
    function back(anchor) {
        close();
        anchor.__quiet = true;
        anchor.focus();
        anchor.__quiet = false;
    }
    function inCard(ev, anchor) {
        const list = buttons();
        const at = list.indexOf(document.activeElement);
        if (ev.key === "Tab") {
            const to = at + (ev.shiftKey ? -1 : 1);
            if (to >= 0 && to < list.length) { ev.preventDefault(); list[to].focus(); return; }
            /* out of the card: Shift+Tab stops on the link, Tab goes on from it */
            if (ev.shiftKey) { ev.preventDefault(); }
            back(anchor);
            return;
        }
        if (ev.key === "ArrowDown" || ev.key === "ArrowUp") {
            ev.preventDefault();
            list[(at + (ev.key === "ArrowDown" ? 1 : list.length - 1)) % list.length].focus();
        }
    }
    /* Esc closes the card first, before the drawer / modal behind it hears it (registered at load, so it runs first) */
    document.addEventListener("keydown", function (ev) {
        if (ev.key !== "Escape" || !current) { return; }
        const anchor = current.anchor;
        if (current.el.contains(document.activeElement)) { back(anchor); } else { close(); }
        ev.preventDefault();
        ev.stopImmediatePropagation();
    }, true);
    document.addEventListener("mousedown", function (ev) { if (current && !inside(ev.target)) { close(); } }, true);
    XN.bus.on("route", close);
    if (window.addEventListener) { window.addEventListener("resize", close); }

    /* ---------- The component ---------- */
    ui.link = function (url, opts) {
        opts = opts || {};
        const text = String(url || "").trim();
        if (!text) { return h("span.muted", "-"); }
        /* a link inside the application */
        if (text.charAt(0) === "#") { return h("a.xl-a", { href: text }, opts.label || text); }
        const info = links.check(text);
        const label = opts.label || bare(text);
        let hover = null;
        const anchor = h("a.xl-a", { role: "link", tabindex: "0", "data-url": info.url, "data-href": info.href, "aria-expanded": "false", "aria-haspopup": "dialog",
            "aria-label": label + " (" + XN.t("link.state." + info.status) + ")" }, XN.icon(info.status === "archived" ? "archive" : "external"), h("span.xl-text", label));
        const tag = opts.tag === false || (opts.quietOk && (info.status === "ok" || info.status === "unknown")) ? null : stateTag(info);
        const root = h("span.xl", anchor, tag);

        function follow(ev) {
            if (ev) { ev.preventDefault(); ev.stopPropagation(); }
            ui.toast(XN.t("ui.external_blocked", { url: info.href }), info.status === "gone" || info.status === "dead" ? "warn" : undefined);
        }
        anchor.addEventListener("click", follow);
        anchor.addEventListener("focus", function () { if (!anchor.__quiet) { open(root, anchor, info, opts); } });
        anchor.addEventListener("blur", leaveSoon);
        anchor.addEventListener("keydown", function (ev) {
            if (ev.key === "Enter") { follow(ev); return; }
            const enter = ev.key === "ArrowDown" || (ev.key === "Tab" && !ev.shiftKey && !!current && current.anchor === anchor);
            if (!enter) { return; }
            ev.preventDefault();
            ev.stopPropagation();
            open(root, anchor, info, opts);
            const first = buttons()[0];
            if (first) { first.focus(); }
        });
        root.addEventListener("mouseenter", function () {
            if (current && current.anchor === anchor) { stay(); return; }
            hover = setTimeout(function () { if (anchor.isConnected !== false) { open(root, anchor, info, opts); } }, OPEN_MS);
        });
        root.addEventListener("mouseleave", function () {
            clearTimeout(hover);
            if (current && current.anchor === anchor) { leaveSoon(); }
        });
        return root;
    };
})();
