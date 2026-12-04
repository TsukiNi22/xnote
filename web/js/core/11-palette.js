/* xnote POC - the global command palette (Ctrl+K anywhere; "/" when the focus is not in a text field), like claude-cluster's: one
   field, results grouped (views, commands, entities, wiki pages, vault entry names, settings, ...), every base searched, ranked and
   highlighted by XN.search (10a-match.js); the recent items and the views of the current base when the field is empty.
   Keyboard: arrows (or Ctrl+N / Ctrl+P) move, PageUp / PageDown jump, Ctrl+Home / Ctrl+End first / last, Enter opens, Tab cycles the
   group facets, Esc closes, Right arrow accepts the completion. "#tag" and "section:name" filter.
     XN.palette.addAction(mode, (query, scope) => [{title, icon, meta, run, group?}])  rows built from what is typed ("create page")
     XN.palette.addSource(() => [{id, section, title, meta, icon, route | run, tags, keywords}])  more searchable items ("settings")
     XN.palette.addPrefix(["?", "web:"], (mode) => bool)  a scope: the query and the providers get it WITHOUT the prefix
     XN.palette.claimSlash(viewId, () => bool)  "/" is handled by that view (return false to open the palette anyway)
   Vault entries: only their names and tags outside the Vault, never a secret. Nothing is sent anywhere while typing. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const actionProviders = {};
    const sources = [];
    const slashClaims = {};
    const prefixes = [];
    const PAGE = 6; // rows jumped by PageUp / PageDown
    const PER_GROUP = 6; // rows of a group while no facet is chosen
    const MAX_RECENT = 8;
    const RECENT_KEY = "xnote-poc-recent";
    const FIELDS = [["title", 1], ["alias", 0.92], ["keywords", 0.85], ["tags", 0.85], ["subtitle", 0.75], ["heading", 0.72], ["meta", 0.66], ["body", 0.62]];
    let overlay = null;
    let recents = [];
    try { recents = JSON.parse(window.sessionStorage.getItem(RECENT_KEY) || "[]"); } catch (e) { /* no storage: recents in memory */ }

    const palette = (XN.palette = {
        addAction: function (mode, fn) { (actionProviders[mode] = actionProviders[mode] || []).push(fn); },
        addSource: function (fn) { sources.push(fn); },
        addPrefix: function (list, enabled) { prefixes.push({ list: list, enabled: enabled || function () { return true; } }); },
        claimSlash: function (viewId, fn) { slashClaims[viewId] = fn; },
        search: function (query, mode) { return find(collect(mode || XN.state.get("mode")), query, mode || XN.state.get("mode")); },
        scopeOf: scopeOf,
        isOpen: function () { return !!overlay; },
        close: close,
        open: open,
    });

    /* {prefix, q} when the text starts with a registered scope prefix that is enabled for the mode, else null */
    function scopeOf(text, mode) {
        const t = String(text || "").replace(/^\s+/, "");
        for (let i = 0; i < prefixes.length; i += 1) {
            if (!prefixes[i].enabled(mode)) { continue; }
            for (let k = 0; k < prefixes[i].list.length; k += 1) {
                const p = prefixes[i].list[k];
                if (t.slice(0, p.length).toLowerCase() === p) { return { prefix: p, q: t.slice(p.length).trim() }; }
            }
        }
        return null;
    }
    function groupOf(doc, mode) {
        if (doc.section === "actions") { return String(doc.id).indexOf("cmd:") === 0 ? "views" : "commands"; }
        if (mode === "vault" && doc.section === "entries") { return "vault"; }
        return doc.section || "other";
    }
    function groupLabel(id) {
        if (XN.i18n.has("search.group." + id)) { return XN.t("search.group." + id); }
        return XN.i18n.has("search.section." + id) ? XN.t("search.section." + id) : id;
    }
    /* every searchable item of every base: {key, group, mode, doc} */
    function collect(current) {
        const out = [];
        function add(doc, mode) { out.push({ key: mode + ":" + doc.id, group: groupOf(doc, mode), mode: mode, doc: doc }); }
        const modes = XN.modes.list().map(function (m) { return m.id; }).sort(function (a, b) { return (b === current) - (a === current); });
        modes.forEach(function (m) { XN.search.engine(m).ix.docs.forEach(function (d) { add(d, m); }); });
        XN.views.sections("app").forEach(function (sec) {
            sec.views.forEach(function (v) { add({ id: "cmd:" + v.id, section: "actions", title: XN.t(v.titleKey), route: XN.router.href(v.id), icon: v.icon, meta: XN.t("search.go_to"), tags: [], keywords: v.keywords || "" }, "app"); });
        });
        sources.forEach(function (fn) { (fn() || []).forEach(function (d) { add(d, "app"); }); });
        return out;
    }
    function fieldsFor(current) {
        return FIELDS.map(function (f) {
            return { key: f[0], weight: f[1], get: function (e) {
                if (e.mode === "vault" && current !== "vault" && f[0] !== "title" && f[0] !== "tags") { return ""; }
                const own = e.doc._fields && e.doc._fields[f[0]];
                return own !== undefined ? own : e.doc[f[0]];
            } };
        });
    }
    /* "#tag", "section:name" and the words left */
    function filtersOf(query) {
        const out = { tags: [], section: null, words: [] };
        String(query).split(/\s+/).forEach(function (w) {
            if (w.charAt(0) === "#" && w.length > 1) { out.tags.push(XN.search.normalize(w.slice(1))); }
            else if (/^section:./i.test(w)) { out.section = w.slice(8).toLowerCase(); }
            else if (w) { out.words.push(w); }
        });
        return out;
    }
    /* ranked entries of a query; a small bonus to the current base */
    function find(entries, query, current) {
        const f = filtersOf(query);
        const kept = entries.filter(function (e) {
            const tags = (e.doc.tags || []).map(function (x) { return XN.search.normalize(x); });
            return f.tags.every(function (t) { return tags.some(function (x) { return x.indexOf(t) === 0; }); })
                && (!f.section || e.group.indexOf(f.section) === 0 || String(e.doc.section).indexOf(f.section) === 0);
        });
        const ranked = XN.search.rank(kept, f.words.join(" "), { fields: fieldsFor(current) });
        ranked.forEach(function (r) { r.order = r.score + (r.item.mode === current ? 0.02 : 0); });
        ranked.sort(function (a, b) { return b.order - a.order || a.index - b.index; });
        return ranked.map(function (r) { return { key: r.item.key, group: r.item.group, mode: r.item.mode, doc: r.item.doc, score: r.score, ranges: r.ranges }; });
    }
    /* one block per group, the groups in the order of their first (best) row */
    function byGroup(items) {
        const order = [];
        const by = {};
        items.forEach(function (it) {
            if (!by[it.group]) { by[it.group] = []; order.push(it.group); }
            by[it.group].push(it);
        });
        return order.map(function (g) { return { id: g, items: by[g] }; });
    }
    function remember(key) {
        recents = [key].concat(recents.filter(function (k) { return k !== key; })).slice(0, MAX_RECENT);
        if (!XN.noStorage) { try { window.sessionStorage.setItem(RECENT_KEY, JSON.stringify(recents)); } catch (e) { /* ignore */ } }
    }
    function actionsFor(mode, q, scope) {
        const out = [];
        (actionProviders[mode] || []).concat(mode !== "app" ? actionProviders.app || [] : []).forEach(function (fn) { out.push.apply(out, fn(q, scope) || []); });
        return out;
    }

    function close(leaving) {
        if (!overlay) { return; }
        overlay.remove();
        overlay = null;
        XN.paletteOpen = false;
        const back = palette.returnFocus;
        if (!leaving && back && back.focus && back.isConnected !== false) { try { back.focus(); } catch (e) { /* ignore */ } }
    }

    function open(initial) {
        const before = overlay ? null : document.activeElement;
        if (overlay) { close(); }
        XN.paletteOpen = true;
        palette.returnFocus = before || palette.returnFocus;
        const mode = XN.state.get("mode");
        const engine = XN.search.engine(mode);
        const entries = collect(mode);
        const st = { q: initial || "", sel: 0, group: null, items: [], counts: {}, completion: "", suggestion: "" };

        const input = h("input", { type: "text", role: "combobox", "aria-expanded": "true", "aria-controls": "pal-results", spellcheck: "false", autocomplete: "off", "aria-label": XN.t("search.title"), placeholder: XN.t("search.placeholder_all"), value: st.q });
        const ghost = h("div.pal-ghost", { "aria-hidden": "true" });
        const scopeTag = h("span.tag.accent.pal-scope", { hidden: true });
        const facets = h("div.pal-facets");
        const note = h("div.pal-note", { hidden: true });
        const results = h("div.pal-results", { id: "pal-results", role: "listbox" });
        const preview = h("div.pal-preview");
        const foot = h("div.pal-foot",
            h("span", h("kbd", "↑"), " ", h("kbd", "↓"), " ", XN.t("search.hint.move")),
            h("span", h("kbd", "↵"), " ", XN.t("search.hint.open")),
            h("span", h("kbd", "Tab"), " ", XN.t("search.hint.facet")),
            h("span", h("kbd", "→"), " ", XN.t("search.hint.complete")),
            h("span", h("kbd", "Esc"), " ", XN.t("search.hint.close")),
            h("span.grow"), h("span", XN.t("search.items", { n: entries.length })));
        const box = h("div.pal", { role: "dialog", "aria-modal": "true", "aria-label": XN.t("search.title") },
            h("div.pal-input", XN.icon("search"), ghost, input, scopeTag), facets, note, h("div.pal-body", results, preview), foot);
        overlay = h("div.pal-back", box);
        overlay.addEventListener("mousedown", function (ev) { if (ev.target === overlay) { close(); } });
        document.body.appendChild(overlay);
        input.focus();
        if (input.setSelectionRange) { input.setSelectionRange(input.value.length, input.value.length); }

        function actionEntry(a) {
            const group = !a.group || a.group === "actions" ? "commands" : a.group;
            return { key: "act:" + a.title, group: group, mode: mode, action: true, ranges: {}, doc: { id: "act:" + a.title, section: group, title: a.title, icon: a.icon, meta: a.meta, run: a.run } };
        }
        function plain(e) { return Object.assign({ ranges: {} }, e); }
        /* the field is empty: what was opened lately, then the views and commands of the current base */
        function home() {
            const byKey = {};
            entries.forEach(function (e) { byKey[e.key] = e; });
            const recent = recents.map(function (k) { return byKey[k]; }).filter(Boolean).map(function (e) { return Object.assign(plain(e), { group: "recent" }); });
            const here = entries.filter(function (e) { return (e.mode === mode || e.mode === "app") && (e.group === "views" || e.group === "commands"); }).map(plain);
            return recent.concat(byGroup(here).reduce(function (all, g) { return all.concat(g.items.slice(0, 12)); }, []));
        }

        function run() {
            st.q = input.value;
            const scope = scopeOf(st.q, mode);
            const q = (scope ? scope.q : st.q).trim();
            st.counts = {};
            st.completion = "";
            st.suggestion = "";
            if (!q) {
                st.group = null;
                st.items = home();
            } else {
                const found = find(entries, q, mode);
                /* the provider of the mode, plus the "app" provider (settings, switch base, lock, migration) in every mode */
                const extra = actionsFor(mode, q, scope).map(actionEntry);
                const all = found.concat(extra);
                all.forEach(function (e) { st.counts[e.group] = (st.counts[e.group] || 0) + 1; });
                if (st.group && !st.counts[st.group]) { st.group = null; }
                st.items = byGroup(all).filter(function (g) { return !st.group || g.id === st.group; })
                    .reduce(function (out, g) { return out.concat(st.group ? g.items.slice(0, 50) : g.items.filter(function (e, i) { return e.action || i < PER_GROUP; })); }, []);
                const first = found[0] && found[0].doc.title;
                if (first && !scope && first.toLowerCase().indexOf(st.q.toLowerCase()) === 0) { st.completion = first.slice(st.q.length); }
                if (!found.length && !scope) { st.suggestion = engine.query(st.q).suggestion || ""; }
            }
            if (st.sel >= st.items.length) { st.sel = Math.max(0, st.items.length - 1); }
            draw();
        }

        function draw() {
            const empty = !(scopeOf(st.q, mode) || { q: st.q }).q.trim();
            ghost.textContent = "";
            if (st.completion) {
                ghost.appendChild(h("i", st.q));
                ghost.appendChild(document.createTextNode(st.completion));
            }
            /* the scope in use (ex: the web search) */
            const scopeNow = scopeOf(st.q, mode);
            scopeTag.hidden = !scopeNow;
            scopeTag.textContent = scopeNow ? XN.t("search.scope_tag", { prefix: scopeNow.prefix }) : "";
            /* facets */
            XN.clear(facets);
            const groups = Object.keys(st.counts).sort(function (a, b) { return st.counts[b] - st.counts[a]; });
            if (!empty) {
                const total = groups.reduce(function (a, k) { return a + st.counts[k]; }, 0);
                facets.appendChild(h("button.chip" + (!st.group ? ".on" : ""), { type: "button", tabindex: "-1", onclick: function () { st.group = null; run(); input.focus(); } }, XN.t("search.facet.all") + " " + total));
                groups.forEach(function (k) {
                    facets.appendChild(h("button.chip" + (st.group === k ? ".on" : ""), { type: "button", tabindex: "-1", onclick: function () { st.group = st.group === k ? null : k; run(); input.focus(); } }, groupLabel(k) + " " + st.counts[k]));
                });
            }
            facets.hidden = empty;
            /* note: spelling suggestion / tips */
            XN.clear(note);
            note.hidden = !st.suggestion && !empty;
            if (st.suggestion) {
                note.appendChild(document.createTextNode(XN.t("search.did_you_mean") + " "));
                note.appendChild(h("button", { type: "button", onclick: function () { input.value = st.suggestion; st.group = null; run(); input.focus(); } }, st.suggestion));
            } else if (empty) {
                note.appendChild(h("span.pal-tip", XN.t("search.tip_tag")));
                prefixes.filter(function (p) { return p.enabled(mode); }).forEach(function (p) { note.appendChild(h("span.pal-tip", XN.t("search.tip_scope", { prefix: p.list[0] }))); });
            }
            /* results by group */
            XN.clear(results);
            if (!st.items.length) { results.appendChild(XN.ui.state({ kind: "empty", icon: "search", title: XN.t("search.none_title"), text: XN.t("search.none") })); }
            let lastGroup = null;
            st.items.forEach(function (it, i) {
                if (it.group !== lastGroup) {
                    lastGroup = it.group;
                    results.appendChild(h("div.pal-group", { role: "presentation" }, h("span", it.group === "recent" ? XN.t("search.recent_group") : groupLabel(it.group)), !empty && st.counts[it.group] ? h("span", st.counts[it.group]) : null));
                }
                const doc = it.doc;
                const where = it.mode !== mode && it.mode !== "app" ? XN.t("mode." + it.mode) : "";
                const row = h("button.pal-item" + (i === st.sel ? ".sel.kb-active" : ""), { type: "button", id: "pal-row-" + i, tabindex: "-1", role: "option", "aria-selected": i === st.sel ? "true" : "false", "data-i": i,
                    onclick: function () { choose(i); }, onmousemove: function () { if (st.sel !== i) { st.sel = i; markSel(false); } } },
                    XN.icon(doc.icon || "text"), h("div.text", h("div.t", { html: null }), h("div.s", [where, doc.meta].filter(Boolean).join(" · "))), h("kbd.go", { "aria-hidden": "true" }, "↵"));
                row.querySelector(".t").innerHTML = XN.search.markHtml(doc.title, it.ranges.title);
                results.appendChild(row);
            });
            input.setAttribute("aria-activedescendant", st.items.length ? "pal-row-" + st.sel : "");
            drawPreview();
        }

        function markSel(scroll) {
            results.querySelectorAll(".pal-item").forEach(function (el) {
                const on = Number(el.getAttribute("data-i")) === st.sel;
                el.classList.toggle("sel", on);
                el.classList.toggle("kb-active", on);
                el.setAttribute("aria-selected", on ? "true" : "false");
                if (on && scroll) { el.scrollIntoView({ block: "nearest" }); }
            });
            input.setAttribute("aria-activedescendant", "pal-row-" + st.sel);
            drawPreview();
        }
        function move(to) { st.sel = Math.max(0, Math.min(st.items.length - 1, to)); markSel(true); }

        function drawPreview() {
            XN.clear(preview);
            const it = st.items[st.sel];
            if (!it) { return; }
            const doc = it.doc;
            preview.appendChild(h("h3", doc.title));
            preview.appendChild(h("div.cluster", XN.ui.tag(groupLabel(it.group === "recent" ? groupOf(doc, it.mode) : it.group), "accent"), doc.meta ? h("span.muted.xs", doc.meta) : null));
            const hidden = it.mode === "vault" && mode !== "vault";
            const fields = hidden ? {} : doc._fields || {};
            Object.keys(fields).filter(function (f) { return f !== "title" && f !== "tags" && f !== "keywords" && fields[f]; }).slice(0, 3).forEach(function (f) {
                const text = (Array.isArray(fields[f]) ? fields[f].join(", ") : String(fields[f])).replace(/\s+/g, " ").slice(0, 220);
                preview.appendChild(h("div.f", h("b", XN.i18n.has("search.field." + f) ? XN.t("search.field." + f) : f), h("div", XN.search.markNodes(text, XN.search.ranges(st.q, text)))));
            });
            if (doc.tags && doc.tags.length) { preview.appendChild(h("div.cluster", { style: { marginTop: "10px" } }, doc.tags.map(function (t) { return XN.ui.chip("#" + t); }))); }
            preview.appendChild(h("div.pal-open", h("kbd", "↵"), " ", XN.t("search.hint.open")));
            if (!it.action && it.mode === mode && engine.related) {
                const rel = engine.related(doc.id, 3);
                if (rel.length) {
                    preview.appendChild(h("div.f", h("b", XN.t("search.related")), rel.map(function (r) { return h("div.small", r.doc.title); })));
                }
            }
        }

        function choose(i) {
            const it = st.items[i];
            if (!it) { return; }
            close(!it.doc.run); // a route changes the screen: the focus goes with it
            if (!it.action) { remember(it.key); }
            if (it.doc.run) { it.doc.run(); return; }
            if (it.doc.route) { XN.router.go(it.doc.route); }
        }

        input.addEventListener("input", function () { st.sel = 0; run(); });
        input.addEventListener("keydown", function (ev) {
            const ctrl = ev.ctrlKey;
            if (ev.key === "ArrowDown" || (ctrl && (ev.key === "n" || ev.key === "N"))) { move(st.sel + 1); }
            else if (ev.key === "ArrowUp" || (ctrl && (ev.key === "p" || ev.key === "P"))) { move(st.sel - 1); }
            else if (ev.key === "PageDown") { move(st.sel + PAGE); }
            else if (ev.key === "PageUp") { move(st.sel - PAGE); }
            else if (ctrl && ev.key === "Home") { move(0); }
            else if (ctrl && ev.key === "End") { move(st.items.length - 1); }
            else if (ev.key === "Enter") { choose(st.sel); }
            else if (ev.key === "Escape") { ev.stopPropagation(); close(); }
            else if (ev.key === "Tab") {
                const keys = [null].concat(Object.keys(st.counts).sort(function (a, b) { return st.counts[b] - st.counts[a]; }));
                st.group = keys[(keys.indexOf(st.group) + (ev.shiftKey ? keys.length - 1 : 1)) % keys.length];
                st.sel = 0;
                run();
            } else if (ev.key === "ArrowRight" && st.completion && input.selectionStart === input.value.length) {
                input.value += st.completion;
                run();
            } else { return; }
            ev.preventDefault();
        });
        run();
    }

    /* ---------- Default source: the categories of the settings screen ---------- */
    palette.addSource(function () {
        if (!XN.views.get("app.settings")) { return []; }
        return ["general", "server", "mcp", "protections", "sources", "appearance"].filter(function (s) { return XN.i18n.has("app.set.tab." + s); }).map(function (s) {
            return { id: "set:" + s, section: "settings", title: XN.t("app.set.tab." + s), icon: "settings", meta: XN.t(XN.views.get("app.settings").titleKey), route: XN.router.href("app.settings", s), tags: [] };
        });
    });

    /* global shortcuts */
    function typingIn(el) {
        if (!el) { return false; }
        if (el.isContentEditable || el.tagName === "TEXTAREA" || el.tagName === "SELECT") { return true; }
        return el.tagName === "INPUT" && !/^(checkbox|radio|button|submit|reset|range)$/.test(el.getAttribute("type") || "");
    }
    document.addEventListener("keydown", function (ev) {
        if ((ev.ctrlKey || ev.metaKey) && !ev.altKey && String(ev.key).toLowerCase() === "k") { ev.preventDefault(); if (overlay) { close(); } else { open(); } }
        else if (ev.key === "/" && !typingIn(ev.target) && !overlay && !ev.ctrlKey && !ev.metaKey && !ev.defaultPrevented) {
            const claim = XN.router.current && slashClaims[XN.router.current.viewId];
            ev.preventDefault();
            if (!claim || claim() === false) { open(); }
        } else if (ev.key === "Escape" && overlay) { close(); }
    });
})();
