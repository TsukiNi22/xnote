/* xnote POC - Notebook > Wiki editor: Markdown with a completion popup ([[page, [[page#heading, #tag, @person, /blocks),
   block pickers for media and tables, preview beside or instead of the source, one draft per language, section, tags, author.
   nb.wikiEditor(ctx, page) -> node. A draft stays (in memory) until the server confirmed the save: nothing typed is dropped on a
   refused or unanswered one. XN.drafts.dirty() -> a draft holds unsaved text;  XN.drafts.clear() (lock, wipe). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;
    const lib = nb.wikiLib;
    const MAX_SUGGEST = 8;

    /* ---------- Suggestions of a trigger: [{label, hint, icon, insert | command}] ---------- */
    nb.suggestions = function (trigger, page, text) {
        const data = nb.data();
        const q = trigger.query;
        if (trigger.type === "page") {
            const found = nb.kit.rank(q, data.pages, function (p) { return p.title; }, MAX_SUGGEST).map(function (p) { return { label: p.title, hint: p.folder, icon: "wiki", insert: lib.completionText(trigger, p.title) }; });
            if (q.trim() && !nb.pageByTarget(q)) { found.push({ label: t("nb.edit.create_page", { title: q.trim() }), hint: "", icon: "plus", insert: lib.completionText(trigger, q.trim()) }); }
            return found;
        }
        if (trigger.type === "heading") {
            const target = trigger.page ? nb.pageByTarget(trigger.page) : page;
            if (!target) { return []; }
            const body = target === page && text !== undefined ? text : target.body;
            return nb.kit.rank(q, lib.headings(body).filter(function (x) { return x.level > 1; }), function (x) { return x.text; }, MAX_SUGGEST)
                .map(function (x) { return { label: x.text, hint: "H" + x.level, icon: "hash", insert: lib.completionText({ type: "heading", page: trigger.page }, x.text) }; });
        }
        if (trigger.type === "tag") {
            const counts = nb.tagCounts();
            data.journal.forEach(function (j) { (j.tags || []).forEach(function (tag) { counts[tag] = (counts[tag] || 0) + 1; }); });
            const tags = Object.keys(counts).sort(function (a, b) { return counts[b] - counts[a] || a.localeCompare(b); });
            const found = nb.kit.rank(q, tags, function (x) { return x; }, MAX_SUGGEST).map(function (x) { return { label: "#" + x, hint: String(counts[x]), icon: "tag", insert: lib.completionText(trigger, x) }; });
            if (q && tags.indexOf(q) < 0) { found.push({ label: t("nb.edit.create_tag", { tag: q }), hint: "", icon: "plus", insert: lib.completionText(trigger, q) }); }
            return found;
        }
        if (trigger.type === "person") {
            const names = (data.people || []).slice();
            data.pages.filter(function (p) { return p.folder === "People"; }).forEach(function (p) { if (names.indexOf(p.title) < 0) { names.push(p.title); } });
            return nb.kit.rank(q, names, function (x) { return x; }, MAX_SUGGEST).map(function (x) { return { label: "@" + x, hint: nb.pageByTarget(x) ? "" : t("nb.wiki.missing"), icon: "user", insert: lib.completionText(trigger, x) }; });
        }
        return lib.slash(q, function (id) { return t("nb.slash." + id); }).map(function (c) {
            return { label: t("nb.slash." + c.id), hint: "/" + c.id, icon: c.icon, command: c, insert: c.id === "date" ? XN.util.today() : c.snippet };
        });
    };

    /* pixel position of the caret line inside a textarea, measured on a hidden copy: {left, top (bottom of the line), line} */
    function caretPos(area, at) {
        if (!window.getComputedStyle || !area.offsetWidth) { return { left: 0, top: 24, line: 20 }; }
        const style = window.getComputedStyle(area);
        const mirror = h("div.nb-mirror", { "aria-hidden": "true" });
        ["fontFamily", "fontSize", "fontWeight", "lineHeight", "letterSpacing", "paddingTop", "paddingRight", "paddingBottom", "paddingLeft", "borderTopWidth", "borderLeftWidth", "boxSizing", "tabSize"]
            .forEach(function (p) { mirror.style[p] = style[p]; });
        mirror.style.width = area.offsetWidth + "px";
        mirror.textContent = area.value.slice(0, at);
        const mark = h("span", "|");
        mirror.appendChild(mark);
        area.parentNode.appendChild(mirror);
        const line = parseFloat(style.lineHeight) || 20;
        const out = { left: mark.offsetLeft - area.scrollLeft, top: mark.offsetTop - area.scrollTop + line, line: line };
        mirror.remove();
        return out;
    }

    let openPopup = null; // close() of the popup on screen: a redraw or another view must not leave it in <body>
    function closePopup() { if (openPopup) { openPopup(); } }
    XN.bus.on("route", closePopup);
    if (window.addEventListener) { window.addEventListener("resize", closePopup); }

    /* The completion popup of a textarea. It looks and behaves like the shared one (XN.ui.completion, which only completes a
       whole single-line field): same classes, a child of <body> placed at the caret, Up / Down or Ctrl+P / Ctrl+N move,
       PageUp / PageDown jump, Tab or Enter accept, Esc closes (Ctrl+Space opens it again). */
    function completion(area, page, onChange) {
        const listId = XN.util.uid("sg");
        let pop = null;
        let state = null;
        let dismissed = -1;
        area.setAttribute("aria-autocomplete", "list");

        function close() {
            state = null;
            if (pop) { pop.remove(); pop = null; }
            if (openPopup === close) { openPopup = null; }
            area.setAttribute("aria-expanded", "false");
            area.removeAttribute("aria-activedescendant");
            area.removeAttribute("aria-controls");
        }
        function select(i) {
            state.at = Math.max(0, Math.min(state.items.length - 1, i));
            Array.prototype.slice.call(pop.querySelectorAll(".xs-item")).forEach(function (el, n) {
                el.classList.toggle("kb-active", n === state.at);
                el.setAttribute("aria-selected", String(n === state.at));
                if (n === state.at && el.scrollIntoView) { el.scrollIntoView({ block: "nearest" }); }
            });
            area.setAttribute("aria-activedescendant", listId + "-" + state.at);
            const count = pop.querySelector(".xs-count");
            if (count) { count.textContent = XN.t("search.count", { i: state.at + 1, n: state.items.length, total: state.items.length }); }
        }
        function step(by) { select((state.at + by + state.items.length) % state.items.length); }
        function put(result) {
            area.value = result.text;
            area.focus();
            area.selectionStart = area.selectionEnd = result.caret;
            onChange();
        }
        function accept(i) {
            const item = state.items[i];
            const trigger = state.trigger;
            const caret = state.caret;
            close();
            if (item.command && item.command.media) {
                put(lib.apply(area.value, caret, trigger, ""));
                pickMedia(item.command, area.selectionStart, function (snippet, at) { put(lib.apply(area.value, at, { type: "slash", start: at }, snippet)); });
                return;
            }
            put(lib.apply(area.value, caret, trigger, item.insert));
            if (item.command && item.command.id === "link") { update(); }
        }
        function marked(text, query) {
            const ranges = query ? XN.search.ranges(query, text) : [];
            return ranges.length ? XN.search.markNodes(text, ranges) : text;
        }
        function row(item, i) {
            return h("div.xs-item", { id: listId + "-" + i, role: "option", "aria-selected": "false",
                onclick: function () { accept(i); }, onmousemove: function () { if (state && state.at !== i) { select(i); } } },
                XN.icon(item.icon), h("span.xs-text", h("span.xs-label", marked(item.label, state.trigger.query))), item.hint ? h("span.xs-source", item.hint) : null);
        }
        /* under the caret line, or above it when there is no room */
        function place() {
            if (!pop || !window.innerHeight || !area.getBoundingClientRect) { return; }
            const box = area.getBoundingClientRect();
            const pos = caretPos(area, state.trigger.start);
            const left = box.left + pos.left;
            const bottom = box.top + pos.top;
            pop.style.maxHeight = "";
            ui.placeMenu(pop, { getBoundingClientRect: function () { return { left: left, right: left, top: bottom - pos.line, bottom: bottom, width: 0, height: pos.line }; } });
            pop.style.maxHeight = "min(340px, " + pop.style.maxHeight + ")";
        }
        function update() {
            const caret = area.selectionStart;
            const trigger = caret === undefined || caret === null ? null : lib.trigger(area.value, caret);
            if (!trigger || trigger.start === dismissed) { close(); return; }
            dismissed = -1;
            const items = nb.suggestions(trigger, page, area.value);
            if (!items.length) { close(); return; }
            state = { trigger: trigger, items: items, caret: caret, at: 0 };
            if (!pop) {
                pop = h("div.xs-pop.nb-suggest", { id: listId, role: "listbox", "aria-label": t("nb.edit.suggestions"), onmousedown: function (ev) { ev.preventDefault(); } });
                document.body.appendChild(pop);
                openPopup = close;
            }
            XN.clear(pop);
            pop.appendChild(h("div.xs-list", items.map(row)));
            pop.appendChild(h("div.xs-foot", h("span.xs-count", { "aria-live": "polite" }), h("span", h("kbd", "Tab"), " ", XN.t("search.hint.accept"))));
            area.setAttribute("aria-expanded", "true");
            area.setAttribute("aria-controls", listId);
            select(0);
            place();
        }
        area.addEventListener("keydown", function (ev) {
            const ctrl = ev.ctrlKey && !ev.altKey && !ev.metaKey;
            if (ctrl && ev.key === " ") { ev.preventDefault(); dismissed = -1; update(); return; }
            if (!state) { return; }
            if (ev.key === "ArrowDown" || (ctrl && (ev.key === "n" || ev.key === "N"))) { step(1); }
            else if (ev.key === "ArrowUp" || (ctrl && (ev.key === "p" || ev.key === "P"))) { step(-1); }
            else if (ev.key === "PageDown") { select(state.at + 8); }
            else if (ev.key === "PageUp") { select(state.at - 8); }
            else if (ev.key === "Enter" || (ev.key === "Tab" && !ev.shiftKey)) { accept(state.at); }
            else if (ev.key === "Escape") { dismissed = state.trigger.start; close(); }
            else { return; }
            ev.preventDefault();
            ev.stopPropagation();
        });
        area.addEventListener("input", update);
        area.addEventListener("click", update);
        area.addEventListener("keyup", function (ev) { if (ev.key === "ArrowLeft" || ev.key === "ArrowRight" || ev.key === "Home" || ev.key === "End") { update(); } });
        area.addEventListener("scroll", place);
        area.addEventListener("blur", close);
        /* a toolbar button: type the trigger at the caret and open the popup */
        function type(text) {
            const at = area.selectionStart || 0;
            const before = area.value.slice(0, at);
            const lead = text === "/" ? (before && !/\n$/.test(before) ? "\n" : "") : (before && !/\s$/.test(before) ? " " : "");
            area.value = before + lead + text + area.value.slice(area.selectionEnd || at);
            area.focus();
            area.selectionStart = area.selectionEnd = at + lead.length + text.length;
            dismissed = -1;
            onChange();
            update();
        }
        return { type: type, update: update, close: close };
    }

    function pickMedia(command, caret, insert) {
        const data = nb.data();
        const isTable = command.media === "table";
        const items = isTable ? data.tables.map(function (x) { return { id: x.id, title: XN.i18n.pick(x.name), icon: "table" }; })
            : data.media.filter(function (m) { return m.type === command.media; }).map(function (m) { return { id: m.id, title: m.title, icon: XN.viewers.icon(m.type) }; });
        const caption = h("input", { type: "text", style: { width: "100%" } });
        let chosen = items[0];
        const options = h("div.nb-picklist", { role: "radiogroup", "aria-label": isTable ? t("nb.edit.pick_table") : t("nb.edit.pick_media", { kind: t("nb.slash." + command.id) }) }, items.map(function (item, i) {
            const input = h("input", { type: "radio", name: "nb-pick", checked: i === 0 });
            input.addEventListener("change", function () { chosen = item; caption.placeholder = item.title; });
            return h("label.nb-pick", input, XN.icon(item.icon), h("span", item.title));
        }));
        caption.placeholder = chosen ? chosen.title : "";
        ui.modal({ title: isTable ? t("nb.edit.pick_table") : t("nb.edit.pick_media", { kind: t("nb.slash." + command.id) }), width: 480,
            body: h("div.stack", options, ui.field(t("nb.edit.caption"), caption)),
            actions: [{ label: t("ui.cancel") }, { label: t("nb.edit.insert"), primary: true, onClick: function () {
                if (chosen) { insert(lib.mediaSnippet(command.id, chosen.id, caption.value.trim() || chosen.title), caret); }
            } }] });
    }

    let drafts = {}; // page id -> draft
    let open = null; // {draft, say(kind)} of the editor drawn last
    XN.drafts = {
        dirty: function () { return Object.keys(drafts).some(function (id) { return drafts[id].dirty; }); },
        clear: function () { drafts = {}; open = null; },
        holds: function (kind, id) { return kind === "pages" && !!drafts[id]; }, // the editor still shows the text
    };
    /* what a save replaces: a difference since the draft began is a change made elsewhere */
    function stamp(page) { return JSON.stringify([page.title, page.body, page.tr || null, page.tags, page.folder]); }
    /* the waiting changes went through: the drafts they held are done */
    XN.bus.on("sync", function (ev) {
        if (ev.pending) { return; }
        Object.keys(drafts).forEach(function (id) {
            const draft = drafts[id];
            const page = draft.waiting ? nb.page(id) : null;
            if (!page || stamp(page) !== draft.base) { return; }
            draft.waiting = false;
            draft.dirty = false;
            if (open && open.draft === draft) { open.say("saved"); }
        });
    });

    function draftOf(ctx, page) {
        const st = ctx.local;
        const kept = drafts[page.id];
        if (kept && kept.dirty) { return kept; }
        const source = lib.sourceLang(page);
        const texts = {};
        lib.langs(page).forEach(function (lang) {
            texts[lang] = lang === source ? { title: page.title, body: page.body }
                : { title: page.tr && page.tr[lang] ? page.tr[lang].title : "", body: page.tr && page.tr[lang] ? page.tr[lang].body : "" };
        });
        drafts[page.id] = { id: page.id, lang: st.editLang || (kept && kept.lang) || source, texts: texts, tags: page.tags.join(" "), folder: page.folder,
            author: kept ? kept.author : nb.kit.defaultAuthor(), dirty: false, base: stamp(page), waiting: false, saving: false, note: "" };
        st.editLang = null;
        return drafts[page.id];
    }

    nb.saveDraft = function (page, draft) {
        const source = lib.sourceLang(page);
        lib.langs(page).forEach(function (lang) {
            const x = draft.texts[lang];
            if (lang === source || x.body.trim() || (page.tr && page.tr[lang])) { lib.setText(page, lang, x.title.trim(), x.body); }
        });
        page.tags = draft.tags.split(/[\s,]+/).map(function (x) { return x.replace(/^#/, ""); }).filter(function (x, i, all) { return x && all.indexOf(x) === i; });
        page.folder = draft.folder || page.folder;
        page.authors = page.authors || [];
        if (page.authors.indexOf(draft.author) < 0) { page.authors = page.authors.filter(function (a) { return a !== "Anonymous"; }).concat([draft.author]); }
        XN.author.remember(draft.author);
        page.updated = XN.util.today();
    };

    nb.wikiEditor = function (ctx, page) {
        closePopup();
        const draft = draftOf(ctx, page);
        const source = lib.sourceLang(page);
        const text = draft.texts[draft.lang];
        const mode = XN.state.get("nbEditMode") || "split";
        const area = h("textarea.nb-source", { rows: 24, "aria-label": t("nb.edit.source"), spellcheck: "false", "data-fk": "source", role: "combobox", "aria-expanded": "false" });
        area.value = text.body;
        const preview = h("div.nb-prose.nb-preview");
        function drawPreview() {
            XN.clear(preview);
            const holder = h("div");
            nb.kit.body(holder, area.value, { light: mode === "split", idPrefix: "pv-" });
            preview.appendChild(holder);
        }
        const redraw = XN.util.debounce(drawPreview, 200);
        function touch() { draft.dirty = true; draft.waiting = false; }
        function changed() { text.body = area.value; touch(); if (mode !== "write") { redraw(); } }
        const popup = completion(area, page, changed);
        area.addEventListener("input", changed);

        const title = h("input.nb-title-input", { type: "text", value: text.title, placeholder: page.title, "aria-label": t("nb.edit.title"), "data-fk": "title" });
        title.addEventListener("input", function () { text.title = title.value; touch(); });
        const tags = h("input", { type: "text", value: draft.tags, "data-fk": "tags" });
        tags.addEventListener("input", function () { draft.tags = tags.value; touch(); });
        const folder = h("select", { "data-fk": "folder" }, (ctx.data.sections || []).map(function (s) { return h("option", { value: s, selected: s === draft.folder }, s); }));
        folder.addEventListener("change", function () { draft.folder = folder.value; touch(); });

        function leave() { delete drafts[page.id]; open = null; ctx.go(XN.router.href("notebook.wiki", page.id)); }
        function cancel() { if (!draft.dirty) { leave(); return; } ui.confirmDanger(t("nb.edit.unsaved_title"), t("nb.edit.unsaved_text"), leave, t("nb.edit.leave")); }
        const status = h("p.nb-save-state", { role: "status" });
        function say(note) {
            draft.note = note;
            status.textContent = note ? t("nb.edit." + note) : "";
        }
        open = { draft: draft, say: say };
        say(draft.note);
        /* "Saved" only once the server confirmed it; else the editor and its text stay */
        function save() {
            if (draft.saving) { return; }
            if (stamp(page) !== draft.base) { // changed elsewhere since the draft began: overwrite only when asked again
                draft.base = stamp(page);
                say("elsewhere");
                return;
            }
            draft.saving = true;
            nb.saveDraft(page, draft);
            ctx.local.lang = ctx.local.lang || {};
            ctx.local.lang[page.id] = draft.lang;
            say("saving");
            const sent = stamp(page);
            const at = XN.router.current.hash;
            XN.store.save("pages", page).then(function () {
                draft.saving = false;
                if (drafts[page.id] !== draft) { return; }
                draft.base = sent;
                if (stamp(page) !== sent) { return; }
                ui.toast(t("nb.edit.saved"));
                if (XN.router.current.hash === at) { leave(); } else { delete drafts[page.id]; }
            }, function (err) {
                draft.saving = false;
                draft.waiting = !!err.pending;
                const now = nb.page(page.id);
                draft.base = now ? stamp(now) : draft.base;
                if (open && open.draft === draft) { open.say(err.pending ? "waiting" : err.status === 409 ? "elsewhere" : "refused"); }
            });
            nb.touch();
        }
        const tool = function (icon, label, insert) {
            return h("button.btn.sm", { type: "button", title: label, onmousedown: function (ev) { ev.preventDefault(); }, onclick: function () { popup.type(insert); } }, XN.icon(icon), h("span", label));
        };
        const langPage = { lang: source, title: page.title, body: draft.texts[source].body, tr: {} };
        lib.langs(page).forEach(function (lang) { if (lang !== source) { langPage.tr[lang] = draft.texts[lang]; } });

        const translating = draft.lang !== source;
        const sourcePane = h("div.nb-pane",
            h("div.nb-edit-tools", { role: "toolbar", "aria-label": t("nb.edit.toolbar") },
                tool("wiki", t("nb.slash.link"), "[["), tool("tag", t("nb.wiki.tags"), "#"), tool("user", t("nb.edit.person"), "@"), tool("plus", t("nb.edit.insert"), "/"),
                translating && !text.body.trim() ? ui.action({ label: t("nb.edit.copy_original"), icon: "copy", sm: true, onClick: function () { text.body = draft.texts[source].body; text.title = text.title || page.title; touch(); nb.kit.redraw(ctx.refresh, "source"); } }) : null),
            h("div.nb-area", area),
            h("div.nb-edit-hint", t("nb.edit.hint")));
        const previewPane = h("div.nb-pane", h("div.nb-pane-head", XN.icon("eye"), t("nb.edit.preview")), preview);
        if (mode !== "write") { drawPreview(); }

        const root = h("div.nb-editor",
            h("div.nb-edit-head",
                title,
                h("div.nb-page-actions",
                    ui.seg(["write", "split", "preview"].map(function (m) { return { value: m, label: t("nb.edit.mode." + m) }; }), mode, function (m) { XN.state.set({ nbEditMode: m }); ctx.refresh(); }, t("nb.edit.mode")),
                    ui.action({ label: t("ui.cancel"), onClick: cancel }),
                    ui.action({ label: t("ui.save"), icon: "check", primary: true, onClick: save }))),
            nb.langTabs(langPage, draft.lang, function (lang) { draft.lang = lang; nb.kit.redraw(ctx.refresh); }),
            translating ? h("p.muted.small", t("nb.edit.source_lang", { lang: nb.langName(source) }) + ". " + t("nb.edit.translation_hint")) : null,
            h("div.nb-edit-fields",
                ui.field(t("nb.edit.folder"), folder),
                ui.field(t("nb.edit.tags"), tags, { help: t("nb.edit.tags_help") }),
                nb.kit.authorField(draft.author, function (v) { draft.author = v; touch(); })),
            status,
            h("div.nb-edit-panes.mode-" + mode, mode === "preview" ? null : sourcePane, mode === "write" ? null : previewPane));
        root.addEventListener("keydown", function (ev) { if ((ev.ctrlKey || ev.metaKey) && ev.key.toLowerCase() === "s") { ev.preventDefault(); save(); } });
        return root;
    };
})();
