/* xnote POC - multi-language content. A value is one of:
     {en: "...", fr: "...", ...}   one text per content language
     {universal: x}                one value for every language (images, 3D models, media)
     anything else                 not multi-language: universal as it is
   State keys (set in the settings): content.defaultLang, content.langs, content.fallback ("default" | "any" | "hide"),
   content.untranslatedTags.
     XN.content.pick(value, lang?) -> {value, lang, wanted, translated, universal}   (lang defaults to the interface language)
     XN.content.text(value, lang?) -> pick(...).value
     XN.content.set(value, lang, text), universal(value, on), isUniversalKind(type), status(value), defaultLang(), langs(), name(id)
     XN.ui.content(value, {lang, class}) -> node: the value, then the "not translated (FR)" tag when needed
     XN.ui.langTag(pick) -> that greyed tag, or null
     XN.ui.langEditor({value, label, multiline, rows, universal: false to hide the toggle, onChange(value)}) -> node with
       .value() and .input (language tabs, "+", universal toggle, translation status) */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const content = (XN.content = {});
    const CODE = /^[a-z]{2}$/;

    content.LANGS = [{ id: "en", name: "English" }, { id: "fr", name: "Français" }, { id: "de", name: "Deutsch" }, { id: "es", name: "Español" }, { id: "it", name: "Italiano" }];
    content.UNIVERSAL_KINDS = ["image", "gif", "video", "audio", "pdf", "3d", "model", "media", "file"];
    content.isUniversalKind = function (type) { return content.UNIVERSAL_KINDS.indexOf(String(type)) >= 0; };
    content.name = function (id) {
        const found = content.LANGS.filter(function (l) { return l.id === id; })[0];
        return found ? found.name : String(id).toUpperCase();
    };
    content.defaultLang = function () { return XN.state.get("content.defaultLang") || "en"; };
    /* the content languages of the settings, the default one first */
    content.langs = function () {
        const first = content.defaultLang();
        const set = XN.state.get("content.langs");
        return [first].concat((Array.isArray(set) ? set : ["en", "fr"]).filter(function (l) { return l !== first; }));
    };

    function shape(value) {
        if (!value || typeof value !== "object" || Array.isArray(value)) { return "plain"; }
        const keys = Object.keys(value);
        if (keys.length === 1 && keys[0] === "universal") { return "universal"; }
        return keys.length && keys.every(function (k) { return CODE.test(k); }) ? "langs" : "plain";
    }
    function filled(v) { return v !== undefined && v !== null && v !== ""; }
    content.isMulti = function (value) { return shape(value) === "langs"; };

    content.pick = function (value, lang) {
        const wanted = lang || XN.i18n.lang;
        const kind = shape(value);
        if (kind !== "langs") { return { value: kind === "universal" ? value.universal : value, lang: null, wanted: wanted, translated: true, universal: true }; }
        function result(from) { return { value: from ? value[from] : "", lang: from, wanted: wanted, translated: from === wanted, universal: false }; }
        if (filled(value[wanted])) { return result(wanted); }
        const fallback = XN.state.get("content.fallback") || "default";
        if (fallback === "hide") { return result(null); }
        const first = content.defaultLang();
        if (filled(value[first])) { return result(first); }
        const any = Object.keys(value).filter(function (k) { return filled(value[k]); })[0];
        return result(fallback === "any" && any ? any : null);
    };
    content.text = function (value, lang) { const v = content.pick(value, lang).value; return v === undefined || v === null ? "" : v; };
    /* a new value with this language changed; a plain value becomes the text of the default language first */
    content.set = function (value, lang, text) {
        const kind = shape(value);
        if (kind === "universal") { return { universal: text }; }
        let out = {};
        if (kind === "langs") { out = Object.assign(out, value); } else if (filled(value)) { out[content.defaultLang()] = value; }
        out[lang] = text;
        return out;
    };
    /* on: one value for every language (the default-language one is kept); off: back to the default language */
    content.universal = function (value, on) {
        const kind = shape(value);
        if (on) {
            if (kind === "universal") { return value; }
            return { universal: kind === "langs" ? content.text(value, content.defaultLang()) : (value || "") };
        }
        if (kind === "langs") { return value; }
        const out = {};
        out[content.defaultLang()] = kind === "universal" ? value.universal : (value || "");
        return out;
    };
    /* {universal, done, total, missing: [lang], langs: [{lang, ok}]} over the content languages (and the ones the value holds) */
    content.status = function (value) {
        if (shape(value) !== "langs" && !(value === "" || value === undefined || value === null)) { return { universal: true, done: 1, total: 1, missing: [], langs: [] }; }
        const all = content.langs();
        Object.keys(value || {}).forEach(function (k) { if (all.indexOf(k) < 0) { all.push(k); } });
        const langs = all.map(function (l) { return { lang: l, ok: !!value && filled(value[l]) }; });
        const missing = langs.filter(function (x) { return !x.ok; }).map(function (x) { return x.lang; });
        return { universal: false, done: langs.length - missing.length, total: langs.length, missing: missing, langs: langs };
    };

    ui.langTag = function (picked) {
        if (!picked || picked.translated || picked.universal || XN.state.get("content.untranslatedTags") === false) { return null; }
        const code = String(picked.wanted).toUpperCase();
        return h("span.tag.lang-tag", { title: picked.lang ? XN.t("content.shown_in", { name: content.name(picked.lang) }) : XN.t("content.hidden", { lang: code }) },
            XN.t("content.not_translated", { lang: code }));
    };
    ui.content = function (value, opts) {
        opts = opts || {};
        const picked = content.pick(value, opts.lang);
        return h("span.ml" + (opts.class ? "." + opts.class : ""), h("span", { lang: picked.lang || null }, picked.value || ""), ui.langTag(picked));
    };

    /* ---------- Editor ---------- */
    ui.langEditor = function (opts) {
        opts = opts || {};
        const start = shape(opts.value);
        let value = start === "plain" ? content.set(opts.value, content.defaultLang(), opts.value || "") : Object.assign({}, opts.value);
        const extra = []; // languages added with "+" and still empty
        let lang = content.defaultLang();
        const labelId = XN.util.uid("ml");
        const input = h(opts.multiline ? "textarea" : "input", { type: opts.multiline ? null : "text", rows: opts.multiline ? (opts.rows || 4) : null, "aria-labelledby": labelId, autocomplete: "off" });
        const tabs = h("div.tabs.ml-tabs", { role: "tablist", "aria-label": XN.t("content.langs") });
        const status = h("small.field-msg.ml-status", { "aria-live": "polite" });
        const toggle = h("input", { type: "checkbox", checked: shape(value) === "universal" });
        const node = h("div.ml-editor", h("div.ml-head", h("span.ml-label", { id: labelId }, opts.label || ""), tabs,
            opts.universal === false ? null : h("label.ml-universal", toggle, h("span", XN.t("content.universal")))), input, status);

        function isUniversal() { return shape(value) === "universal"; }
        function listed() {
            const out = content.status(value).langs.map(function (x) { return x.lang; });
            extra.forEach(function (l) { if (out.indexOf(l) < 0) { out.push(l); } });
            return out;
        }
        function changed() { if (opts.onChange) { opts.onChange(value); } }
        function paintStatus() {
            if (isUniversal()) { status.textContent = XN.t("content.universal_note"); return; }
            const st = content.status(value);
            const tail = st.missing.length ? XN.t("content.missing", { list: st.missing.map(function (l) { return l.toUpperCase(); }).join(", ") }) : XN.t("content.complete");
            status.textContent = XN.t("content.status", { done: st.done, total: st.total }) + " - " + tail;
            tabs.querySelectorAll("[role=tab]").forEach(function (tab) {
                const id = tab.getAttribute("data-lang");
                if (!id) { return; }
                const ok = filled(value[id]);
                tab.classList.toggle("ml-missing", !ok);
                tab.setAttribute("aria-label", XN.t(ok ? "content.tab_ok" : "content.tab_missing", { name: content.name(id) }));
            });
        }
        function show(next, focusTab) {
            lang = next;
            paint();
            const tab = tabs.querySelector("[data-lang=\"" + next + "\"]");
            if (focusTab && tab) { tab.focus(); }
        }
        function addButton(have) {
            const rest = content.LANGS.filter(function (l) { return have.indexOf(l.id) < 0; });
            if (!rest.length) { return null; }
            const button = h("button.ml-add", { type: "button", role: "tab", "aria-selected": "false", "aria-haspopup": "menu", title: XN.t("content.add_lang"), "aria-label": XN.t("content.add_lang"),
                onclick: function () {
                    ui.menu(button, rest.map(function (l) { return { label: l.name, onClick: function () { extra.push(l.id); show(l.id, true); } }; }));
                } }, XN.icon("plus"));
            return button;
        }
        function paint() {
            XN.clear(tabs);
            const universal = isUniversal();
            tabs.hidden = universal;
            if (!universal) {
                const have = listed();
                have.forEach(function (id) {
                    tabs.appendChild(h("button" + (id === lang ? ".on" : ""), { type: "button", role: "tab", "aria-selected": id === lang ? "true" : "false", "data-lang": id, "data-label": id,
                        onclick: function () { show(id, true); } }, id.toUpperCase()));
                });
                const add = addButton(have);
                if (add) { tabs.appendChild(add); }
            }
            const text = universal ? value.universal : value[lang];
            input.value = text || "";
            input.setAttribute("lang", universal ? "" : lang);
            input.setAttribute("placeholder", !universal && lang !== content.defaultLang() ? (value[content.defaultLang()] || "") : "");
            paintStatus();
        }
        input.addEventListener("input", function () {
            value = content.set(value, lang, input.value);
            paintStatus();
            changed();
        });
        toggle.addEventListener("change", function () {
            value = content.universal(value, !!toggle.checked);
            lang = content.defaultLang();
            paint();
            changed();
        });
        paint();
        node.input = input;
        node.el = node;
        /* what to store: empty languages are dropped */
        node.value = function () {
            if (isUniversal()) { return value; }
            const out = {};
            Object.keys(value).forEach(function (k) { if (filled(value[k])) { out[k] = value[k]; } });
            return out;
        };
        node.lang = function () { return lang; };
        return node;
    };

    /* ---------- Small demo (palette entry, ?demo=content) ---------- */
    content.demo = function () {
        let title = { en: "Tide gauge maintenance", fr: "Entretien du marégraphe", de: "" };
        delete title.de;
        let body = { en: "Rinse the sensor with fresh water every Monday." };
        let media = { universal: "tide-gauge.glb" };
        const preview = h("div.stack.ml-preview");
        function draw() {
            XN.clear(preview);
            content.langs().forEach(function (l) {
                preview.appendChild(h("div.ml-line", h("span.tag", l.toUpperCase()), h("div.stack", h("b", ui.content(title, { lang: l })), ui.content(body, { lang: l }), h("span.muted.small", content.text(media, l)))));
            });
        }
        const a = ui.langEditor({ label: XN.t("content.demo.field"), value: title, onChange: function (v) { title = v; draw(); } });
        const b = ui.langEditor({ label: XN.t("content.demo.body"), value: body, multiline: true, rows: 3, onChange: function (v) { body = v; draw(); } });
        const c = ui.langEditor({ label: XN.t("content.demo.media"), value: media, onChange: function (v) { media = v; draw(); } });
        draw();
        const parts = [a, b, c];
        if (ui.authorField) { parts.push(ui.authorField({})); }
        parts.push(h("div.muted.small", XN.t("content.demo.preview")), preview);
        if (ui.editedBy) { parts.push(ui.editedBy({ author: XN.author.get(), date: XN.util.today() })); }
        return ui.modal({ title: XN.t("content.demo.title"), width: 640, body: h("div.stack-l", parts), actions: [{ label: XN.t("ui.close") }] });
    };
    XN.palette.addSource(function () {
        return [{ id: "demo:content", section: "settings", title: XN.t("content.demo.title"), meta: XN.t("content.demo.meta"), icon: "globe", run: content.demo, tags: [] }];
    });
})();
