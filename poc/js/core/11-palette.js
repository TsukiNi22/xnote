/* xnote POC - command palette (Ctrl+K and "/"). Searches the fake data of the CURRENT base with XN.search.
   Keyboard: arrows (or Ctrl+N / Ctrl+P) move, PageUp / PageDown jump, Enter opens, Tab cycles the section facets, Esc closes, Right arrow
   accepts the completion. The matches are highlighted, the rows are grouped by section, the selected row shows its Enter hint.
   A mode can add rows: XN.palette.addAction(mode, (query, scope) => [{title, icon, meta, run, group?}]) (ex: "create page"); several
   providers per mode are kept. A scope prefix: XN.palette.addPrefix(["?", "web:"], (mode) => bool): when the query starts with
   one (and it is enabled for the mode) the local search and the providers get the query WITHOUT the prefix, and the providers
   get scope = {prefix, q}; nothing is sent anywhere while typing. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const actionProviders = {};
    const prefixes = [];
    const recents = [];
    const PAGE = 6; // rows jumped by PageUp / PageDown
    let overlay = null;

    const palette = (XN.palette = {
        addAction: function (mode, fn) { (actionProviders[mode] = actionProviders[mode] || []).push(fn); },
        addPrefix: function (list, enabled) { prefixes.push({ list: list, enabled: enabled || function () { return true; } }); },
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
    /* one group per section: the sections in the order of their best result, the rows of a section keep their score order */
    function groupBySection(items) {
        const order = [];
        const by = {};
        items.forEach(function (it) {
            const sec = it.doc.section || "other";
            if (!by[sec]) { by[sec] = []; order.push(sec); }
            by[sec].push(it);
        });
        return [].concat.apply([], order.map(function (sec) { return by[sec]; }));
    }
    function actionsFor(mode, q, scope) {
        const out = [];
        (actionProviders[mode] || []).concat(mode !== "app" ? actionProviders.app || [] : []).forEach(function (fn) { out.push.apply(out, fn(q, scope) || []); });
        return out;
    }

    function close() {
        if (!overlay) { return; }
        overlay.remove();
        overlay = null;
        XN.paletteOpen = false;
    }

    function open(initial) {
        if (overlay) { close(); }
        XN.paletteOpen = true;
        const mode = XN.state.get("mode");
        const engine = XN.search.engine(mode);
        const st = { q: initial || "", sel: 0, section: null, items: [], res: null };

        const input = h("input", { type: "text", spellcheck: "false", autocomplete: "off", "aria-label": XN.t("search.title"), placeholder: XN.t("search.placeholder", { base: XN.shell.baseName(mode) }), value: st.q });
        const ghost = h("div.pal-ghost", { "aria-hidden": "true" });
        const scopeTag = h("span.tag.accent.pal-scope", { hidden: true });
        const facets = h("div.pal-facets");
        const note = h("div.pal-note", { hidden: true });
        const results = h("div.pal-results", { role: "listbox" });
        const preview = h("div.pal-preview");
        const foot = h("div.pal-foot",
            h("span", h("kbd", "↑"), " ", h("kbd", "↓"), " ", XN.t("search.hint.move")),
            h("span", h("kbd", "↵"), " ", XN.t("search.hint.open")),
            h("span", h("kbd", "Tab"), " ", XN.t("search.hint.facet")),
            h("span", h("kbd", "→"), " ", XN.t("search.hint.complete")),
            h("span", h("kbd", "Esc"), " ", XN.t("search.hint.close")),
            h("span.grow"), h("span", XN.t("search.stats", { docs: engine.size, terms: engine.vocabSize })));
        const box = h("div.pal", { role: "dialog", "aria-modal": "true", "aria-label": XN.t("search.title") },
            h("div.pal-input", XN.icon("search"), ghost, input, scopeTag), facets, note, h("div.pal-body", results, preview), foot);
        overlay = h("div.pal-back", box);
        overlay.addEventListener("mousedown", function (ev) { if (ev.target === overlay) { close(); } });
        document.body.appendChild(overlay);
        input.focus();
        if (input.setSelectionRange) { input.setSelectionRange(input.value.length, input.value.length); }

        function sectionLabel(id) { return XN.i18n.has("search.section." + id) ? XN.t("search.section." + id) : id; }

        function run() {
            st.q = input.value;
            const scope = scopeOf(st.q, mode);
            const q = (scope ? scope.q : st.q).trim();
            if (!q) {
                st.res = null;
                st.items = recents.map(function (r) { return { doc: r, titleHtml: XN.util.esc(r.title), snippet: { html: XN.util.esc(r.meta || "") } }; });
                const cmds = engine.ix.docs.filter(function (d) { return d.section === "actions"; }).slice(0, 12);
                cmds.forEach(function (d) { st.items.push({ doc: d, titleHtml: XN.util.esc(d.title), snippet: { html: XN.util.esc(d.meta || "") } }); });
            } else {
                st.res = engine.query(scope ? scope.q : st.q, { section: st.section });
                st.items = st.res.results.slice();
                /* the provider of the mode, plus the "app" provider (settings, switch base, lock, migration) in every mode */
                actionsFor(mode, q, scope).forEach(function (a) { st.items.push({ doc: { id: "act:" + a.title, section: a.group || "actions", title: a.title, icon: a.icon, meta: a.meta, run: a.run }, titleHtml: XN.util.esc(a.title), snippet: { html: XN.util.esc(a.meta || "") }, action: true }); });
            }
            if (st.res) { st.items = groupBySection(st.items); }
            if (st.sel >= st.items.length) { st.sel = Math.max(0, st.items.length - 1); }
            draw();
        }

        function draw() {
            const res = st.res;
            /* ghost completion */
            ghost.textContent = "";
            if (res && res.completion && st.q === input.value && document.activeElement === input) {
                ghost.appendChild(h("i", st.q));
                ghost.appendChild(document.createTextNode(res.completion));
            }
            /* the scope in use (ex: the web search) */
            const scopeNow = scopeOf(st.q, mode);
            scopeTag.hidden = !scopeNow;
            scopeTag.textContent = scopeNow ? XN.t("search.scope_tag", { prefix: scopeNow.prefix }) : "";
            /* facets */
            XN.clear(facets);
            if (res) {
                const total = Object.keys(res.facets).reduce(function (a, k) { return a + res.facets[k]; }, 0);
                facets.appendChild(h("button.chip" + (!st.section ? ".on" : ""), { type: "button", onclick: function () { st.section = null; run(); } }, XN.t("search.facet.all") + " " + total));
                Object.keys(res.facets).sort(function (a, b) { return res.facets[b] - res.facets[a]; }).forEach(function (k) {
                    facets.appendChild(h("button.chip" + (st.section === k ? ".on" : ""), { type: "button", onclick: function () { st.section = st.section === k ? null : k; run(); } }, sectionLabel(k) + " " + res.facets[k]));
                });
                Object.keys(res.tagFacets).sort(function (a, b) { return res.tagFacets[b] - res.tagFacets[a]; }).slice(0, 5).forEach(function (t) {
                    facets.appendChild(h("button.chip", { type: "button", title: XN.t("search.facet.tag"), onclick: function () { input.value = (input.value.trim() + " #" + t).trim() + " "; run(); input.focus(); } }, "#" + t + " " + res.tagFacets[t]));
                });
            }
            facets.hidden = !res;
            /* note: spelling suggestion / partial / classification */
            XN.clear(note);
            note.hidden = true;
            if (res && res.suggestion) {
                note.hidden = false;
                note.appendChild(document.createTextNode(XN.t("search.did_you_mean") + " "));
                note.appendChild(h("button", { type: "button", onclick: function () { input.value = res.suggestion; st.section = null; run(); input.focus(); } }, res.suggestion));
            } else if (res && res.partial) {
                note.hidden = false;
                note.appendChild(document.createTextNode(XN.t("search.partial")));
            } else if (!res) {
                note.hidden = false;
                note.appendChild(document.createTextNode(XN.t("search.recent") + " "));
                note.appendChild(h("span.pal-tip", XN.t("search.tip_tag")));
                prefixes.filter(function (p) { return p.enabled(mode); }).forEach(function (p) { note.appendChild(h("span.pal-tip", XN.t("search.tip_scope", { prefix: p.list[0] }))); });
            } else if (res.results.length === 0 && st.q.trim().length > 14 && !scopeOf(st.q, mode)) {
                const cls = engine.classify(st.q);
                if (cls) { note.hidden = false; note.appendChild(document.createTextNode(XN.t("search.classify", { section: sectionLabel(cls.section), pct: Math.round(cls.confidence * 100) }))); }
            }
            /* results grouped by section */
            XN.clear(results);
            if (!st.items.length) { results.appendChild(XN.ui.state({ kind: "empty", icon: "search", title: XN.t("search.none_title"), text: XN.t("search.none") })); }
            let lastSection = null;
            st.items.forEach(function (it, i) {
                const sec = it.action ? (it.doc.section || "actions") : (it.doc.section || "other");
                if (sec !== lastSection) {
                    lastSection = sec;
                    const count = res && res.facets[sec] && !st.section ? res.facets[sec] : null;
                    results.appendChild(h("div.pal-group", h("span", !res && sec !== "actions" ? XN.t("search.recent_group") : sectionLabel(sec)), count ? h("span", count) : null));
                }
                const row = h("button.pal-item" + (i === st.sel ? ".sel" : ""), { type: "button", role: "option", "aria-selected": i === st.sel ? "true" : "false", "data-i": i,
                    onclick: function () { choose(i); }, onmousemove: function () { if (st.sel !== i) { st.sel = i; markSel(false); } } },
                    XN.icon(it.doc.icon || "text"), h("div.text", h("div.t", { html: null }), h("div.s")), h("kbd.go", { "aria-hidden": "true" }, "↵"));
                row.querySelector(".t").innerHTML = it.titleHtml;
                row.querySelector(".s").innerHTML = (it.snippet && it.snippet.html) || XN.util.esc(it.doc.meta || "");
                results.appendChild(row);
            });
            drawPreview();
        }

        function markSel(scroll) {
            results.querySelectorAll(".pal-item").forEach(function (el) {
                const on = Number(el.getAttribute("data-i")) === st.sel;
                el.classList.toggle("sel", on);
                el.setAttribute("aria-selected", on ? "true" : "false");
                if (on && scroll) { el.scrollIntoView({ block: "nearest" }); }
            });
            drawPreview();
        }

        function drawPreview() {
            XN.clear(preview);
            const it = st.items[st.sel];
            if (!it) { return; }
            const doc = it.doc;
            preview.appendChild(h("h3", doc.title));
            preview.appendChild(h("div.cluster", XN.ui.tag(sectionLabel(it.action ? doc.section || "actions" : doc.section || "other"), "accent"), doc.meta ? h("span.muted.xs", doc.meta) : null));
            const fields = doc._fields || {};
            Object.keys(fields).filter(function (f) { return f !== "title" && f !== "tags" && fields[f]; }).slice(0, 3).forEach(function (f) {
                const text = (Array.isArray(fields[f]) ? fields[f].join(", ") : String(fields[f])).replace(/\s+/g, " ");
                const holder = h("div.f", h("b", XN.i18n.has("search.field." + f) ? XN.t("search.field." + f) : f), h("div"));
                holder.lastChild.innerHTML = res_highlight(text.slice(0, 220));
                preview.appendChild(holder);
            });
            if (doc.tags && doc.tags.length) { preview.appendChild(h("div.cluster", { style: { marginTop: "10px" } }, doc.tags.map(function (t) { return XN.ui.chip("#" + t); }))); }
            preview.appendChild(h("div.pal-open", h("kbd", "↵"), " ", XN.t("search.hint.open")));
            if (!it.action && engine.related) {
                const rel = engine.related(doc.id, 3);
                if (rel.length) {
                    preview.appendChild(h("div.f", h("b", XN.t("search.related")), rel.map(function (r) { return h("div.small", r.doc.title); })));
                }
            }
        }
        function res_highlight(text) { return st.res ? XN.search.core.highlight(text, st.res.terms) : XN.util.esc(text); }

        function choose(i) {
            const it = st.items[i];
            if (!it) { return; }
            close();
            if (it.doc.run) { it.doc.run(); return; }
            if (it.doc.section !== "actions") {
                const at = recents.findIndex(function (r) { return r.id === it.doc.id; });
                if (at >= 0) { recents.splice(at, 1); }
                recents.unshift({ id: it.doc.id, section: it.doc.section, title: it.doc.title, route: it.doc.route, icon: it.doc.icon, meta: it.doc.meta });
                recents.length = Math.min(recents.length, 5);
            }
            if (it.doc.route) { XN.router.go(it.doc.route); }
        }

        input.addEventListener("input", function () { st.sel = 0; run(); });
        input.addEventListener("keydown", function (ev) {
            if (ev.key === "ArrowDown") { ev.preventDefault(); st.sel = Math.min(st.items.length - 1, st.sel + 1); markSel(true); }
            else if (ev.key === "ArrowUp") { ev.preventDefault(); st.sel = Math.max(0, st.sel - 1); markSel(true); }
            else if (ev.ctrlKey && (ev.key === "n" || ev.key === "N")) { ev.preventDefault(); st.sel = Math.min(st.items.length - 1, st.sel + 1); markSel(true); }
            else if (ev.ctrlKey && (ev.key === "p" || ev.key === "P")) { ev.preventDefault(); st.sel = Math.max(0, st.sel - 1); markSel(true); }
            else if (ev.key === "PageDown") { ev.preventDefault(); st.sel = Math.min(st.items.length - 1, st.sel + PAGE); markSel(true); }
            else if (ev.key === "PageUp") { ev.preventDefault(); st.sel = Math.max(0, st.sel - PAGE); markSel(true); }
            else if (ev.key === "Enter") { ev.preventDefault(); choose(st.sel); }
            else if (ev.key === "Escape") { ev.preventDefault(); ev.stopPropagation(); close(); }
            else if (ev.key === "Tab" && st.res) {
                ev.preventDefault();
                const keys = [null].concat(Object.keys(st.res.facets).sort(function (a, b) { return st.res.facets[b] - st.res.facets[a]; }));
                const at = keys.indexOf(st.section);
                st.section = keys[(at + (ev.shiftKey ? keys.length - 1 : 1)) % keys.length];
                st.sel = 0;
                run();
            } else if (ev.key === "ArrowRight" && st.res && st.res.completion && input.selectionStart === input.value.length) {
                ev.preventDefault();
                input.value += st.res.completion;
                run();
            }
        });
        run();
    }

    /* global shortcuts */
    document.addEventListener("keydown", function (ev) {
        const tag = (ev.target && ev.target.tagName) || "";
        const typing = tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT" || (ev.target && ev.target.isContentEditable);
        if ((ev.ctrlKey || ev.metaKey) && ev.key.toLowerCase() === "k") { ev.preventDefault(); if (overlay) { close(); } else { open(); } }
        else if (ev.key === "/" && !typing && !overlay && !ev.ctrlKey && !ev.metaKey) { ev.preventDefault(); open(); }
        else if (ev.key === "Escape" && overlay) { close(); }
    });
})();
