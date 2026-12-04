/* xnote POC - who writes. The default name is the author.default setting ("Anonymous" until changed).
     XN.author.get(), set(name), known(), remember(name), addSource(() => [names]), stamp(name?) -> {author, date}
     XN.ui.authorField({value, label, help, names, onChange(name)}) -> the field of every edit form: node with .input and .value()
       (never empty: the default name is used)
     XN.ui.editedBy({author, date} | name, date?) -> node "edited by <name>, <date>" for histories */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const MAX = 40;
    const remembered = [];
    const sources = [];
    const author = (XN.author = { DEFAULT: "Anonymous" });

    function clean(name) { return String(name || "").replace(/\s+/g, " ").trim().slice(0, MAX); }
    author.get = function () { return clean(XN.state.get("author.default")) || author.DEFAULT; };
    author.set = function (name) { XN.state.set({ "author.default": clean(name) || author.DEFAULT }); };
    author.remember = function (name) {
        const n = clean(name);
        if (n && remembered.indexOf(n) < 0) { remembered.push(n); }
    };
    author.addSource = function (fn) { sources.push(fn); };
    author.known = function () {
        const out = [author.get()];
        sources.reduce(function (all, fn) { return all.concat(fn() || []); }, remembered.concat(author.DEFAULT)).forEach(function (name) {
            const n = clean(name);
            if (n && out.indexOf(n) < 0) { out.push(n); }
        });
        return out;
    };
    author.stamp = function (name) {
        const n = clean(name) || author.get();
        author.remember(n);
        return { author: n, date: XN.util.today() };
    };

    ui.authorField = function (opts) {
        opts = opts || {};
        const fallback = author.get();
        const input = h("input", { type: "text", value: clean(opts.value) || fallback, maxlength: String(MAX), autocomplete: "off", spellcheck: "false", "data-focus-key": "author" });
        const node = ui.field(opts.label || XN.t("author.label"), input, { help: opts.help || XN.t("author.help", { name: fallback }) });
        ui.completion(input, { items: function () { return author.known().concat(opts.names || []).filter(function (n, i, all) { return all.indexOf(n) === i; }); }, source: XN.t("author.source") });
        node.value = function () { return clean(input.value) || fallback; };
        input.addEventListener("focus", function () { if (input.select) { input.select(); } });
        input.addEventListener("change", function () {
            author.remember(input.value);
            if (opts.onChange) { opts.onChange(node.value()); }
        });
        return node;
    };

    ui.editedBy = function (entry, date) {
        const name = clean(entry && typeof entry === "object" ? entry.author || entry.by : entry) || author.DEFAULT;
        const when = date || (entry && typeof entry === "object" ? entry.date : null);
        return h("span.edited-by.muted.small", XN.t("author.edited_by", { name: name }) + (when ? ", " + XN.i18n.date(when) : ""));
    };
})();
