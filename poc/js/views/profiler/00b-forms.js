/* xnote POC - Profiler: the edit drawer shared by the profile sections and the text tool, and the author of a change.
   XN.profiler.formDrawer({title, fields: [{key, label, type: text | date | textarea | lines | select | check | password | number,
   options: [{value, label}], required, help}], values, author: true, check(values) -> {key: error} | null, onSave(values, stamp)}). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    let lastAuthor = "Analyst A. Moreau";

    function authors() {
        const seen = {};
        pr.data().entities.forEach(function (e) { e.attrs.forEach(function (a) { seen[a.author] = true; }); });
        seen[lastAuthor] = true;
        return Object.keys(seen).sort();
    }
    pr.stamp = function (author) { if (author) { lastAuthor = author; } return { author: lastAuthor, date: pr.today() }; };

    /* the shared author field when the shell has it, else a text input with the known authors: {node, value()} */
    pr.authorField = function () {
        if (ui.authorField) {
            const node = ui.authorField({ value: lastAuthor, onChange: function (v) { lastAuthor = v || lastAuthor; } });
            const input = node.input || (node.querySelector && node.querySelector("input, select")) || node;
            return { node: node, value: function () { return input.value || lastAuthor; } };
        }
        const listId = XN.util.uid("authors");
        const input = h("input", { type: "text", value: lastAuthor, list: listId, autocomplete: "off" });
        return { node: h("div", ui.field(XN.t("pr.form.author"), input, { help: XN.t("pr.form.author_help") }), h("datalist", { id: listId }, authors().map(function (a) { return h("option", { value: a }); }))),
            value: function () { return input.value.trim() || lastAuthor; } };
    };

    function control(f, value) {
        if (f.type === "select") { return h("select", f.options.map(function (o) { return h("option", { value: o.value, selected: o.value === value }, o.label); })); }
        if (f.type === "textarea" || f.type === "lines") {
            const area = h("textarea", { rows: f.rows || 3, spellcheck: "false" });
            area.value = Array.isArray(value) ? value.join("\n") : (value || "");
            return area;
        }
        if (f.type === "check") { return h("input", { type: "checkbox", checked: !!value }); }
        const input = h("input", { type: f.type || "text", autocomplete: f.type === "password" ? "new-password" : "off", spellcheck: "false" });
        input.value = value === undefined || value === null ? "" : String(value);
        return input;
    }
    function read(f, input) {
        if (f.type === "check") { return !!input.checked; }
        if (f.type === "lines") { return input.value.split("\n").map(function (x) { return x.trim(); }).filter(Boolean); }
        if (f.type === "number") { return Number(input.value) || 0; }
        return f.type === "password" || f.type === "textarea" ? input.value : input.value.trim();
    }

    pr.formDrawer = function (opts) {
        const values = opts.values || {};
        const nodes = opts.fields.map(function (f) {
            const input = control(f, values[f.key]);
            if (f.type === "check") { return { f: f, input: input, node: h("label.pr-check", input, h("span", f.label)) }; }
            return { f: f, input: input, node: ui.field(f.label, input, { help: f.help || "", required: f.required }) };
        });
        const who = opts.author === false ? null : pr.authorField();
        const form = h("form.stack-l.pr-form", { novalidate: true, onsubmit: function (ev) { ev.preventDefault(); save(); } },
            nodes.map(function (n) { return n.node; }), who ? who.node : null, h("button", { type: "submit", hidden: true, tabindex: "-1" }));
        let drawer = null;
        function save() {
            const out = {};
            nodes.forEach(function (n) { out[n.f.key] = read(n.f, n.input); });
            const errors = (opts.check && opts.check(out)) || {};
            nodes.forEach(function (n) {
                if (n.f.required && !String(out[n.f.key]).trim()) { errors[n.f.key] = errors[n.f.key] || XN.t("pr.form.required"); }
                if (n.node.setError) { n.node.setError(errors[n.f.key] || ""); }
            });
            const bad = nodes.filter(function (n) { return errors[n.f.key]; })[0];
            if (bad) { bad.input.focus(); return; }
            const stamp = pr.stamp(who ? who.value() : "");
            drawer.close();
            opts.onSave(out, stamp);
        }
        drawer = ui.drawer({ title: opts.title, body: form, actions: [
            { label: XN.t("ui.cancel") },
            { label: XN.t("pr.form.save"), icon: "check", primary: true, close: false, onClick: save },
        ] });
        return drawer;
    };
})();
