/* xnote POC - Notebook > Wiki editor: Markdown with a completion popup ([[page, [[page#heading, #tag, @person, /blocks),
   block pickers for media and tables, preview beside or instead of the source, one draft per language, section, tags, author.
   nb.wikiEditor(ctx, page) -> node. Edits stay in memory. */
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

    /* pixel position of the caret inside a textarea, measured on a hidden copy */
    function caretPos(area, at) {
        if (!window.getComputedStyle || !area.offsetWidth) { return { left: 0, top: 24 }; }
        const style = window.getComputedStyle(area);
        const mirror = h("div.nb-mirror", { "aria-hidden": "true" });
        ["fontFamily", "fontSize", "fontWeight", "lineHeight", "letterSpacing", "paddingTop", "paddingRight", "paddingBottom", "paddingLeft", "borderTopWidth", "borderLeftWidth", "boxSizing", "tabSize"]
            .forEach(function (p) { mirror.style[p] = style[p]; });
        mirror.style.width = area.offsetWidth + "px";
        mirror.textContent = area.value.slice(0, at);
        const mark = h("span", "|");
        mirror.appendChild(mark);
        area.parentNode.appendChild(mirror);
        const out = { left: mark.offsetLeft - area.scrollLeft, top: mark.offsetTop - area.scrollTop + (parseFloat(style.lineHeight) || 20) };
        mirror.remove();
        return out;
    }

    /* the completion popup of a textarea: Up / Down, Enter or Tab insert, Esc closes, Ctrl+Space opens it again */
    function completion(area, page, onChange) {
        const listId = XN.util.uid("sg");
        const list = h("ul.nb-suggest-list", { role: "listbox", id: listId, "aria-label": t("nb.edit.suggestions") });
        const box = h("div.nb-suggest", { hidden: true }, list, h("div.nb-suggest-keys", t("nb.edit.suggest_keys")));
        let state = null;
        let dismissed = -1;
        area.setAttribute("aria-controls", listId);
        area.setAttribute("aria-autocomplete", "list");

        function close() { state = null; box.hidden = true; area.setAttribute("aria-expanded", "false"); area.removeAttribute("aria-activedescendant"); }
        function select(i) {
            state.at = (i + state.items.length) % state.items.length;
            Array.prototype.slice.call(list.children).forEach(function (li, n) {
                li.classList.toggle("kb-active", n === state.at);
                li.setAttribute("aria-selected", String(n === state.at));
            });
            const active = list.children[state.at];
            if (active) { area.setAttribute("aria-activedescendant", active.id); if (active.scrollIntoView) { active.scrollIntoView({ block: "nearest" }); } }
        }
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
        function update() {
            const caret = area.selectionStart;
            const trigger = caret === undefined || caret === null ? null : lib.trigger(area.value, caret);
            if (!trigger || trigger.start === dismissed) { close(); return; }
            dismissed = -1;
            const items = nb.suggestions(trigger, page, area.value);
            state = { trigger: trigger, items: items, caret: caret, at: 0 };
            XN.clear(list);
            items.forEach(function (item, i) {
                list.appendChild(h("li.nb-suggest-item", { role: "option", id: listId + "-" + i,
                    onmousedown: function (ev) { ev.preventDefault(); accept(i); } },
                    XN.icon(item.icon), h("span.nb-suggest-label", item.label), item.hint ? h("span.nb-suggest-hint", item.hint) : null));
            });
            if (!items.length) { list.appendChild(h("li.nb-suggest-empty", t("nb.edit.no_match"))); }
            box.hidden = false;
            area.setAttribute("aria-expanded", "true");
            const pos = caretPos(area, trigger.start);
            box.style.left = Math.max(0, Math.min(pos.left, (area.offsetWidth || 400) - 300)) + "px";
            box.style.top = Math.max(0, Math.min(pos.top + 4, area.offsetHeight || pos.top + 4)) + "px";
            if (items.length) { select(0); }
        }
        area.addEventListener("keydown", function (ev) {
            if ((ev.ctrlKey || ev.metaKey) && ev.key === " ") { ev.preventDefault(); dismissed = -1; update(); return; }
            if (!state) { return; }
            if (ev.key === "Escape") { ev.preventDefault(); ev.stopPropagation(); dismissed = state.trigger.start; close(); return; }
            if (!state.items.length) { return; }
            if (ev.key === "ArrowDown" || (ev.ctrlKey && ev.key === "n")) { ev.preventDefault(); select(state.at + 1); }
            else if (ev.key === "ArrowUp" || (ev.ctrlKey && ev.key === "p")) { ev.preventDefault(); select(state.at - 1); }
            else if (ev.key === "PageDown") { ev.preventDefault(); select(state.items.length - 1); }
            else if (ev.key === "PageUp") { ev.preventDefault(); select(0); }
            else if (ev.key === "Enter" || (ev.key === "Tab" && !ev.shiftKey)) { ev.preventDefault(); accept(state.at); }
        });
        area.addEventListener("input", update);
        area.addEventListener("click", update);
        area.addEventListener("keyup", function (ev) { if (ev.key === "ArrowLeft" || ev.key === "ArrowRight" || ev.key === "Home" || ev.key === "End") { update(); } });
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
        return { node: box, type: type, update: update, close: close };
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

    function draftOf(ctx, page) {
        const st = ctx.local;
        if (st.draft && st.draft.id === page.id) { return st.draft; }
        const source = lib.sourceLang(page);
        const texts = {};
        lib.langs(page).forEach(function (lang) {
            texts[lang] = lang === source ? { title: page.title, body: page.body }
                : { title: page.tr && page.tr[lang] ? page.tr[lang].title : "", body: page.tr && page.tr[lang] ? page.tr[lang].body : "" };
        });
        st.draft = { id: page.id, lang: st.editLang || source, texts: texts, tags: page.tags.join(" "), folder: page.folder, author: nb.kit.defaultAuthor(), dirty: false };
        st.editLang = null;
        return st.draft;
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
        function changed() { text.body = area.value; draft.dirty = true; if (mode !== "write") { redraw(); } }
        const popup = completion(area, page, changed);
        area.addEventListener("input", changed);

        const title = h("input.nb-title-input", { type: "text", value: text.title, placeholder: page.title, "aria-label": t("nb.edit.title"), "data-fk": "title" });
        title.addEventListener("input", function () { text.title = title.value; draft.dirty = true; });
        const tags = h("input", { type: "text", value: draft.tags, "data-fk": "tags" });
        tags.addEventListener("input", function () { draft.tags = tags.value; draft.dirty = true; });
        const folder = h("select", { "data-fk": "folder" }, (ctx.data.sections || []).map(function (s) { return h("option", { value: s, selected: s === draft.folder }, s); }));
        folder.addEventListener("change", function () { draft.folder = folder.value; draft.dirty = true; });

        function leave() { ctx.local.draft = null; ctx.go(XN.router.href("notebook.wiki", page.id)); }
        function cancel() { if (!draft.dirty) { leave(); return; } ui.confirmDanger(t("nb.edit.unsaved_title"), t("nb.edit.unsaved_text"), leave, t("nb.edit.leave")); }
        function save() {
            nb.saveDraft(page, draft);
            ctx.local.lang = ctx.local.lang || {};
            ctx.local.lang[page.id] = draft.lang;
            nb.touch();
            ui.toast(t("nb.edit.saved"));
            leave();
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
                translating && !text.body.trim() ? ui.action({ label: t("nb.edit.copy_original"), icon: "copy", sm: true, onClick: function () { text.body = draft.texts[source].body; text.title = text.title || page.title; draft.dirty = true; nb.kit.redraw(ctx.refresh, "source"); } }) : null),
            h("div.nb-area", area, popup.node),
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
                nb.kit.authorField(draft.author, function (v) { draft.author = v; draft.dirty = true; })),
            h("div.nb-edit-panes.mode-" + mode, mode === "preview" ? null : sourcePane, mode === "write" ? null : previewPane));
        root.addEventListener("keydown", function (ev) { if ((ev.ctrlKey || ev.metaKey) && ev.key.toLowerCase() === "s") { ev.preventDefault(); save(); } });
        return root;
    };
})();
