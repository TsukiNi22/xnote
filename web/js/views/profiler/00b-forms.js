/* xnote POC - Profiler: the edit drawer shared by the profile sections and the text tool, and the author of a change.
   XN.profiler.formDrawer({title, fields: [{key, label, type: text | date | textarea | lines | select | check | password | number | ml,
   options: [{value, label}], required, help, multiline}], values, author: true, check(values) -> {key: error} | null, onSave(values, stamp)}).
   "ml": a text in several content languages (XN.ui.langEditor), saved as {en, fr, ...}, or "" when every language is empty. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;

    /* the authors of the case values are proposed by the shared author field */
    XN.author.addSource(function () {
        const d = XN.data.get("profiler");
        const out = [];
        ((d && d.entities) || []).forEach(function (e) { e.attrs.forEach(function (a) { if (out.indexOf(a.author) < 0) { out.push(a.author); } }); });
        return out.sort();
    });
    pr.stamp = function (name) { return XN.author.stamp(name); };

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

    /* the language editor has its own label and buttons: it cannot sit inside a <label> */
    function mlControl(f, value) {
        const editor = ui.langEditor({ value: value, label: f.label, multiline: f.multiline, rows: f.rows || 3, universal: false });
        const message = h("small.field-msg.err", { role: "alert" });
        const node = h("div.pr-ml", editor, message);
        node.setError = function (text) { message.textContent = text || ""; editor.input.setAttribute("aria-invalid", text ? "true" : "false"); };
        return { f: f, input: editor.input, editor: editor, node: node };
    }
    function readMl(editor) {
        const value = editor.value();
        const out = {};
        Object.keys(value).forEach(function (lang) { if (String(value[lang]).trim()) { out[lang] = value[lang]; } });
        return Object.keys(out).length ? out : "";
    }

    pr.formDrawer = function (opts) {
        const values = opts.values || {};
        const nodes = opts.fields.map(function (f) {
            if (f.type === "ml") { return mlControl(f, values[f.key]); }
            const input = control(f, values[f.key]);
            if (f.type === "check") { return { f: f, input: input, node: h("label.pr-check", input, h("span", f.label)) }; }
            return { f: f, input: input, node: ui.field(f.label, input, { help: f.help || "", required: f.required }) };
        });
        const who = opts.author === false ? null : ui.authorField({});
        const form = h("form.stack-l.pr-form", { novalidate: true, onsubmit: function (ev) { ev.preventDefault(); save(); } },
            nodes.map(function (n) { return n.node; }), who, h("button", { type: "submit", hidden: true, tabindex: "-1" }));
        let drawer = null;
        function save() {
            const out = {};
            nodes.forEach(function (n) { out[n.f.key] = n.editor ? readMl(n.editor) : read(n.f, n.input); });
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
