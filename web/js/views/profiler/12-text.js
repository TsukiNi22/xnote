/* xnote POC - Profiler > Text tool: a pasted text is corrected with a rule set, rewritten in the way of speaking of a person, or
   both; the result is an inline diff with the list of what each rule changed or flagged, to copy or accept. The sets (presets and
   own ones, in groups) switch in one click and are created, copied, renamed and removed. The rules of a set show by category with a
   switch, a description and a before -> after example, can be searched, and keep their settings folded. Everything is a small
   deterministic engine (00-text-lib.js): nothing is sent anywhere.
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
    function groupName(key) { return tx.GROUPS.indexOf(key) >= 0 ? XN.t("pr.tx.group." + key) : key; }
    /* doubled, leading and trailing spaces are made visible */
    function show(text) { return text === "" ? XN.t("pr.tx.nothing") : text.replace(/\n+/g, " ⏎ ").replace(/ {2,}|^ | $/g, function (spaces) { return "␣".repeat(spaces.length); }); }
    function summary(rule) {
        if (rule.type === "word" || rule.type === "regex") { return h("span.mono", rule.from + " → " + rule.to); }
        if (rule.type === "tone") { return XN.t("pr.pf.tone." + (rule.value === "casual" ? "casual" : "formal")); }
        if (rule.type === "length") { return XN.t("pr.tx.max_words", { n: rule.value }); }
        if (rule.type === "paragraphs") { return XN.t("pr.tx.every", { n: Number(rule.value) || 2 }); }
        if (rule.type === "emoji") { return rule.value === "none" ? XN.t("pr.tx.emoji.none") : XN.t("pr.tx.emoji.often") + " " + ((rule.list || ["🙂"])[0] || ""); }
        if (rule.type === "greeting" || rule.type === "signature" || rule.type === "hashtags") { return show(String(rule.value || "")); }
        if (rule.type === "fuzzy") {
            return XN.t("pr.tx.fuzzy_sum", { list: XN.t("pr.tx.list." + (rule.list || "business")), n: tx.targets(rule).length,
                action: XN.t("pr.tx.action." + (rule.action === "flag" ? "flag" : "replace")), min: rule.threshold || tx.THRESHOLD });
        }
        return "";
    }
    /* the diff; the words a rule only flagged are marked in it */
    function diffNode(parts, flags) {
        const list = (flags || []).map(function (f) { return f.before; });
        function marked(text) {
            if (!list.length) { return [document.createTextNode(text)]; }
            return text.split(/([\p{L}\p{N}_]+)/u).map(function (piece) {
                const at = list.indexOf(piece);
                return at < 0 ? document.createTextNode(piece) : h("mark.pr-flag", { title: XN.t("pr.tx.close_to", { word: flags[at].target }) }, piece);
            });
        }
        return h("div.pr-diff", { role: "document", "aria-label": XN.t("pr.tx.result"), tabindex: "0" }, parts.map(function (p) {
            return p.op === "del" ? h("del", p.text) : p.op === "add" ? h("ins", marked(p.text)) : h("span", marked(p.text));
        }));
    }
    function hitLine(x) {
        if (x.flag) { return [h("mark.pr-flag", x.before), " ", XN.t("pr.tx.close_to", { word: x.target })]; }
        return [h("del", show(x.before)), " → ", h("ins", show(x.after))];
    }
    function exampleLine(rule) {
        const ex = tx.example(rule);
        if (!ex) { return h("span.pr-ex.xs.muted", XN.t("pr.tx.no_example")); }
        return h("span.pr-ex.xs", h("span.pr-ex-a", show(ex.before)), h("span.muted", { "aria-hidden": "true" }, ex.flag ? " ⚑ " : " → "),
            h("span.sr-only", XN.t(ex.flag ? "pr.tx.flagged" : "pr.tx.becomes")), h("span.pr-ex-b", ex.flag ? XN.t("pr.tx.close_to", { word: ex.after }) : show(ex.after)));
    }

    /* the fields of a rule type */
    function fieldsOf(type) {
        if (type === "word") { return [{ key: "from", label: XN.t("pr.tx.from"), required: true }, { key: "to", label: XN.t("pr.tx.to") }]; }
        if (type === "regex") { return [{ key: "from", label: XN.t("pr.tx.pattern"), required: true }, { key: "to", label: XN.t("pr.tx.to"), help: XN.t("pr.tx.groups") }]; }
        if (type === "tone") { return [{ key: "value", label: XN.t("pr.pf.tone"), type: "select", options: ["formal", "casual"].map(function (v) { return { value: v, label: XN.t("pr.pf.tone." + v) }; }) }]; }
        if (type === "length") { return [{ key: "value", label: XN.t("pr.tx.words"), type: "number" }]; }
        if (type === "greeting" || type === "signature") { return [{ key: "value", label: typeName(type), type: "textarea", required: true }]; }
        if (type === "hashtags") { return [{ key: "value", label: typeName(type), required: true }]; }
        if (type === "paragraphs") { return [{ key: "value", label: XN.t("pr.tx.sentences"), type: "number" }]; }
        const options = function (prefix, values) { return values.map(function (v) { return { value: v, label: XN.t(prefix + v) }; }); };
        if (type === "emoji") { return [{ key: "value", label: typeName(type), type: "select", options: options("pr.tx.emoji.", ["none", "often"]) }, { key: "emoji", label: XN.t("pr.tx.emoji.which") }]; }
        if (type === "fuzzy") {
            return [{ key: "list", label: XN.t("pr.tx.list"), type: "select", options: options("pr.tx.list.", ["business", "names", "custom"]) },
                { key: "words", label: XN.t("pr.tx.list_words"), type: "textarea", help: XN.t("pr.tx.list_help") },
                { key: "action", label: XN.t("pr.tx.action"), type: "select", options: options("pr.tx.action.", ["replace", "flag"]) },
                { key: "threshold", label: XN.t("pr.tx.threshold"), type: "number", help: XN.t("pr.tx.threshold_help", { n: tx.THRESHOLD }) }];
        }
        return [];
    }
    const DEFAULTS = { length: { value: 20 }, tone: { value: "formal" }, paragraphs: { value: 2 }, emoji: { value: "none", emoji: "🙂" }, fuzzy: { list: "business", action: "replace", threshold: tx.THRESHOLD, words: "" } };
    function checkRule(type, out) {
        if (type === "fuzzy") {
            if (out.list === "custom" && !tx.targets(out).length) { return { words: XN.t("pr.form.required") }; }
            return out.threshold < 20 || out.threshold > 100 ? { threshold: XN.t("pr.tx.threshold_bad") } : null;
        }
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
            out.appendChild(diffNode(tx.diff(input.value, res.text), res.hits.filter(function (x) { return x.flag; })));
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
            st.open = st.open || {};
            st.query = st.query || "";
            let set = allSets().filter(function (x) { return x.id === st.set; })[0] || allSets()[0];
            st.set = set.id;
            const speech = pr.profile.of(d, st.person).speech;

            const result = h("div");
            const setsBox = h("div");
            const rulesBox = h("div");
            let output = "";
            function draw() {
                const res = tx.rewrite(st.text, { mode: st.mode, rules: set.rules, speech: speech });
                output = res.text;
                XN.clear(result);
                const changed = res.text !== st.text;
                const flags = res.hits.filter(function (x) { return x.flag; });
                const hits = h("ol.pr-hits", res.hits.map(function (x) {
                    return h("li", ui.tag(typeName(x.type), x.flag ? "warn" : x.own ? "accent" : ""), " ", hitLine(x),
                        h("div.xs.muted", XN.t(x.own ? "pr.tx.why_style" : "pr.tx.why_set", { name: x.own ? pr.entity(st.person).name : pr.pick(set.name), why: XN.t("pr.tx.why." + x.type) }),
                            x.score === undefined ? null : " · " + XN.t("pr.tx.score", { score: Math.round(x.score * 100), distance: x.distance.toFixed(2) })));
                }));
                result.appendChild(ui.panel({ title: XN.t("pr.tx.result"), icon: "wand", count: res.hits.length, actions: [
                    { label: XN.t("ui.copy"), icon: "copy", sm: true, disabled: !st.text.trim(), onClick: function () { XN.util.copyText(output); ui.toast(XN.t("pr.tx.copied")); } },
                    { label: XN.t("pr.tx.accept"), icon: "check", sm: true, primary: true, disabled: !changed, onClick: accept },
                ] }, st.text.trim() ? h("div.stack-l",
                    diffNode(tx.diff(st.text.slice(0, tx.LIMIT), res.text), flags),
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

            /* ---------- the sets, one click to switch ---------- */
            function use(next, focus) {
                set = next;
                st.set = next.id;
                drawSets(focus);
                drawRules();
                draw();
            }
            function editSet(kind) {
                const own = kind === "edit";
                const groups = tx.groups(allSets()).map(function (g) { return g.key; });
                tx.GROUPS.forEach(function (g) { if (groups.indexOf(g) < 0) { groups.push(g); } });
                pr.formDrawer({
                    title: XN.t("pr.tx.set_" + kind), author: false,
                    values: { name: kind === "new" ? "" : own ? pr.pick(set.name) : XN.t("pr.tx.copy_of", { name: pr.pick(set.name) }), group: kind === "new" ? "mine" : set.group, other: "" },
                    fields: [{ key: "name", label: XN.t("pr.tx.set_name"), required: true },
                        { key: "group", label: XN.t("pr.tx.group"), type: "select", options: groups.map(function (g) { return { value: g, label: groupName(g) }; }) },
                        { key: "other", label: XN.t("pr.tx.group_new"), help: XN.t("pr.tx.group_help") }],
                    onSave: function (out) {
                        const group = out.other || out.group;
                        let next = set;
                        if (own) {
                            if (out.name !== pr.pick(set.name)) { set.name = out.name; }
                            set.group = group;
                        } else {
                            next = kind === "new" ? tx.newSet(allSets(), out.name, group) : tx.duplicateSet(allSets(), set.id, out.name);
                            next.group = group;
                        }
                        keepSets();
                        use(next, "pr-set-" + next.id);
                    },
                });
            }
            function editGroup(key) {
                pr.formDrawer({
                    title: XN.t("pr.tx.group_rename"), author: false, values: { name: groupName(key) }, fields: [{ key: "name", label: XN.t("pr.tx.group"), required: true }],
                    onSave: function (out) {
                        if (out.name !== groupName(key)) { tx.renameGroup(allSets(), key, out.name); keepSets(); }
                        drawSets("pr-set-" + set.id);
                    },
                });
            }
            function removeSet() {
                ui.confirm(XN.t("pr.tx.set_remove"), XN.t("pr.tx.set_remove_ask", { name: pr.pick(set.name) }), function () {
                    const next = tx.removeSet(allSets(), set.id);
                    if (next) { keepSets(); use(next, "pr-set-" + next.id); }
                });
            }
            function drawSets(focus) {
                XN.clear(setsBox);
                function action(key, icon, onClick, disabled) {
                    return h("button.btn.sm.ghost", { type: "button", "data-act": key, "data-focus-key": "pr-tx-" + key, disabled: !!disabled, onclick: onClick }, XN.icon(icon), XN.t("pr.tx." + key));
                }
                setsBox.appendChild(ui.panel({ title: XN.t("pr.tx.sets"), icon: "list", footer: h("div.cluster",
                    action("set_new", "plus", function () { editSet("new"); }),
                    action("set_copy", "copy", function () { editSet("copy"); }),
                    action("set_edit", "edit", function () { editSet("edit"); }),
                    action("set_remove", "trash", removeSet, allSets().length < 2),
                    action("reset", "refresh", function () { tx.clearSets(store()); sets = null; ctx.refresh(); })) },
                    tx.groups(allSets()).map(function (group) {
                        const name = groupName(group.key);
                        return h("div.pr-sets", { role: "group", "aria-label": name },
                            h("button.pr-set-group", { type: "button", "data-group": group.key, title: XN.t("pr.tx.group_rename"), "aria-label": XN.t("pr.tx.group_rename") + " - " + name,
                                onclick: function () { editGroup(group.key); } }, name),
                            h("div.pr-set-list", group.sets.map(function (x) {
                                const on = x.id === set.id;
                                return h("button.btn.sm" + (on ? ".primary" : ""), { type: "button", "aria-pressed": on ? "true" : "false", "data-set": x.id, "data-focus-key": "pr-set-" + x.id,
                                    onclick: function () { use(x, "pr-set-" + x.id); } }, pr.pick(x.name));
                            })));
                    })));
                if (focus) { const target = setsBox.querySelector("[data-focus-key='" + focus + "']"); if (target) { target.focus(); } }
            }

            /* ---------- the rules of the set ---------- */
            const list = h("div.pr-rule-cats");
            function changed(focus) {
                set.rules = tx.sortRules(set.rules);
                keepSets();
                drawRules(focus);
                draw();
            }
            function editRule(rule, type) {
                const kind = rule ? rule.type : type;
                const values = Object.assign({}, DEFAULTS[kind], rule);
                if (kind === "emoji" && rule && rule.list) { values.emoji = rule.list[0]; }
                pr.formDrawer({
                    title: typeName(kind), author: false, fields: fieldsOf(kind), values: values,
                    check: function (out) { return checkRule(kind, out); },
                    onSave: function (out) {
                        if (kind === "emoji") { out.list = [out.emoji || "🙂"]; delete out.emoji; }
                        if (rule) { Object.assign(rule, out); } else { set.rules.push(Object.assign({ id: XN.util.uid("rule"), type: kind, on: true }, out)); }
                        changed(rule ? rule.id + ":edit" : "");
                    },
                });
            }
            function ruleItem(rule, peers) {
                const i = peers.indexOf(rule);
                function move(delta, key) {
                    const a = set.rules.indexOf(rule);
                    const b = set.rules.indexOf(peers[i + delta]);
                    set.rules[a] = peers[i + delta];
                    set.rules[b] = rule;
                    changed(rule.id + ":" + key);
                }
                function button(key, icon, label, onClick, disabled) {
                    return h("button.btn.sm.ghost", { type: "button", "data-key": rule.id + ":" + key, "aria-label": label + " - " + typeName(rule.type), disabled: !!disabled, onclick: onClick }, XN.icon(icon), label);
                }
                const example = h("div", exampleLine(rule));
                let level = null;
                if (rule.type === "fuzzy") {
                    const shown = h("output", (rule.threshold || tx.THRESHOLD) + " %");
                    const range = h("input", { type: "range", min: "20", max: "100", step: "1", "data-key": rule.id + ":threshold", "aria-label": XN.t("pr.tx.threshold"),
                        oninput: function (ev) {
                            rule.threshold = Number(ev.target.value);
                            shown.textContent = rule.threshold + " %";
                            XN.clear(example);
                            example.appendChild(exampleLine(rule));
                            keepSets();
                            draw();
                        } });
                    range.value = String(rule.threshold || tx.THRESHOLD);
                    level = h("label.pr-level", h("span.xs", XN.t("pr.tx.threshold")), range, shown);
                }
                const fold = h("details.pr-rule-set", { open: !!st.open[rule.id], ontoggle: function (ev) { st.open[rule.id] = !!ev.target.open; } },
                    h("summary", { "data-key": rule.id + ":fold", "aria-label": XN.t("pr.tx.settings") + " - " + typeName(rule.type) }, XN.t("pr.tx.settings")),
                    summary(rule) ? h("p.xs.pr-rule-sum", summary(rule)) : null,
                    level,
                    h("div.cluster",
                        fieldsOf(rule.type).length ? button("edit", "edit", XN.t("pr.pf.edit"), function () { editRule(rule); }) : null,
                        button("test", "play", XN.t("pr.tx.test"), function () { testRule(rule); }),
                        button("up", "up", XN.t("pr.pf.up"), function () { move(-1, "up"); }, i === 0),
                        button("down", "down", XN.t("pr.pf.down"), function () { move(1, "down"); }, i === peers.length - 1),
                        button("remove", "trash", XN.t("pr.pf.remove"), function () { set.rules.splice(set.rules.indexOf(rule), 1); changed(""); })));
                return h("li" + (rule.on === false ? ".off" : ""), { "data-rule": rule.type },
                    h("label.pr-check", h("input", { type: "checkbox", role: "switch", "data-key": rule.id + ":on", checked: rule.on !== false, "aria-label": typeName(rule.type),
                        onchange: function (ev) { rule.on = ev.target.checked; changed(rule.id + ":on"); } }),
                        h("span", h("b", typeName(rule.type)), h("span.xs.muted.pr-rule-sum", XN.t("pr.tx.desc." + rule.type)), example)),
                    fold);
            }
            function drawList() {
                XN.clear(list);
                const found = XN.search.filter(set.rules.map(function (r) { return { rule: r, name: typeName(r.type), about: XN.t("pr.tx.desc." + r.type), settings: String(summary(r).textContent || summary(r)) }; }),
                    st.query, { fields: ["name", "about", "settings"], keepOrder: true }).map(function (x) { return x.rule; });
                tx.CATEGORIES.forEach(function (cat) {
                    const peers = set.rules.filter(function (r) { return tx.category(r.type) === cat.key; });
                    const shown = peers.filter(function (r) { return found.indexOf(r) >= 0; });
                    if (!shown.length) { return; }
                    list.appendChild(h("section", { "data-category": cat.key },
                        h("h4.pr-rule-cat", XN.t("pr.tx.cat." + cat.key), h("span.muted", " " + peers.filter(function (r) { return r.on !== false; }).length + " / " + peers.length)),
                        h("ol.pr-rules", shown.map(function (r) { return ruleItem(r, peers); }))));
                });
                if (!list.firstChild) { list.appendChild(h("p.small.muted", { role: "status" }, XN.t(set.rules.length ? "pr.tx.no_rule_found" : "pr.tx.no_rule"))); }
            }
            function drawRules(focus) {
                XN.clear(rulesBox);
                const search = h("input", { type: "search", "data-focus-key": "pr-tx-search", "aria-label": XN.t("pr.tx.search"), placeholder: XN.t("pr.tx.search"),
                    oninput: function (ev) { st.query = ev.target.value; drawList(); } });
                search.value = st.query;
                const add = h("select", { "aria-label": XN.t("pr.tx.add_rule"), "data-focus-key": "pr-tx-add", onchange: function (ev) {
                    const type = ev.target.value;
                    ev.target.value = "";
                    if (!type) { return; }
                    if (fieldsOf(type).length) { editRule(null, type); return; }
                    set.rules.push({ id: XN.util.uid("rule"), type: type, on: true });
                    changed("");
                } }, [h("option", { value: "" }, XN.t("pr.tx.add_rule"))].concat(tx.CATEGORIES.map(function (cat) {
                    return h("optgroup", { label: XN.t("pr.tx.cat." + cat.key) }, cat.types.map(function (t) { return h("option", { value: t }, typeName(t)); }));
                })));
                drawList();
                rulesBox.appendChild(ui.panel({ title: XN.t("pr.tx.rules"), icon: "settings", count: set.rules.filter(function (r) { return r.on !== false; }).length + " / " + set.rules.length,
                    footer: h("div.cluster", add) },
                    st.mode === "style" ? h("p.xs.muted", XN.t("pr.tx.rules_unused")) : null, h("div.pr-tx-search", search), list));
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
            const voice = h("div.small.muted.pr-voice", XN.t("pr.tx.voice", { tone: XN.t("pr.pf.tone." + speech.tone), formality: speech.formality, sentence: XN.t("pr.pf.sentence." + speech.sentence).toLowerCase() }), " ",
                h("a", { href: XN.router.href("profiler.entity", st.person, "profile") }, XN.t("pr.tx.edit_voice")),
                speech.description ? h("div.xs", pr.text(speech.description)) : null);
            drawMode(false);
            drawSets();
            drawRules();
            draw();

            return pr.page({ title: XN.t("pr.nav.text"), lead: XN.t("pr.tx.lead"), wide: true },
                h("div.pr-tx-bar", ui.field(XN.t("pr.tx.person"), person), h("div.pr-tx-mode", modeBox)),
                voice,
                setsBox,
                ui.split({ sidePosition: "right", sideBox: false, sideWidth: "360px",
                    main: h("div.stack-l", ui.panel({ title: XN.t("pr.tx.input"), icon: "text", footer: h("div.cluster", h("span.xs.muted", XN.t("pr.tx.local")), undo) }, input), result),
                    side: [rulesBox] }));
        },
    });
})();
