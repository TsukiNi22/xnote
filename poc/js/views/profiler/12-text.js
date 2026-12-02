/* xnote POC - Profiler > Text tool: a pasted text is corrected with a rule set, rewritten in the way of speaking of a person, or
   both; the result is an inline diff with the list of what each rule changed, to copy or accept. The rules of a set are switched,
   ordered, edited and tested in place. Everything is a small deterministic engine (00-text-lib.js): nothing is sent anywhere.
   Route: #/profiler/text[/<person id>]. View id: profiler.text */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const tx = pr.textLib;
    const MODES = ["correct", "style", "both"];
    let sets = null;

    function store() { try { return window.localStorage; } catch (e) { return null; } }
    function allSets() { sets = sets || tx.loadSets(store()); return sets; }
    function keepSets() { tx.saveSets(store(), sets); }
    function typeName(type) { return XN.t("pr.tx.type." + type); }
    /* doubled, leading and trailing spaces are made visible */
    function show(text) { return text === "" ? XN.t("pr.tx.nothing") : text.replace(/\n+/g, " ⏎ ").replace(/ {2,}|^ | $/g, function (spaces) { return "␣".repeat(spaces.length); }); }
    function summary(rule) {
        if (rule.type === "word" || rule.type === "regex") { return h("span.mono", rule.from + " → " + rule.to); }
        if (rule.type === "tone") { return XN.t("pr.pf.tone." + (rule.value === "casual" ? "casual" : "formal")); }
        if (rule.type === "length") { return XN.t("pr.tx.max_words", { n: rule.value }); }
        if (rule.type === "greeting" || rule.type === "signature") { return show(String(rule.value || "")); }
        return XN.t("pr.tx.hint." + rule.type);
    }
    function diffNode(parts) {
        return h("div.pr-diff", { role: "document", "aria-label": XN.t("pr.tx.result"), tabindex: "0" }, parts.map(function (p) {
            return p.op === "del" ? h("del", p.text) : p.op === "add" ? h("ins", p.text) : document.createTextNode(p.text);
        }));
    }

    /* the fields of a rule type */
    function fieldsOf(type) {
        if (type === "word") { return [{ key: "from", label: XN.t("pr.tx.from"), required: true }, { key: "to", label: XN.t("pr.tx.to") }]; }
        if (type === "regex") { return [{ key: "from", label: XN.t("pr.tx.pattern"), required: true }, { key: "to", label: XN.t("pr.tx.to"), help: XN.t("pr.tx.groups") }]; }
        if (type === "tone") { return [{ key: "value", label: XN.t("pr.pf.tone"), type: "select", options: ["formal", "casual"].map(function (v) { return { value: v, label: XN.t("pr.pf.tone." + v) }; }) }]; }
        if (type === "length") { return [{ key: "value", label: XN.t("pr.tx.words"), type: "number" }]; }
        if (type === "greeting" || type === "signature") { return [{ key: "value", label: typeName(type), type: "textarea", required: true }]; }
        return [];
    }
    function checkRule(type, out) {
        if (type !== "regex") { return null; }
        try { return new RegExp(out.from, "u") && null; } catch (e) { return { from: XN.t("pr.tx.bad_pattern") }; }
    }

    function testRule(rule) {
        const input = h("textarea", { rows: "4", spellcheck: "false" });
        input.value = tx.SAMPLE;
        const out = h("div.stack-l", { role: "status" });
        function draw() {
            const res = tx.apply(input.value, [Object.assign({}, rule, { on: true })]);
            XN.clear(out);
            out.appendChild(diffNode(tx.diff(input.value, res.text)));
            out.appendChild(h("p.small.muted", res.errors.length ? XN.t("pr.tx.bad_pattern") : pr.plural("pr.tx.changes", res.hits.length)));
        }
        input.addEventListener("input", draw);
        draw();
        ui.drawer({ title: XN.t("pr.tx.test") + " - " + typeName(rule.type), width: 520, body: h("div.stack-l", ui.field(XN.t("pr.tx.sample"), input), out) });
    }

    XN.views.register("profiler.text", {
        titleKey: "pr.nav.text", icon: "wand", section: "analysis", order: 57, keywords: "text texte correct corriger rewrite réécrire style orthographe spelling rules règles",
        render: function (ctx) {
            const d = ctx.data;
            const st = ctx.local;
            if (ctx.params[0] !== st.appliedParam) {
                st.appliedParam = ctx.params[0];
                if (ctx.params[0] && pr.entity(ctx.params[0])) { st.person = ctx.params[0]; }
            }
            const people = d.entities.filter(function (e) { return e.type === "person"; });
            st.person = st.person && pr.entity(st.person) ? st.person : pr.person().id;
            st.set = st.set || "cleanup";
            st.mode = st.mode || "both";
            st.text = st.text === undefined ? tx.SAMPLE : st.text;
            const set = allSets().filter(function (x) { return x.id === st.set; })[0] || allSets()[0];
            const speech = pr.profile.of(d, st.person).speech;

            const result = h("div");
            const rulesBox = h("div");
            let output = "";
            function draw() {
                const res = tx.rewrite(st.text, { mode: st.mode, rules: set.rules, speech: speech });
                output = res.text;
                XN.clear(result);
                const changed = res.text !== st.text;
                const hits = h("ol.pr-hits", res.hits.map(function (x) {
                    return h("li", ui.tag(typeName(x.type), x.own ? "accent" : ""), " ", h("del", show(x.before)), " → ", h("ins", show(x.after)),
                        h("div.xs.muted", XN.t(x.own ? "pr.tx.why_style" : "pr.tx.why_set", { name: x.own ? pr.entity(st.person).name : pr.pick(set.name), why: XN.t("pr.tx.why." + x.type) })));
                }));
                result.appendChild(ui.panel({ title: XN.t("pr.tx.result"), icon: "wand", count: res.hits.length, actions: [
                    { label: XN.t("ui.copy"), icon: "copy", sm: true, disabled: !st.text.trim(), onClick: function () { XN.util.copyText(output); ui.toast(XN.t("pr.tx.copied")); } },
                    { label: XN.t("pr.tx.accept"), icon: "check", sm: true, primary: true, disabled: !changed, onClick: accept },
                ] }, st.text.trim() ? h("div.stack-l",
                    diffNode(tx.diff(st.text.slice(0, tx.LIMIT), res.text)),
                    res.errors.map(function (e) { return h("div.callout.warn", XN.icon("alert"), h("span", XN.t("pr.tx.bad_pattern") + " (" + e.message + ")")); }),
                    res.hits.length ? hits : h("p.small.muted", XN.t("pr.tx.unchanged")))
                    : ui.state({ kind: "empty", icon: "text", title: XN.t("pr.tx.empty") })));
            }
            const input = h("textarea", { rows: "7", spellcheck: "false", maxlength: String(tx.LIMIT), "data-focus-key": "pr-text", "aria-label": XN.t("pr.tx.input"), placeholder: XN.t("pr.tx.placeholder"),
                oninput: function (ev) { st.text = ev.target.value; draw(); } });
            input.value = st.text;
            let before = null;
            const undo = h("button.btn.sm.ghost", { type: "button", hidden: true, onclick: function () { st.text = input.value = before; undo.hidden = true; draw(); input.focus(); } }, XN.t("pr.tx.undo"));
            function accept() {
                before = st.text;
                st.text = input.value = output;
                undo.hidden = false;
                draw();
                ui.toast(XN.t("pr.tx.accepted"), "ok");
                input.focus();
            }

            /* ---------- the rules of the set ---------- */
            function editRule(rule, type) {
                const kind = rule ? rule.type : type;
                pr.formDrawer({
                    title: typeName(kind), author: false, fields: fieldsOf(kind), values: rule || { value: kind === "length" ? 20 : kind === "tone" ? "formal" : "" },
                    check: function (out) { return checkRule(kind, out); },
                    onSave: function (out) {
                        if (rule) { Object.assign(rule, out); } else { set.rules.push(Object.assign({ id: XN.util.uid("rule"), type: kind, on: true }, out)); }
                        keepSets();
                        drawRules();
                        draw();
                    },
                });
            }
            function drawRules(focus) {
                XN.clear(rulesBox);
                const list = h("ol.pr-rules", set.rules.map(function (rule, i) {
                    function move(delta, key) { set.rules.splice(i, 1); set.rules.splice(i + delta, 0, rule); keepSets(); drawRules(rule.id + ":" + key); draw(); }
                    function button(key, icon, label, onClick, disabled) {
                        return h("button.icon-btn.sq", { type: "button", "data-key": rule.id + ":" + key, "aria-label": label + " - " + typeName(rule.type), title: label, disabled: !!disabled, onclick: onClick }, XN.icon(icon));
                    }
                    return h("li" + (rule.on ? "" : ".off"),
                        h("label.pr-check", h("input", { type: "checkbox", "data-key": rule.id + ":on", checked: rule.on, "aria-label": typeName(rule.type), onchange: function (ev) { rule.on = ev.target.checked; keepSets(); drawRules(rule.id + ":on"); draw(); } }),
                            h("span", h("b", typeName(rule.type)), h("span.xs.muted.pr-rule-sum", summary(rule)))),
                        button("up", "up", XN.t("pr.pf.up"), function () { move(-1, "up"); }, i === 0),
                        button("down", "down", XN.t("pr.pf.down"), function () { move(1, "down"); }, i === set.rules.length - 1),
                        button("test", "play", XN.t("pr.tx.test"), function () { testRule(rule); }),
                        button("edit", "edit", XN.t("pr.pf.edit"), function () { editRule(rule); }, !fieldsOf(rule.type).length),
                        button("remove", "trash", XN.t("pr.pf.remove"), function () { set.rules.splice(i, 1); keepSets(); drawRules(""); draw(); }));
                }));
                const add = h("select", { "aria-label": XN.t("pr.tx.add_rule"), onchange: function (ev) {
                    const type = ev.target.value;
                    ev.target.value = "";
                    if (!type) { return; }
                    if (fieldsOf(type).length) { editRule(null, type); return; }
                    set.rules.push({ id: XN.util.uid("rule"), type: type, on: true });
                    keepSets();
                    drawRules("");
                    draw();
                } }, [h("option", { value: "" }, XN.t("pr.tx.add_rule"))].concat(tx.TYPES.map(function (t) { return h("option", { value: t }, typeName(t)); })));
                rulesBox.appendChild(ui.panel({ title: XN.t("pr.tx.rules"), icon: "settings", count: set.rules.filter(function (r) { return r.on; }).length + " / " + set.rules.length,
                    footer: h("div.cluster", add, ui.action({ label: XN.t("pr.tx.reset"), icon: "refresh", sm: true, ghost: true, onClick: function () { tx.clearSets(store()); sets = null; ctx.refresh(); } })) },
                    st.mode === "style" ? h("p.xs.muted", XN.t("pr.tx.rules_unused")) : null, list));
                if (focus) {
                    const target = rulesBox.querySelector("[data-key='" + focus + "']");
                    const usable = target && !target.disabled ? target : rulesBox.querySelector("[data-key='" + focus.split(":")[0] + ":on']");
                    if (usable) { usable.focus(); }
                }
            }

            const modeBox = h("span");
            function drawMode(focus) {
                XN.clear(modeBox);
                modeBox.appendChild(ui.seg(MODES.map(function (m) { return { value: m, label: XN.t("pr.tx.mode." + m) }; }), st.mode, function (v) { st.mode = v; drawMode(true); drawRules(); draw(); }, XN.t("pr.tx.mode")));
                if (focus) { const on = modeBox.querySelector("button.on"); if (on) { on.focus(); } }
            }
            const person = h("select", { "data-focus-key": "pr-text-person", onchange: function (ev) { st.person = ev.target.value; ctx.refresh(); } },
                people.map(function (p) { return h("option", { value: p.id, selected: p.id === st.person }, p.name); }));
            const setSelect = h("select", { "data-focus-key": "pr-text-set", onchange: function (ev) { st.set = ev.target.value; ctx.refresh(); } },
                allSets().map(function (x) { return h("option", { value: x.id, selected: x.id === set.id }, pr.pick(x.name)); }));
            const voice = h("div.small.muted.pr-voice", XN.t("pr.tx.voice", { tone: XN.t("pr.pf.tone." + speech.tone), formality: speech.formality, sentence: XN.t("pr.pf.sentence." + speech.sentence).toLowerCase() }), " ",
                h("a", { href: XN.router.href("profiler.entity", st.person, "profile") }, XN.t("pr.tx.edit_voice")),
                speech.description ? h("div.xs", pr.text(speech.description)) : null);
            drawMode(false);
            drawRules();
            draw();

            return pr.page({ title: XN.t("pr.nav.text"), lead: XN.t("pr.tx.lead"), wide: true },
                h("div.pr-tx-bar", ui.field(XN.t("pr.tx.person"), person), ui.field(XN.t("pr.tx.set"), setSelect), h("div.pr-tx-mode", modeBox)),
                voice,
                ui.split({ sidePosition: "right", sideBox: false, sideWidth: "360px",
                    main: h("div.stack-l", ui.panel({ title: XN.t("pr.tx.input"), icon: "text", footer: h("div.cluster", h("span.xs.muted", XN.t("pr.tx.local")), undo) }, input), result),
                    side: [rulesBox] }));
        },
    });
})();
