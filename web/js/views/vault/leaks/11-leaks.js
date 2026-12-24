/* xnote POC - Vault password audit model: the lists (enabled, size, update), the check of one password, the audit of every entry
   (on unlock, on a change, on a schedule, by hand), the summary, the log of the range requests. Namespace: XN.vault.leaks.
   Nothing is stored in the browser. A result never holds the password: the list words that matched are masked (see 00-leaks.js).
   The route and the "Pwned Passwords" switch are the shared ones (XN.net, see Sources and network): nothing is duplicated here. */
(function () {
    "use strict";

    const XN = window.XN;
    const vault = XN.vault;
    const L = vault.logic;
    const K = XN.vaultLeaks;
    const D = XN.vaultLists;
    const lk = (vault.leaks = {});

    const NET_ID = "pwned-passwords";
    lk.SCHEDULES = ["off", "minute", "hourly", "daily", "weekly"];
    lk.EVERY = { minute: 60, hourly: 3600, daily: 86400, weekly: 604800 }; // seconds
    lk.WEAK_BELOW = 55;

    /* ---------- Lists ---------- */
    lk.lists = D.lists.map(function (l) {
        return Object.assign({}, l, { enabled: true, words: l.words.slice() });
    });
    lk.list = function (id) { return lk.lists.filter(function (l) { return l.id === id; })[0] || null; };
    const net = function () { return XN.net; };
    /* the range API follows the shared Sources and network switch (off by default, and never on a base that forbids the network) */
    lk.hibpOn = function () { return !!(net() && net().enabled(NET_ID) && net().allowed().ok); };
    lk.isOn = function (list) { return list.kind === "range" ? lk.hibpOn() : list.enabled; };
    lk.setOn = function (list, on) {
        if (list.kind === "range") { net().setEnabled(NET_ID, on); } else { list.enabled = !!on; }
        lk.invalidate();
    };
    lk.effective = function () { return lk.lists.map(function (l) { return Object.assign({}, l, { enabled: lk.isOn(l) }); }); };
    lk.size = function (list) { return list.words.length; };
    lk.addWord = function (word) {
        const w = String(word || "").trim().toLowerCase();
        const custom = lk.list("custom");
        if (w.length < 3) { return "short"; }
        if (custom.words.indexOf(w) >= 0) { return "dup"; }
        custom.words.push(w);
        custom.updated = XN.util.today();
        lk.invalidate();
        return "ok";
    };
    lk.removeWord = function (word) {
        const custom = lk.list("custom");
        custom.words = custom.words.filter(function (w) { return w !== word; });
        lk.invalidate();
    };
    /* "update now": simulated, nothing is downloaded; a network list goes through the shared route and policy */
    lk.updateNow = function (list) {
        const name = XN.i18n.pick(list.name);
        if (list.host && list.id !== "patterns") {
            if (!net() || !net().allowed().ok) { XN.ui.toast(XN.t("vault.lk.src.update_blocked", { name: name }), "warn"); return false; }
            list.updated = XN.util.today();
            XN.ui.toast(XN.t("vault.lk.src.update_net", { name: name, route: XN.t("app.src.route." + net().route()) }));
        } else {
            list.updated = XN.util.today();
            XN.ui.toast(XN.t("vault.lk.src.updated_toast", { name: name }));
        }
        return true;
    };

    /* ---------- Log of what left the device (the range requests) ---------- */
    lk.requests = [];
    function logRequest(hibp) {
        lk.requests.unshift({ prefix: hibp.prefix, n: hibp.returned, route: net().route(), at: vault.now() });
        if (lk.requests.length > 12) { lk.requests.length = 12; }
    }

    /* ---------- Check one password ---------- */
    lk.ctxFor = function (entry) {
        return { lists: lk.effective(), hibp: lk.hibpOn(), reused: entry ? vault.reusedWith(entry).length : 0, ageDays: entry ? L.daysBetween(entry.updated, XN.util.today()) : 0 };
    };
    /* the live check of a typed password: the full result, with the words (it is what the user typed, nothing is kept) */
    lk.check = function (password, entry) {
        const r = K.check(password, lk.ctxFor(entry));
        if (r.hibp) { logRequest(r.hibp); }
        return r;
    };
    /* the stored check of an entry: unseal, compare, zero, keep the masked verdict only */
    lk.checkEntry = function (entry) {
        const f = vault.field(entry, "password");
        if (!f || !f.sealed) { return null; } // a value kept by the server (f.remote) is not fetched to be checked
        const bytes = vault.readField(f);
        let text = vault.decode(bytes);
        vault.zero(bytes);
        const r = K.redact(lk.check(text, entry));
        text = "";
        return r;
    };

    /* ---------- Audit of every entry ---------- */
    lk.results = {};
    lk.summary = null;
    lk.lastRun = null;
    lk.schedule = "daily";
    function hasNear(r) { return r.matches.some(function (m) { return m.kind === "normalized" || m.kind === "near" || m.kind === "embedded"; }); }
    lk.classify = function (r) {
        return { leaked: !!r.leaked, common: !r.leaked && !!r.common, near: !r.leaked && !r.common && hasNear(r), reused: r.reused > 0, weak: r.score < lk.WEAK_BELOW };
    };
    function summarize() {
        const s = { checked: 0, leaked: 0, common: 0, near: 0, reused: 0, weak: 0, bad: 0, ids: { leaked: [], common: [], near: [], reused: [], weak: [] } };
        Object.keys(lk.results).forEach(function (id) {
            const c = lk.classify(lk.results[id]);
            s.checked += 1;
            ["leaked", "common", "near", "reused", "weak"].forEach(function (k) { if (c[k]) { s[k] += 1; s.ids[k].push(id); } });
            if (c.leaked || c.common || c.near || c.reused || c.weak) { s.bad += 1; }
        });
        return s;
    }
    lk.run = function (reason) {
        const out = {};
        vault.data().entries.forEach(function (e) {
            const r = lk.checkEntry(e);
            if (r) { out[e.id] = r; }
        });
        lk.results = out;
        lk.summary = summarize();
        lk.lastRun = { at: vault.now(), reason: reason || "manual" };
        XN.bus.emit("vault:leaks", { reason: lk.lastRun.reason });
        return lk.summary;
    };
    /* the first view that needs the audit runs it once */
    lk.ensure = function () { if (!lk.lastRun) { lk.run("boot"); } };
    /* a list or a switch changed: the verdicts are computed again at once */
    lk.invalidate = function () { lk.run("change"); };
    lk.result = function (id) { lk.ensure(); return lk.results[id] || null; };
    lk.flagOf = function (id) {
        const r = lk.lastRun ? lk.results[id] : null;
        if (!r) { return null; }
        const c = lk.classify(r);
        if (c.leaked || c.common) { return { kind: "leaked", cls: "warn" }; }
        if (c.near) { return { kind: "near", cls: "accent" }; }
        return null;
    };
    /* entries of a filter ("all" or a summary key), nearest to a problem first (lowest score) */
    lk.entriesFor = function (filter) {
        lk.ensure();
        return vault.data().entries.filter(function (e) {
            const r = lk.results[e.id];
            return r && (filter === "all" || lk.classify(r)[filter]);
        }).sort(function (a, b) { return lk.results[a.id].score - lk.results[b.id].score || a.title.localeCompare(b.title); });
    };
    lk.nextIn = function () {
        if (lk.schedule === "off" || !lk.lastRun) { return null; }
        return Math.max(0, lk.EVERY[lk.schedule] - (vault.now() - lk.lastRun.at) / 1000);
    };
    /* seconds as h:mm:ss (a day is 24:00:00) */
    lk.clock = function (sec) {
        const n = Math.ceil(sec);
        return Math.floor(n / 3600) + ":" + L.pad(Math.floor((n % 3600) / 60), 2) + ":" + L.pad(n % 60, 2);
    };
    lk.when = function (at) { return new Date(at).toISOString().slice(11, 16) + " UTC"; };

    /* ---------- Automatic runs ---------- */
    XN.bus.on("vault:unlock", function () { lk.run("unlock"); });
    let pending = null;
    XN.bus.on("data", function (ev) {
        if (!ev || ev.mode !== "vault") { return; }
        clearTimeout(pending);
        pending = setTimeout(function () { lk.run("change"); }, 60);
    });
    setInterval(function () {
        if (vault.isLocked() || XN.state.get("mode") !== "vault" || lk.schedule === "off") { return; }
        const left = lk.nextIn();
        if (left !== null && left <= 0) { lk.run("schedule"); }
    }, 5000);

    /* ---------- Palette ---------- */
    XN.palette.addAction("vault", function (query) {
        const q = XN.search.core.fold(query);
        const out = [];
        if (/(leak|fuite|breach|pwned|divulg|audit|mots? de passe)/.test(q)) {
            out.push({ title: XN.t("vault.lk.run"), icon: "refresh", meta: XN.t("vault.nav.leaks"), run: function () {
                const s = lk.run("manual");
                XN.ui.toast(XN.t("vault.lk.ran", { n: s.checked, bad: s.bad }));
            } });
            out.push({ title: XN.t("vault.nav.leaks"), icon: "shield", meta: XN.t("vault.lk.link_help"), run: function () { XN.router.go(XN.router.href("vault.leaks")); } });
        }
        return out;
    });
})();
