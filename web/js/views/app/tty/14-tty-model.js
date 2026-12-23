/* xnote POC - application screens: the text of the --tty preview (Phase 3). It builds, as plain text lines in a fixed-width frame
   (box-drawing characters, key hints at the bottom), what `xnote --tty` would draw for the same screens: picker, passphrase prompt,
   home of each mode, search, settings, wipe / countdown / neutral page, and a "limited in --tty" line where a view cannot exist.
   Nothing is copied: every line is read from the registries and the data objects of the GUI (XN.data, XN.search, app.settingsOf,
   app.baseLabels, app.wipe state...). DOM-free (15-tty.js draws it), so tests/app/app.test.js can read it. */
(function () {
    "use strict";

    const XN = window.XN;
    const app = XN.app;
    const session = app.session;

    const tty = (app.tty = { cols: 100, rows: 30 });
    tty.setSize = function (cols, rows) { tty.cols = cols; tty.rows = rows; };

    /* ---------- Text tools (code points, no layout engine) ---------- */
    function chars(s) { return Array.from(String(s)); }
    function len(s) { return chars(s).length; }
    function fit(s, n) {
        const c = chars(s);
        if (c.length > n) { return c.slice(0, Math.max(0, n - 1)).join("") + "…"; }
        return c.join("") + " ".repeat(n - c.length);
    }
    function rep(ch, n) { return n > 0 ? ch.repeat(n) : ""; }
    function wrap(text, n) {
        const out = [];
        String(text).split("\n").forEach(function (para) {
            let line = "";
            para.split(/\s+/).filter(Boolean).forEach(function (w) {
                if (line && len(line) + 1 + len(w) > n) { out.push(line); line = w; } else { line = line ? line + " " + w : w; }
            });
            out.push(line);
        });
        return out;
    }
    const t = function (key, vars) { return XN.t(key, vars); };
    const MASK = "••••••";
    const LEVEL = function (b) { return XN.i18n.has("level." + b.level) ? t("level." + b.level) : b.level; };
    function bar(used, max) { return "[" + rep("■", used) + rep("□", Math.max(0, max - used)) + "]"; }
    function rule(label) { const l = "── " + label + " "; return l + rep("─", Math.max(2, tty.cols - 4 - len(l))); }
    function key(k, label) { return "[" + k + "] " + label; }
    /* data blocks of the rich (canvas) rendering: 15a-tty-blocks.js draws them; the text frame never reads them */
    function head3(text) { return { k: "h", level: 3, text: text, gap: 0 }; }
    function stat(label, value, tone, sub) { return { label: label, value: value, tone: tone, sub: sub }; }
    const state = function (n, max) { return max ? n / max : 0; };

    /* ---------- The frame: ┌─ title ──── info ─┐ / body / ├────┤ / key hints / └────┘ ---------- */
    tty.frame = function (screen) {
        const cols = tty.cols;
        const inner = cols - 2;
        const cw = inner - 2;
        if (screen.bare) {
            /* a page that must not look like xnote (the neutral page): no frame, no title, no key hints */
            return screen.body.slice(0, tty.rows).map(function (l) { return fit(l, cols).replace(/\s+$/, ""); }).join("\n");
        }
        const title = " " + (screen.title || t("tty.title")) + " ";
        const info = screen.info ? " " + screen.info + " " : "";
        const fill = Math.max(1, inner - 1 - len(title) - len(info) - 1);
        const top = "┌─" + title + rep("─", fill) + info + "─┐";
        const room = tty.rows - 4;
        /* a line longer than the screen is wrapped on its words, keeping its indent */
        let body = [];
        screen.body.forEach(function (l) {
            if (len(l) <= cw) { body.push(l); return; }
            const indent = (/^\s*/.exec(l) || [""])[0];
            /* the first line uses the whole width after its indent; the continuation lines are indented 2 more, so they wrap 2 narrower */
            const text = l.trim();
            const first = wrap(text, cw - len(indent))[0];
            body.push(indent + first);
            const rest = text.slice(first.length).trim();
            if (rest) { wrap(rest, cw - len(indent) - 2).forEach(function (w) { body.push(indent + "  " + w); }); }
        });
        if (body.length > room) { const more = body.length - (room - 1); body = body.slice(0, room - 1); body.push(t("tty.more", { n: more })); }
        while (body.length < room) { body.push(""); }
        const row = function (s) { return "│ " + fit(s, cw) + " │"; };
        const keys = (screen.keys || []).join("   ");
        return [top].concat(body.map(row), ["├" + rep("─", inner) + "┤", row(keys), "└" + rep("─", inner) + "┘"]).join("\n");
    };

    /* ---------- Screens: each returns {title?, info?, body: [lines], keys: [hints], bare?} ---------- */
    function header() {
        const base = app.currentBase();
        return app.label(base) + " · " + XN.t("mode." + base.mode);
    }
    function common() { return [key("F1", t("tty.k.help")), key("/", t("tty.k.search")), key("q", t("tty.k.quit"))]; }

    /* picker: the same labels as the GUI (app.baseLabels): a restricted base is listed under its alias or display name, never its real name */
    tty.picker = function (opts) {
        opts = opts || {};
        const inst = app.install();
        const labels = app.baseLabels(inst.bases);
        const body = [t("app.picker.title") + " · " + inst.path, ""];
        const gone = inst.bases.filter(function (b) { return session.destroyed[b.id]; });
        const shown = inst.bases.filter(function (b) { return !session.destroyed[b.id] && !(session.removed && session.removed[b.id]); });
        shown.forEach(function (b, i) {
            const on = (opts.sel || 0) === i;
            const num = String(i + 1);
            if (app.isEncrypted(b)) {
                const used = session.failures[b.id] !== undefined ? session.failures[b.id] : b.failures || 0;
                const max = app.settingsOf(b).prot.maxFailures;
                const mark = app.hasClearLabel(b) ? "  (" + t("app.clear.short") + ")" : "";
                body.push((on ? "▸ " : "  ") + "[" + num + "] " + labels[b.id] + mark);
                body.push("      " + t("tty.picker.state.locked") + " · " + LEVEL(b) + (b.alias && b.display ? " · " + t("app.picker.alias", { alias: b.alias }) : "") + (used > 0 ? " · " + t("app.picker.fails", { used: used, max: max }) : ""));
            } else {
                body.push((on ? "▸ " : "  ") + "[" + num + "] " + b.name);
                body.push("      " + t("tty.picker.state.open") + " · " + LEVEL(b) + " · " + app.modeName(b.mode) + " · " + b.size + " · " + t("app.picker.opened", { date: XN.i18n.date(b.opened, "short") }));
            }
        });
        if (gone.length) { body.push(t("tty.picker.gone", { n: gone.length })); }
        body.push("", t("app.picker.hidden") + ".", t("app.picker.legend_locked"));
        const keys = [key("↑↓", t("tty.k.select")), key("Enter", t("tty.k.open")), key("s", t("tty.k.settings"))].concat(gone.length ? [key("r", t("tty.k.restore"))] : [], [key("q", t("tty.k.quit"))]);
        const rows = shown.map(function (b, i) {
            const enc = app.isEncrypted(b);
            const used = session.failures[b.id] !== undefined ? session.failures[b.id] : b.failures || 0;
            return [String(i + 1), enc ? labels[b.id] + (app.hasClearLabel(b) ? " (" + t("app.clear.short") + ")" : "") : b.name, enc ? t("tty.picker.state.locked") : t("tty.picker.state.open"), LEVEL(b),
                enc ? (b.alias && b.display ? t("app.picker.alias", { alias: b.alias }) : "") + (used > 0 ? (b.alias && b.display ? " · " : "") + t("app.picker.fails", { used: used, max: app.settingsOf(b).prot.maxFailures }) : "") : app.modeName(b.mode) + " · " + b.size + " · " + t("app.picker.opened", { date: XN.i18n.date(b.opened, "short") })];
        });
        const blocks = [head3(t("app.picker.title") + " · " + inst.path), { k: "gap", n: 1 },
            { k: "table", title: inst.name || inst.path, sel: opts.sel || 0, cols: [{ h: "#" }, { h: t("tty.col.base"), grow: true }, { h: t("tty.col.state"), tone: function (v) { return v === t("tty.picker.state.open") ? "ok" : "warn"; } }, { h: t("tty.col.level") }, { h: t("tty.col.info") }], rows: rows }];
        if (gone.length) { blocks.push({ k: "callout", kind: "warn", title: t("tty.alert"), text: t("tty.picker.gone", { n: gone.length }) }); }
        blocks.push({ k: "p", text: t("app.picker.hidden") + ". " + t("app.picker.legend_locked"), tone: "muted" });
        return { info: inst.name || inst.path, body: body, keys: keys, count: shown.length, blocks: blocks };
    };

    /* passphrase prompt with the failures counter. `typed` = number of characters typed so far (never shown). */
    tty.passphrase = function (prompt, typed) {
        const base = prompt.base;
        const used = session.failures[base.id] || 0;
        const body = [t("app.pass.title", { name: app.label(base) }), "", t("app.pass.lead"), "",
            t("tty.pass.prompt") + ": " + rep("*", typed || 0) + "█", "",
            t("tty.pass.counter") + " " + bar(used, prompt.max) + " " + t("app.pass.attempts", { used: used, max: prompt.max })];
        if (prompt.msg) { body.push((prompt.level === "danger" ? "!! " : "! ") + prompt.msg); }
        body.push("", base.demoPass ? t("app.pass.hint_own") : t("app.pass.hint", { pass: app.DEMO.pass, duress: app.DEMO.duress }));
        const blocks = [head3(t("app.pass.title", { name: app.label(base) })), { k: "p", text: t("app.pass.lead"), tone: "muted" }, { k: "gap" },
            { k: "input", label: t("tty.pass.prompt"), text: rep("•", typed || 0), hint: "Enter" },
            { k: "bar", label: t("tty.pass.counter"), frac: state(used, prompt.max), kind: used ? "danger" : "ok", text: t("app.pass.attempts", { used: used, max: prompt.max }) }];
        if (prompt.msg) { blocks.push({ k: "callout", kind: prompt.level === "danger" ? "danger" : "warn", title: t("tty.alert"), text: prompt.msg }); }
        blocks.push({ k: "p", text: base.demoPass ? t("app.pass.hint_own") : t("app.pass.hint", { pass: app.DEMO.pass, duress: app.DEMO.duress }), tone: "muted" });
        return { info: app.label(base), body: body, keys: [key("Enter", t("tty.k.unlock")), key("Esc", t("tty.k.cancel"))], blocks: blocks };
    };

    /* failures countdown (the "N failures" scenario, run by itself) */
    tty.counting = function (c) {
        return { info: app.label(c.base), body: [t("app.countdown.title", { name: app.label(c.base) }), "", t("app.countdown.text", { max: c.max }), "",
            t("tty.pass.counter") + " " + bar(c.used, c.max) + " " + t("app.pass.attempts", { used: c.used, max: c.max }),
            c.used ? app.tn("app.pass.wrong", c.max - c.used) : t("app.countdown.start")], keys: [key("Esc", t("tty.k.cancel"))],
            blocks: [head3(t("app.countdown.title", { name: app.label(c.base) })), { k: "p", text: t("app.countdown.text", { max: c.max }), tone: "muted" }, { k: "gap" },
                { k: "bar", label: t("tty.pass.counter"), frac: state(c.used, c.max), kind: c.used ? "danger" : "ok", text: t("app.pass.attempts", { used: c.used, max: c.max }) },
                { k: "p", text: c.used ? app.tn("app.pass.wrong", c.max - c.used) : t("app.countdown.start") }] };
    };

    /* wipe screen, from the state the overlay hook publishes (app.shown) */
    tty.wipe = function (info) {
        const target = info.base;
        const list = [t("app.wipe.ram"), t("app.wipe.page"), t("app.wipe.clipboard")];
        if (info.reason === "destruct") { list.push(t("app.wipe.destroyed")); }
        const primary = info.again ? t("app.wipe.again") : info.reason === "destruct" ? t("app.wipe.back") : t("app.wipe.reconnect");
        const body = ["", "  ▓▓▓  " + t("app.wipe." + info.reason + ".title").toUpperCase() + "  ▓▓▓", ""]
            .concat(wrap(t("app.wipe." + info.reason + ".text", { name: app.label(target) }), tty.cols - 8), [""],
                list.map(function (l) { return "  ✓ " + l; }), ["", "  " + t("tty.wipe.simulated")]);
        return { info: app.label(target), body: body, keys: [key("Enter", primary)].concat(info.again ? [key("b", t("tty.k.bases"))] : []),
            blocks: [{ k: "gap" }, { k: "callout", kind: "danger", title: t("app.wipe." + info.reason + ".title").toUpperCase(), text: t("app.wipe." + info.reason + ".text", { name: app.label(target) }) },
                { k: "checks", items: list.map(function (l) { return { on: true, text: l }; }) }, { k: "gap" }, { k: "p", text: t("tty.wipe.simulated"), tone: "muted" }] };
    };

    /* neutral page after the panic key: an ordinary missing page, nothing says xnote (no frame, no hints) */
    tty.neutral = function () {
        return { bare: true, body: ["", "404 Not Found", "", t("app.neutral.text"), "", rep("─", 60), "Apache/2.4.58 (Fedora) Server at localhost Port 80"] };
    };

    /* server lost: a banner above whatever screen is shown */
    tty.heartbeatBlocks = function (hb) {
        const left = Math.round((hb.max - hb.misses) * hb.every / 1000);
        return [{ k: "callout", kind: "danger", title: t("tty.hb.banner"), text: t("app.hb.line", { n: hb.misses, max: hb.max, s: left }) }, { k: "bar", label: t("tty.pass.counter"), frac: state(hb.misses, hb.max), kind: "danger", text: hb.misses + "/" + hb.max }];
    };
    tty.heartbeat = function (hb) {
        const left = Math.round((hb.max - hb.misses) * hb.every / 1000);
        return ["!! " + t("tty.hb.banner") + " " + bar(hb.misses, hb.max), "   " + t("app.hb.line", { n: hb.misses, max: hb.max, s: left }), ""];
    };

    /* a dialog of the GUI (closed notice, sensitive base refused...): its title and text, as it would be printed */
    tty.dialog = function (info) {
        const body = [info.title, ""].concat(wrap(info.text, tty.cols - 6));
        return { body: body, keys: (info.buttons || []).map(function (b, i) { return key(i === 0 && info.buttons.length > 1 ? "Esc" : "Enter", b); }).slice(0, 3),
            blocks: [head3(info.title || t("tty.dialog")), { k: "gap" }, { k: "callout", kind: "info", title: t("tty.note"), text: String(info.text).split("\n") }] };
    };

    /* ---------- Home of each mode ---------- */
    function profilerHome() {
        const d = XN.data.get("profiler");
        const pr = XN.profiler;
        const types = {};
        d.entities.forEach(function (e) { types[e.type] = (types[e.type] || 0) + 1; });
        const person = pr.person();
        const body = [d.base.name, t("tty.home.counts", { e: d.entities.length, r: d.relations.length, t: d.timeline.length, s: d.sources.length }), "",
            rule(t("pr.home.by_kind")), Object.keys(types).map(function (k) { return pr.typeLabel(k) + " " + types[k]; }).join(" · "), "",
            rule(t("tty.home.person")), person.name + " — " + pr.pick(person.summary), "",
            rule(t("tty.home.changes"))];
        pr.lib.recentChanges(d, 6).forEach(function (c) {
            body.push("  " + c.entity.name + " · " + pr.keyLabel(c.row.key) + ": " + pr.pick(c.row.value) + "  (" + pr.date(c.row.date) + ")");
        });
        const months = {};
        d.timeline.forEach(function (x) { const m = String(x.date).slice(0, 4); months[m] = (months[m] || 0) + 1; });
        const series = Object.keys(months).sort().map(function (m) { return months[m]; });
        const blocks = [{ k: "stats", items: [stat(t("tty.stat.entities"), d.entities.length), stat(t("tty.stat.relations"), d.relations.length), stat(t("tty.stat.events"), d.timeline.length), stat(t("tty.stat.sources"), d.sources.length)] }, { k: "gap" },
            { k: "hbars", title: t("tty.home.by_kind"), rows: Object.keys(types).map(function (k) { return { label: pr.typeLabel(k), value: types[k] }; }) },
            { k: "person", name: person.name, summary: pr.pick(person.summary), rows: [[t("tty.home.person"), person.name], [t("tty.col.date"), person.born || "-"], [t("tty.col.info"), (person.tags || []).join(", ") || "-"]] },
            { k: "spark", title: t("tty.home.activity"), rows: [{ label: t("tty.stat.events"), data: series.length > 4 ? series : [3, 5, 4, 8, 6, 9, 7, 11, 10], unit: "", tone: "accent" }] },
            { k: "table", title: t("tty.home.changes"), cols: [{ h: t("tty.col.entity"), grow: true }, { h: t("tty.col.field") }, { h: t("tty.col.value"), grow: true }, { h: t("tty.col.date") }],
                rows: pr.lib.recentChanges(d, 6).map(function (c) { return [c.entity.name, pr.keyLabel(c.row.key), pr.pick(c.row.value), pr.date(c.row.date)]; }) }];
        return { info: header(), body: body, keys: [key("e", XN.t("pr.home.entities")), key("g", XN.t("pr.nav.graph"))].concat(common(), [key("b", t("tty.k.bases"))]), blocks: blocks };
    }
    function notebookHome() {
        const d = XN.store.data("notebook");
        const nb = XN.notebook;
        const open = d.tasks.filter(function (x) { return !x.done; });
        const due = open.filter(function (x) { const s = nb.taskState(x); return s === "overdue" || s === "today"; });
        const recent = d.pages.slice().sort(function (a, b) { return a.updated < b.updated ? 1 : -1; }).slice(0, 8);
        const body = [d.base.name, t("tty.home.pages") + " " + d.pages.length + " · " + t("nb.home.open_tasks") + " " + open.length, "",
            rule(t("tty.home.tasks"))];
        if (!due.length) { body.push("  " + t("nb.home.nothing_due")); }
        due.forEach(function (x) { body.push("  [ ] " + x.title + "  (" + t("nb.task.state." + nb.taskState(x)) + ")"); });
        body.push("", rule(t("tty.home.pages")));
        recent.forEach(function (p) { body.push("  " + p.title + "  — " + p.folder + " · " + XN.i18n.date(p.updated, "short")); });
        const perDay = {};
        d.pages.forEach(function (pg) { perDay[pg.updated] = (perDay[pg.updated] || 0) + 1; });
        const days = Object.keys(perDay).sort().map(function (k) { return perDay[k]; });
        const blocks = [{ k: "stats", items: [stat(t("tty.stat.pages"), d.pages.length), stat(t("tty.stat.tasks"), open.length, due.length ? "warn" : "ok", due.length + " " + t("nb.task.state.today").toLowerCase()), stat(t("tty.stat.media"), d.media.length), stat(t("tty.stat.bookmarks"), d.bookmarks.length)] }, { k: "gap" },
            due.length ? { k: "checks", items: due.map(function (x) { return { on: false, text: x.title + "  (" + t("nb.task.state." + nb.taskState(x)) + ")" }; }) } : { k: "p", text: t("tty.home.nothing"), tone: "muted" },
            { k: "h", level: 2, text: t("tty.home.pages") },
            { k: "table", cols: [{ h: t("tty.col.title"), grow: true }, { h: t("tty.col.folder") }, { h: t("tty.col.updated") }], rows: recent.map(function (pg) { return [pg.title, pg.folder, XN.i18n.date(pg.updated, "short")]; }) },
            { k: "row", items: [{ k: "chart", id: "heat", seed: d.base.name, title: t("tty.chart.heat") }, { k: "model", shape: "graph", nodes: Math.min(14, d.pages.length), seed: "nb", title: t("tty.model.graph") }] },
            { k: "spark", title: t("tty.home.activity"), rows: [{ label: t("tty.stat.pages"), data: days.length > 4 ? days : [2, 3, 1, 4, 3, 5, 2, 6], unit: "", tone: "accent" }] }];
        return { info: header(), body: body, keys: [key("p", t("tty.home.pages")), key("t", t("nb.nav.tasks"))].concat(common(), [key("b", t("tty.k.bases"))]), blocks: blocks };
    }
    function vaultHome() {
        const d = XN.data.get("vault");
        const v = XN.vault;
        const body = [d.base.name, t("tty.home.entries") + " " + d.entries.length + " · " + t("tty.home.masked"), "", rule(t("tty.home.entries"))];
        let clip = v.settings.clipSeconds;
        d.entries.slice(0, 12).forEach(function (e) {
            const pw = e.fields.filter(function (f) { return f.key === "password" && f.secret; })[0];
            body.push("  " + fit(e.title, 28) + " " + fit(e.user || v.typeLabel(e.type), 26) + (pw ? " " + MASK : ""));
            if (pw) { clip = v.clipSecondsFor(e.id); }
        });
        body.push("", t("tty.home.clip", { n: clip }));
        const weak = d.entries.filter(function (e) { return (e.strength || 0) <= 1; }).length;
        const levels = [0, 1, 2, 3, 4].map(function (n) { return { label: "★".repeat(n) || "·", value: d.entries.filter(function (e) { return (e.strength || 0) === n; }).length, tone: n <= 1 ? "danger" : n === 2 ? "warn" : "ok" }; });
        const blocks = [{ k: "stats", items: [stat(t("tty.stat.entries"), d.entries.length), stat(t("tty.stat.weak"), weak, weak ? "warn" : "ok"), stat(t("tty.stat.totp"), d.entries.filter(function (e) { return e.fields.some(function (f) { return /totp|otp/i.test(f.key); }); }).length)] }, { k: "gap" },
            { k: "table", title: t("tty.home.entries"), cols: [{ h: t("tty.col.title"), grow: true }, { h: t("tty.col.user"), grow: true }, { h: t("tty.col.secret") }, { h: t("tty.col.strength") }],
                rows: d.entries.slice(0, 10).map(function (e) { const pw = e.fields.filter(function (f) { return f.key === "password" && f.secret; })[0]; return [e.title, e.user || v.typeLabel(e.type), pw ? MASK : "", "★".repeat(e.strength || 0) || "·"]; }) },
            { k: "hbars", title: t("tty.home.strength"), rows: levels },
            { k: "bar", label: t("tty.home.clip_bar"), frac: 1, kind: "warn", live: { total: clip } },
            { k: "p", text: t("tty.home.masked"), tone: "muted" }];
        return { info: header(), body: body, keys: [key("c", t("tty.k.copy")), key("Enter", t("tty.k.open"))].concat(common(), [key("b", t("tty.k.bases"))]), blocks: blocks };
    }
    tty.home = function (mode) {
        return mode === "vault" ? vaultHome() : mode === "notebook" ? notebookHome() : profilerHome();
    };

    /* ---------- Search: the results of the real engine (XN.search.engine), grouped by section ---------- */
    tty.searchResults = function (q, mode) {
        const engine = XN.search.engine(mode || XN.state.get("mode"));
        const res = engine.query(q);
        const groups = [];
        res.results.forEach(function (r) {
            let g = groups.filter(function (x) { return x.section === r.doc.section; })[0];
            if (!g) { g = { section: r.doc.section, label: XN.i18n.has("search.section." + r.doc.section) ? t("search.section." + r.doc.section) : r.doc.section, items: [] }; groups.push(g); }
            g.items.push(r.doc);
        });
        return { query: q, groups: groups, total: res.results.length, engine: engine };
    };
    tty.search = function (q) {
        const mode = XN.state.get("mode");
        const body = [t("tty.search.prompt") + ": " + q + "█", ""];
        const found = q.trim() ? tty.searchResults(q, mode) : null;
        if (!found) {
            body.push(t("tty.search.hint"), "", t("search.stats", { docs: XN.search.engine(mode).size, terms: XN.search.engine(mode).vocabSize }));
        } else if (!found.total) {
            body.push(t("search.none"));
        } else {
            body.push(t("tty.search.count", { n: found.total }), "");
            found.groups.forEach(function (g) {
                body.push(rule(g.label + " " + g.items.length));
                g.items.slice(0, 4).forEach(function (doc) { body.push("  " + doc.title + (doc.meta ? "  — " + doc.meta : "")); });
                if (g.items.length > 4) { body.push("  … +" + (g.items.length - 4)); }
            });
        }
        const blocks = [{ k: "input", label: t("tty.search.prompt"), text: q }];
        if (!found) { blocks.push({ k: "p", text: t("tty.search.hint"), tone: "muted" }, { k: "p", text: t("search.stats", { docs: XN.search.engine(mode).size, terms: XN.search.engine(mode).vocabSize }), tone: "muted" }); } else if (!found.total) {
            blocks.push({ k: "callout", kind: "warn", title: t("tty.alert"), text: t("search.none") });
        } else {
            blocks.push({ k: "p", text: t("tty.search.count", { n: found.total }), bold: true });
            found.groups.forEach(function (g) {
                blocks.push({ k: "table", title: g.label + " " + g.items.length, cols: [{ h: t("tty.col.title"), grow: true }, { h: t("tty.col.info"), grow: true }], rows: g.items.slice(0, 4).map(function (doc) { return [doc.title, doc.meta || ""]; }) });
                if (g.items.length > 4) { blocks.push({ k: "p", text: "… +" + (g.items.length - 4), tone: "muted" }); }
            });
        }
        return { info: header(), body: body, keys: [key("Enter", t("tty.k.open")), key("Tab", t("tty.k.tab")), key("Esc", t("tty.k.back"))], blocks: blocks };
    };

    /* ---------- Settings: server, MCP mode, protections of the current base ---------- */
    tty.settings = function (base) {
        base = base || app.currentBase();
        const s = app.settingsOf(base);
        const onoff = function (v) { return v ? "[x]" : "[ ]"; };
        const p = s.prot;
        const body = [t("app.nav.settings") + " · " + app.label(base), "",
            rule(t("tty.set.server")),
            "  " + t("app.srv.mode") + ": " + t("app.srv.mode." + s.server.mode) + (s.server.mode === "off" ? "" : " · " + t("app.srv.running")),
            "  " + t("tty.set.devices", { n: s.server.devices.length }), "",
            rule(t("tty.set.mcp")),
            "  " + (s.mcp.enabled ? t("app.mcp.running") : t("app.mcp.stopped")) + " · " + t("app.mcp.col.mode") + ": " + s.mcp.mode,
            "    " + t("app.mcp.mode." + s.mcp.mode),
            "  " + t("tty.set.pending", { n: app.pendingProposals(base) }), "",
            rule(t("tty.set.prot")),
            "  " + onoff(p.panic) + " " + t("app.prot.panic") + "   " + onoff(p.usb) + " " + t("app.prot.usb"),
            "  " + onoff(p.serverLost) + " " + t("app.prot.server") + "   " + onoff(p.screenLock) + " " + t("app.prot.screen"),
            "  " + onoff(p.idle) + " " + t("tty.set.idle", { n: p.idleMin }),
            "  " + onoff(p.duress) + " " + t("tty.set.duress", { action: t(p.duressAction === "wipe" ? "tty.set.duress.wipe" : "tty.set.duress.decoy") }),
            "  " + t("tty.set.failures", { n: p.maxFailures })];
        const chk = function (v, text) { return { on: !!v, text: text }; };
        const blocks = [head3(t("app.nav.settings") + " · " + app.label(base)), { k: "gap" },
            { k: "kv", title: t("tty.set.server"), rows: [[t("app.srv.mode"), t("app.srv.mode." + s.server.mode) + (s.server.mode === "off" ? "" : " · " + t("app.srv.running")), s.server.mode === "off" ? "muted" : "ok"], [t("tty.stat.sources"), t("tty.set.devices", { n: s.server.devices.length })]] },
            { k: "kv", title: t("tty.set.mcp"), rows: [[t("app.mcp.col.mode"), s.mcp.mode + " · " + (s.mcp.enabled ? t("app.mcp.running") : t("app.mcp.stopped")), s.mcp.enabled ? "ok" : "muted"], [t("tty.note"), t("app.mcp.mode." + s.mcp.mode)], [t("tty.col.status"), t("tty.set.pending", { n: app.pendingProposals(base) })]] },
            { k: "h", level: 2, text: t("tty.set.prot") },
            { k: "checks", items: [chk(p.panic, t("app.prot.panic")), chk(p.usb, t("app.prot.usb")), chk(p.serverLost, t("app.prot.server")), chk(p.screenLock, t("app.prot.screen")), chk(p.idle, t("tty.set.idle", { n: p.idleMin })),
                chk(p.duress, t("tty.set.duress", { action: t(p.duressAction === "wipe" ? "tty.set.duress.wipe" : "tty.set.duress.decoy") }))] },
            { k: "bar", label: t("tty.set.prot"), frac: Math.min(1, p.maxFailures / 10), kind: p.maxFailures <= 3 ? "warn" : "ok", text: t("tty.set.failures", { n: p.maxFailures }), labelW: 18 }];
        return { info: app.label(base), body: body, keys: [key("h", t("tty.k.home")), key("b", t("tty.k.bases")), key("q", t("tty.k.quit"))], blocks: blocks };
    };

    /* ---------- Sources & network: lookups, findings inbox, web search, settings tab (the same XN.net / XN.profiler / XN.web objects as the GUI) ---------- */
    function routeLine() {
        const r = XN.net.route();
        const p = XN.net.proxy(r);
        return "  " + t("tty.net.route") + ": " + t("app.src.route." + r) + (p ? " (" + p.host + ":" + p.port + ")" : " · " + t("tty.net.direct_ip")) + " · " + t("tty.net.js", { state: t(XN.net.scriptsOn() ? "app.net.state.on" : "app.net.state.off") });
    }
    /* the sensitive-base policy as lines: off by default, Tor preselected, a confirm before a direct run */
    function policyLines() {
        const flags = XN.state.flags();
        const out = [];
        if (XN.net.pending()) { out.push("  !! " + t("tty.net.pending")); }
        if (!flags.sensitive) { out.push("  " + t("tty.net.open_base")); return out; }
        if (XN.net.allowed().ok) { out.push("  [x] " + t("tty.net.on")); } else { out.push("  [ ] " + t("tty.net.off")); out.push("  !! " + t("tty.net.off_text")); }
        out.push("  " + t("tty.net.tor_pre", { route: t("app.src.route." + XN.net.defaultRoute()) }));
        if (XN.net.route() === "direct") { out.push("  !! " + t("tty.net.direct_confirm")); }
        return out;
    }
    function tabsLine(list, cur, label) { return "  " + list.map(function (k) { return (k === cur ? "[" + label(k) + "]" : " " + label(k) + " "); }).join("  "); }
    function paramText(v) { try { return decodeURIComponent(v || ""); } catch (e) { return v || ""; } }
    const lang = function () { return XN.i18n.lang || XN.state.get("lang") || "en"; };

    tty.lookups = function (params) {
        params = params || [];
        const lk = XN.profiler.lookups;
        const d = XN.profiler.data();
        const sens = XN.state.flags().sensitive;
        const tab = params[0] === "findings" || params[0] === "log" ? params[0] : "seed";
        const pending = lk.pending(d);
        const labels = { seed: t("pr.lk.tab.seed"), findings: t("pr.lk.tab.findings") + " " + pending, log: t("pr.lk.tab.log") };
        const body = [t("pr.nav.lookups") + " · " + app.label(app.currentBase()), "", routeLine()].concat(policyLines(), [tabsLine(["seed", "findings", "log"], tab, function (k) { return labels[k]; }), ""]);
        if (tab === "seed") {
            const type = params[0] === "seed" && params[1] ? params[1] : "username";
            const value = params[0] === "seed" && params[2] ? paramText(params[2]) : "";
            body.push(rule(t("tty.lk.seed")), "  " + t("pr.lk.type") + ": " + (XN.i18n.has("pr.lk.seed_type." + type) ? t("pr.lk.seed_type." + type) : type) + (value ? " · " + (sens ? lk.mask(value) : value) : ""), "");
            body.push(rule(t("tty.lk.tools")));
            lk.tools(type).forEach(function (x) {
                body.push("  " + (x.enabled && x.state === "ready" ? "[x] " : "[ ] ") + x.tool.name + "  " + t("tty.lk.st." + x.state) + (x.tool.kind === "external" && x.tool.installed ? " " + x.tool.version : ""));
            });
        } else if (tab === "findings") {
            const all = lk.store(d);
            body.push(rule(t("tty.lk.findings", { n: pending, total: all.length })));
            if (!all.length) { body.push("  " + t("pr.lk.f.none")); }
            all.slice(0, 14).forEach(function (f) {
                const tool = XN.net.get(f.tool);
                body.push("  " + (f.status === "new" ? "●" : f.status === "accepted" ? "✓" : "✕") + " " + (XN.i18n.has("pr.lk.kind." + f.kind) ? t("pr.lk.kind." + f.kind) : f.kind) + "  " + lk.text(f.value, lang()) + "  (" + (tool ? tool.name : f.tool) + ")");
            });
            if (all.length > 14) { body.push("  … +" + (all.length - 14)); }
        } else {
            const runs = XN.net.log("lookup");
            body.push(rule(t("tty.lk.log", { n: runs.length })));
            if (!runs.length) { body.push("  " + t("pr.lk.log.empty")); }
            runs.slice(0, 10).forEach(function (r) {
                body.push("  " + r.date + "  " + (sens ? lk.mask(r.seed) : r.seed) + "  " + t("app.src.route." + r.route) + "  " + r.findings);
            });
        }
        return { info: header(), body: body, keys: [key("h", t("tty.k.home")), key("n", t("tty.k.net")), key("b", t("tty.k.bases")), key("q", t("tty.k.quit"))] };
    };

    tty.web = function (params) {
        params = params || [];
        const web = XN.web;
        const tabs = web.tabs();
        const tab = tabs.indexOf(params[0]) >= 0 ? params[0] : tabs[0];
        const q = paramText(params[1]);
        const a = XN.net.allowed();
        const body = [t("web.nav") + " · " + app.label(app.currentBase()), "", routeLine()].concat(policyLines(), [tabsLine(tabs, tab, function (k) { return t("web.tab." + k); }), ""]);
        body.push(t("tty.web.sources", { names: web.sourceNames(tab, true) || "-" }), "");
        if (!a.ok) { body.push(t("web.off.blocked")); } else if (!q) { body.push(t("tty.web.hint")); } else {
            const items = web.results(q, tab);
            body.push(rule(t("tty.web.results", { n: items.length, q: q })));
            items.slice(0, 8).forEach(function (r) { body.push("  " + r.title + (r.site ? "  — " + r.site : "")); });
            if (items.length > 8) { body.push("  … +" + (items.length - 8)); }
        }
        return { info: header(), body: body, keys: [key("h", t("tty.k.home")), key("n", t("tty.k.net")), key("b", t("tty.k.bases")), key("q", t("tty.k.quit"))] };
    };

    tty.sources = function (base) {
        base = base || app.currentBase();
        const net = XN.net;
        const onoff = function (v) { return v ? "[x]" : "[ ]"; };
        const list = net.catalogue.filter(function (s) { return s.kind === "builtin" && s.use.indexOf("pwned") < 0; });
        const tools = net.catalogue.filter(function (s) { return s.kind === "external"; });
        const body = [t("app.nav.settings") + " · " + app.label(base) + " · " + t("app.set.tab.sources"),
            rule(t("app.src.route.title")), routeLine(), "  " + t("tty.src.searx", { url: net.searxng() }) + (net.isPublicSearx() ? "  !! " + t("tty.src.public") : ""), "",
            rule(t("app.src.pol.title"))].concat(policyLines());
        body.push(rule(t("app.src.keys.title")));
        net.catalogue.filter(function (s) { return s.access === "key"; }).forEach(function (s) { body.push("  " + s.name + ": " + (net.hasKey(s.id) ? net.keyMask(s.id) : t("tty.src.nokey"))); });
        const here = tools.filter(function (s) { return s.installed; });
        body.push(rule(t("app.src.tools.title") + " " + here.length + "/" + tools.length), "  " + t("app.src.tools.note"),
            "  " + here.map(function (s) { return onoff(net.enabled(s.id)) + " " + s.name + " " + s.version; }).join("  "),
            "  " + t("app.src.tools.notfound") + ": " + tools.filter(function (s) { return !s.installed; }).map(function (s) { return s.name; }).join(", "));
        body.push(rule(t("app.src.pwn.title")), "  " + onoff(net.enabled("pwned-passwords")) + " " + t("app.src.pwn.toggle") + " · " + t("tty.src.pwn_note"));
        body.push(rule(t("app.src.log.title")), "  " + t("tty.src.log", { n: net.log().length }) + " · " + t(net.legalSeen() ? "app.src.legal.seen" : "app.src.legal.unseen"));
        body.push(rule(t("app.src.list.title") + " " + list.filter(function (s) { return net.enabled(s.id); }).length + "/" + list.length));
        body.push("  " + ["offline", "keyless", "key", "links"].map(function (acc) { return t("app.src.acc." + acc) + " " + list.filter(function (s) { return s.access === acc; }).length; }).join(" · "));
        const off = list.filter(function (s) { return !net.enabled(s.id); });
        if (off.length) { body.push("  " + t("tty.src.off") + ": " + off.map(function (s) { return s.name; }).join(", ")); }
        return { info: app.label(base), body: body, keys: [key("h", t("tty.k.home")), key("s", t("tty.k.settings")), key("b", t("tty.k.bases")), key("q", t("tty.k.quit"))] };
    };

    /* ---------- Views that cannot exist in a terminal: a "limited" line and, where there is one, the list form ---------- */
    tty.LIMITED = { "profiler.graph": "graph", "notebook.graph": "graph", "notebook.media": "media" };
    tty.limited = function (viewId, title) {
        const kind = tty.LIMITED[viewId] || "view";
        const body = [t("tty.limited.title"), ""];
        if (kind === "graph") { body.push.apply(body, wrap(t("tty.limited.graph"), tty.cols - 6)); } else if (kind === "media") { body.push.apply(body, wrap(t("tty.limited.media"), tty.cols - 6)); } else { body.push.apply(body, wrap(t("tty.limited.view", { view: title || viewId }), tty.cols - 6)); }
        body.push("", "  → " + t("tty.limited.gui"), "");
        if (viewId === "profiler.graph") {
            const d = XN.data.get("profiler");
            const byId = {};
            d.entities.forEach(function (e) { byId[e.id] = e; });
            body.push(rule(t("tty.limited.links", { n: d.relations.length })));
            d.relations.slice(0, 12).forEach(function (r) {
                body.push("  " + (byId[r.from] ? byId[r.from].name : r.from) + " ─" + (XN.i18n.has("profiler.rel." + r.type) ? t("profiler.rel." + r.type) : r.type) + "→ " + (byId[r.to] ? byId[r.to].name : r.to));
            });
        } else if (viewId === "notebook.graph") {
            const g = XN.notebook.graph();
            body.push(rule(t("tty.limited.items", { n: g.nodes.length })));
            g.nodes.slice().sort(function (a, b) { return b.deg - a.deg; }).slice(0, 12).forEach(function (n) { body.push("  " + n.title + "  (" + n.deg + ")"); });
        } else if (viewId === "notebook.media") {
            const d = XN.store.data("notebook");
            body.push(rule(t("tty.limited.items", { n: d.media.length })));
            d.media.slice(0, 12).forEach(function (m) { body.push("  " + (m.title || m.id) + (m.kind ? "  [" + m.kind + "]" : "")); });
        }
        const blocks = [head3(t("tty.limited.title")), { k: "callout", kind: "info", title: t("tty.note"), text: [kind === "graph" ? t("tty.limited.graph") : kind === "media" ? t("tty.limited.media") : t("tty.limited.view", { view: title || viewId }), "→ " + t("tty.limited.gui")] }];
        if (viewId === "profiler.graph") {
            const d = XN.data.get("profiler");
            const byId = {}, idx = {};
            d.entities.forEach(function (e, i) { byId[e.id] = e; idx[e.id] = i; });
            blocks.push({ k: "model", shape: "graph", nodes: Math.min(16, d.entities.length), edges: d.relations.map(function (r) { return [idx[r.from], idx[r.to]]; }).filter(function (e) { return e[0] !== undefined && e[1] !== undefined; }), seed: "pr", title: t("tty.limited.model") });
            blocks.push({ k: "table", title: t("tty.limited.links", { n: d.relations.length }), cols: [{ h: t("tty.col.from"), grow: true }, { h: t("tty.col.link") }, { h: t("tty.col.to"), grow: true }], rows: d.relations.slice(0, 10).map(function (r) { return [byId[r.from] ? byId[r.from].name : r.from, XN.i18n.has("profiler.rel." + r.type) ? t("profiler.rel." + r.type) : r.type, byId[r.to] ? byId[r.to].name : r.to]; }) });
        } else if (viewId === "notebook.graph") {
            const g = XN.notebook.graph();
            blocks.push({ k: "model", shape: "graph", nodes: Math.min(16, g.nodes.length), seed: "nbg", title: t("tty.limited.model") });
            blocks.push({ k: "hbars", title: t("tty.limited.items", { n: g.nodes.length }), rows: g.nodes.slice().sort(function (a, b) { return b.deg - a.deg; }).slice(0, 8).map(function (n) { return { label: n.title, value: n.deg }; }) });
        } else if (viewId === "notebook.media") {
            const d = XN.store.data("notebook");
            blocks.push({ k: "row", items: [{ k: "image", id: "scene" }, { k: "anim", id: "plasma" }, { k: "model", shape: "cube" }] });
            blocks.push({ k: "table", title: t("tty.limited.items", { n: d.media.length }), cols: [{ h: t("tty.col.title"), grow: true }, { h: t("tty.col.info") }], rows: d.media.slice(0, 10).map(function (m) { return [m.title || m.id, m.kind || ""]; }) });
        }
        return { info: header(), body: body, keys: [key("h", t("tty.k.home")), key("b", t("tty.k.bases")), key("q", t("tty.k.quit"))], blocks: blocks };
    };

    /* ---------- The demo screen: one of every kind of block (text, tables, bars, images, animation, 3D, graphs) ---------- */
    tty.demo = function () {
        const bars = [["tty.bar.index", 1, "ok"], ["tty.bar.import", 0.64, "accent"], ["tty.bar.audit", 0.31, "warn"], ["tty.bar.export", 0.12, "danger"]];
        const blocks = [{ k: "p", text: t("tty.demo.p") }, { k: "gap" },
            { k: "callout", kind: "info", title: t("tty.note"), text: t("tty.demo.note.t") }, { k: "callout", kind: "warn", title: t("tty.alert"), text: t("tty.demo.warn.t") },
            { k: "h", level: 2, text: t("tty.demo.h.text") },
            { k: "kv", title: t("tty.demo.kv"), rows: [[t("tty.col.user"), "Alex Example"], ["e-mail", "alex@example.org"], ["host", "198.51.100.23"], [t("tty.col.level"), "restricted", "warn"], [t("tty.col.status"), "verified", "ok"]] },
            { k: "badges", items: [{ t: "open", tone: "ok" }, { t: "restricted", tone: "warn" }, { t: "custom", tone: "accent" }, { t: "locked", tone: "danger" }] },
            { k: "table", cols: [{ h: t("tty.demo.table.src"), grow: true }, { h: t("tty.demo.table.type") }, { h: t("tty.demo.table.value"), grow: true }, { h: "%", align: "right" }],
                rows: [["directory.example", "email", "alex@example.org", "92"], ["social.example", "handle", "@alex_e", "81"], ["registry.example", "domain", "https://example.org", "77"], ["isp.example", "ip", "198.51.100.23", "64"]], sel: 0 },
            { k: "tree", nodes: [{ n: "demo.xnote", d: true, kids: [{ n: "notebook", d: true, kids: [{ n: "pages.db", s: "184 KB" }, { n: "journal.db", s: "96 KB" }] }, { n: "vault.xv", s: "48 KB" }, { n: "base.toml", s: "1 KB" }] }] },
            { k: "h", level: 2, text: t("tty.demo.h.bars") }]
            .concat(bars.map(function (b) { return { k: "bar", label: t(b[0]), frac: b[1], kind: b[2] }; }), [{ k: "bar", label: t("tty.bar.sync"), frac: 0, kind: "accent", live: "wave" },
                { k: "h", level: 2, text: t("tty.demo.h.images") }, { k: "row", items: [{ k: "image", id: "logo" }, { k: "image", id: "scene" }, { k: "image", id: "avatar", seed: "demo" }] },
                { k: "h", level: 2, text: t("tty.demo.h.anim") }, { k: "row", items: [{ k: "anim", id: "plasma" }, { k: "anim", id: "spin" }] },
                { k: "h", level: 2, text: t("tty.demo.h.model") }, { k: "row", items: [{ k: "model", shape: "cube" }, { k: "model", shape: "ico" }, { k: "model", shape: "graph", nodes: 12, seed: "demo" }] },
                { k: "h", level: 2, text: t("tty.demo.h.graphs") },
                { k: "spark", title: t("tty.chart.spark"), rows: [{ label: t("tty.chart.req"), data: demoSeries("req", 90, 40, 26), unit: "req/s", tone: "accent" }, { label: t("tty.chart.lat"), data: demoSeries("lat", 90, 24, 12), unit: "ms", tone: "warn" }, { label: t("tty.chart.err"), data: demoSeries("err", 90, 6, 7), unit: "%", tone: "danger" }, { label: t("tty.chart.mem"), data: demoSeries("mem", 90, 62, 8), unit: "MB", tone: "info" }] },
                { k: "row", items: [{ k: "chart", id: "line" }, { k: "chart", id: "hist" }] }, { k: "row", items: [{ k: "chart", id: "bars" }, { k: "chart", id: "heat" }] }]);
        return { title: t("tty.demo.title"), info: t("tty.demo.sub"), body: [t("tty.demo.title"), "", t("tty.demo.sub")], keys: [key("d", t("tty.k.back")), key("q", t("tty.k.quit"))], blocks: blocks };
    };
    function demoSeries(seed, n, base, amp) { return XN.tty && XN.tty.art ? XN.tty.art.series(seed, n, base, amp) : []; }

    /* ---------- Any screen as blocks: its own `blocks`, else its text lines turned into headings, checks, callouts and paragraphs ---------- */
    tty.blocksOf = function (screen) {
        if (screen.blocks) { return screen.blocks; }
        const out = [];
        let checks = null;
        let first = true;
        (screen.body || []).forEach(function (line) {
            const m = /^── (.*?) ─{2,}$/.exec(line);
            const c = /^\s*\[([ x])\] (.*)$/.exec(line);
            if (c) { if (!checks) { checks = { k: "checks", items: [] }; out.push(checks); } checks.items.push({ on: c[1] === "x", text: c[2] }); return; }
            checks = null;
            if (m) { out.push({ k: "h", level: 2, text: m[1] }); } else if (/^\s*!! /.test(line)) { out.push({ k: "callout", kind: "warn", title: t("tty.alert"), text: line.replace(/^\s*!! /, "") }); } else if (!line.trim()) { if (out.length && out[out.length - 1].k !== "gap") { out.push({ k: "gap" }); } } else if (first) { out.push(head3(line.trim())); } else { out.push({ k: "p", text: line.trim() }); }
            first = false;
        });
        return out;
    };

    /* ---------- What is on screen now: overlay > passphrase / countdown / dialog > route ---------- */
    tty.current = function (ctx) {
        ctx = ctx || {};
        const shown = app.shown();
        if (shown && shown.kind === "neutral") { return tty.neutral(); }
        if (shown && shown.kind === "wipe") { return tty.wipe(shown); }
        const hb = app.heartbeat();
        let screen;
        const pass = app.passPrompt();
        const count = app.counting();
        if (ctx.demo) { screen = tty.demo(); } else if (ctx.search !== undefined && ctx.search !== null) { screen = tty.search(ctx.search); } else if (pass) { screen = tty.passphrase(pass, ctx.typed); } else if (count) { screen = tty.counting(count); } else if (ctx.dialog) { screen = tty.dialog(ctx.dialog); } else {
            const route = XN.router.current || { viewId: "app.picker" };
            const id = route.viewId;
            if (id === "app.picker") { screen = tty.picker({ sel: ctx.sel }); } else if (id === "app.settings") { const sb = (route.params && route.params[2] && app.findBase(route.params[2])) || null; screen = route.params && route.params[0] === "sources" ? tty.sources(sb) : tty.settings(sb); } else if (id === "profiler.lookups") { screen = tty.lookups(route.params); } else if (id === "notebook.web" || id === "profiler.web") { screen = tty.web(route.params); } else if (/\.home$/.test(id) || id === "vault.entries") { screen = tty.home(XN.state.get("mode")); } else if (tty.LIMITED[id]) { screen = tty.limited(id); } else {
                const view = XN.views.get ? XN.views.get(id) : null;
                screen = tty.limited(id, view && view.titleKey ? XN.t(view.titleKey) : id);
            }
        }
        if (hb) { screen = Object.assign({}, screen, { body: tty.heartbeat(hb).concat(screen.body), blocks: tty.heartbeatBlocks(hb).concat(tty.blocksOf(screen)) }); }
        return screen;
    };
    tty.text = function (ctx) { return tty.frame(tty.current(ctx)); };
})();
