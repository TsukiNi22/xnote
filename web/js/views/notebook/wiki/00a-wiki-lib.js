/* xnote POC - Notebook wiki logic, DOM-free (tested by tests/notebook/notebook.test.js): fuzzy match, editor completion triggers
   ([[page, [[page#heading, #tag, @person, /command), slash command snippets, headings, page tree, translation status.
   Namespace: XN.notebook.wikiLib. */
(function () {
    "use strict";

    const XN = window.XN;
    const nb = (XN.notebook = XN.notebook || {});
    const lib = (nb.wikiLib = {});

    function fold(text) { return String(text).normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase(); }
    lib.fold = fold;

    /* ---------- Fuzzy match: score >= 0, or -1 when the letters of the query are not all found in order ---------- */
    lib.fuzzy = function (query, text) {
        const q = fold(query).trim();
        const s = fold(text);
        if (!q) { return 0; }
        if (s === q) { return 1000; }
        if (s.indexOf(q) === 0) { return 800 - s.length; }
        const word = s.indexOf(" " + q);
        if (word >= 0) { return 600 - word; }
        const part = s.indexOf(q);
        if (part >= 0) { return 400 - part; }
        let at = 0;
        let gaps = 0;
        for (let i = 0; i < q.length; i += 1) {
            if (q[i] === " ") { continue; }
            const found = s.indexOf(q[i], at);
            if (found < 0) { return -1; }
            gaps += found - at;
            at = found + 1;
        }
        return Math.max(1, 200 - gaps);
    };
    /* items sorted by score then name; keyFn(item) -> the searched text */
    lib.rank = function (query, items, keyFn, limit) {
        return items.map(function (item, i) { return { item: item, score: lib.fuzzy(query, keyFn(item)), i: i }; })
            .filter(function (x) { return x.score >= 0; })
            .sort(function (a, b) { return b.score - a.score || (query ? keyFn(a.item).localeCompare(keyFn(b.item)) : a.i - b.i); })
            .slice(0, limit || 8).map(function (x) { return x.item; });
    };

    /* ---------- Completion triggers: what the caret is typing -> {type, start, query, page?} or null ---------- */
    lib.trigger = function (text, caret) {
        const before = String(text).slice(0, caret);
        const lineStart = before.lastIndexOf("\n") + 1;
        const line = before.slice(lineStart);
        const open = line.lastIndexOf("[[");
        if (open >= 0 && line.indexOf("]]", open) < 0) {
            const inner = line.slice(open + 2);
            if (inner.indexOf("|") >= 0) { return null; }
            const hash = inner.indexOf("#");
            if (hash >= 0) { return { type: "heading", start: lineStart + open, page: inner.slice(0, hash), query: inner.slice(hash + 1) }; }
            return { type: "page", start: lineStart + open, query: inner };
        }
        let m = /^(\s*)\/([\w-]*)$/.exec(line);
        if (m) { return { type: "slash", start: lineStart + m[1].length, query: m[2] }; }
        m = /(^|[\s(])#([\wÀ-ɏ-]*)$/.exec(line);
        if (m) {
            const at = lineStart + line.length - m[2].length - 1;
            if (m[2] === "" && /^#*$/.test(line.trim())) { return null; } // a Markdown title being typed
            return { type: "tag", start: at, query: m[2] };
        }
        m = /(^|[\s(])@([\wÀ-ɏ-]*)$/.exec(line);
        if (m) { return { type: "person", start: lineStart + line.length - m[2].length - 1, query: m[2] }; }
        return null;
    };
    /* the text a completion writes; value: page title | {page, heading} | tag | person name | slash command id */
    lib.completionText = function (trigger, value) {
        if (trigger.type === "page") { return "[[" + value + "]]"; }
        if (trigger.type === "heading") { return "[[" + trigger.page + "#" + value + "]]"; }
        if (trigger.type === "tag") { return "#" + value + " "; }
        if (trigger.type === "person") { return "[[" + value + "|@" + value + "]] "; }
        return String(value);
    };
    /* replace the trigger with `insert`; "$|" in the insert marks where the caret goes; a "]]" right after is consumed */
    lib.apply = function (text, caret, trigger, insert) {
        let after = String(text).slice(caret);
        if ((trigger.type === "page" || trigger.type === "heading") && after.indexOf("]]") === 0) { after = after.slice(2); }
        const mark = insert.indexOf("$|");
        const clean = mark >= 0 ? insert.slice(0, mark) + insert.slice(mark + 2) : insert;
        const head = String(text).slice(0, trigger.start);
        return { text: head + clean + after, caret: head.length + (mark >= 0 ? mark : clean.length) };
    };

    /* ---------- Slash commands: insert a block ---------- */
    lib.SLASH = [
        { id: "h2", icon: "text", words: "title heading titre", snippet: "## $|" },
        { id: "h3", icon: "text", words: "subtitle heading sous-titre", snippet: "### $|" },
        { id: "list", icon: "list", words: "bullet list liste puces", snippet: "- $|" },
        { id: "todo", icon: "checkbox", words: "task checkbox tache case", snippet: "- [ ] $|" },
        { id: "numbered", icon: "list", words: "ordered numbered numerotee", snippet: "1. $|" },
        { id: "quote", icon: "text", words: "quote citation", snippet: "> $|" },
        { id: "callout", icon: "info", words: "callout note warning encadre", snippet: "> [!note] $|" },
        { id: "code", icon: "code", words: "code snippet", snippet: "~~~\n$|\n~~~" },
        { id: "table", icon: "table", words: "table grid tableau", snippet: "| $| |  |\n|---|---|\n|  |  |" },
        { id: "link", icon: "link", words: "page link reference lien", snippet: "[[$|" },
        { id: "image", icon: "image", words: "image photo picture", snippet: "![$|](media:)", media: "image" },
        { id: "screenshot", icon: "image", words: "screenshot capture ecran", snippet: "![Screenshot: $|](media:)", media: "image" },
        { id: "gif", icon: "gif", words: "gif animation", snippet: "![$|](media:)", media: "gif" },
        { id: "video", icon: "video", words: "video movie film", snippet: "![$|](media:)", media: "video" },
        { id: "model", icon: "cube", words: "3d model modele mesh stl gltf", snippet: "![$|](media:)", media: "3d" },
        { id: "database", icon: "database", words: "database table base donnees embed", snippet: "![$|](media:table-)", media: "table" },
        { id: "divider", icon: "minus", words: "divider rule separator separateur", snippet: "---\n$|" },
        { id: "date", icon: "calendar", words: "date today aujourd'hui", snippet: "" },
    ];
    lib.slash = function (query, labelOf) {
        return lib.rank(query, lib.SLASH, function (c) { return query ? bestText(query, [c.id, labelOf ? labelOf(c.id) : "", c.words]) : c.id; }, lib.SLASH.length);
    };
    function bestText(query, texts) {
        let best = texts[0];
        let score = -1;
        texts.forEach(function (text) {
            const s = lib.fuzzy(query, text);
            if (s > score) { score = s; best = text; }
        });
        return best;
    }
    /* the snippet of a media command once its medium is picked */
    lib.mediaSnippet = function (command, mediaId, caption) {
        const prefix = command === "database" ? "table-" : "";
        const label = command === "screenshot" ? "Screenshot: " + caption : caption;
        return "![" + String(label).replace(/[\[\]]/g, "") + "](media:" + prefix + mediaId + ")\n$|";
    };

    /* ---------- Headings of a Markdown source (code fences skipped) ---------- */
    lib.headings = function (body) {
        const out = [];
        let fence = false;
        String(body).split("\n").forEach(function (line, n) {
            if (/^(```|~~~)/.test(line)) { fence = !fence; return; }
            if (fence) { return; }
            const m = /^(#{1,6})\s+(.*?)\s*#*$/.exec(line);
            if (m) { out.push({ level: m[1].length, text: m[2].replace(/[*_`]/g, "").replace(/\[\[([^\]|]+\|)?([^\]]+)\]\]/g, "$2"), line: n }); }
        });
        return out;
    };

    /* ---------- Page tree: sections (folders) in a fixed order, then the others by name; pinned pages first ---------- */
    lib.tree = function (pages, order) {
        const groups = {};
        pages.forEach(function (p) { (groups[p.folder] = groups[p.folder] || []).push(p); });
        const rank = function (name) { const i = (order || []).indexOf(name); return i < 0 ? 1000 : i; };
        return Object.keys(groups).sort(function (a, b) { return rank(a) - rank(b) || a.localeCompare(b); }).map(function (name) {
            const list = groups[name].slice().sort(function (a, b) { return (b.pinned ? 1 : 0) - (a.pinned ? 1 : 0) || a.title.localeCompare(b.title); });
            return { folder: name, pages: list, count: list.length };
        });
    };

    /* ---------- Multi-language page content: page.lang = the source language, page.tr[lang] = {title, body} ---------- */
    lib.LANGS = ["en", "fr"];
    /* the languages a page offers: the content languages of the settings, plus the ones it holds */
    lib.langs = function (page) {
        const out = (XN.content ? XN.content.langs() : lib.LANGS).slice();
        [lib.sourceLang(page)].concat(Object.keys(page.tr || {})).forEach(function (l) { if (out.indexOf(l) < 0) { out.push(l); } });
        return out;
    };
    /* the bodies of a page as a multi-language value of XN.content */
    lib.bodies = function (page) {
        const out = {};
        out[lib.sourceLang(page)] = page.body;
        Object.keys(page.tr || {}).forEach(function (l) { if (page.tr[l].body) { out[l] = page.tr[l].body; } });
        return out;
    };
    lib.sourceLang = function (page) { return page.lang || "en"; };
    lib.translated = function (page, lang) {
        return lang === lib.sourceLang(page) || !!(page.tr && page.tr[lang] && String(page.tr[lang].body || "").trim());
    };
    lib.text = function (page, lang) {
        if (lang !== lib.sourceLang(page) && lib.translated(page, lang)) { return { title: page.tr[lang].title || page.title, body: page.tr[lang].body, translated: true, lang: lang }; }
        return { title: page.title, body: page.body, translated: lang === lib.sourceLang(page), lang: lib.sourceLang(page) };
    };
    lib.setText = function (page, lang, title, body) {
        if (lang === lib.sourceLang(page)) { page.title = title || page.title; page.body = body; return; }
        page.tr = page.tr || {};
        if (!String(body).trim()) { delete page.tr[lang]; return; }
        page.tr[lang] = { title: title || page.title, body: body };
    };

    lib.words = function (text) { return String(text).replace(/(?:```|~~~)[\s\S]*?(?:```|~~~)/g, " ").split(/\s+/).filter(function (w) { return /[\wÀ-ɏ]/.test(w); }).length; };
    lib.minutes = function (text) { return Math.max(1, Math.round(lib.words(text) / 220)); };
})();
