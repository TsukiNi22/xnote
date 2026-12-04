/* xnote POC - Vault > Generator: password (length 4 to 128, character sets and a custom one, excluded characters, minimum per
   class, no repeats), passphrase, pronounceable and PIN modes, presets, entropy / crack time and a history. The value and the
   history live in Uint8Arrays, zeroed when replaced or when the vault locks (and, on a sensitive base, when the page is left).
   Options change in place, so the keyboard focus stays on the control. The other tabs (SSH key, hash, token) are the tools of
   07b / 07c. Route: #/vault/generator[/<tab>]. View id: vault.generator */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const L = vault.logic;

    const HISTORY_MAX = 10;
    const LABELS = ["very_weak", "weak", "fair", "strong", "excellent"];
    const MODE_ICONS = { password: "key", passphrase: "text", pronounceable: "volume", pin: "hash", ssh: "terminal", hash: "fingerprint", token: "bolt" };
    const TOOLS = ["ssh", "hash", "token"];
    const POOL = 8192; // mixed bytes prepared for one password: far more than 128 characters draw

    let holder = null; // the state of the open generator page: {bytes, history}
    function wipeValue(st) {
        if (!st) { return; }
        st.turn = (st.turn || 0) + 1; // a mixed draw still on its way is dropped
        if (st.bytes) { vault.zero(st.bytes); st.bytes = null; }
    }
    function wipeTools(st, reason) { vault.genWipers.forEach(function (fn) { fn(st, reason); }); }
    function wipeHistory(st) {
        if (st && st.history) { st.history.forEach(function (item) { vault.zero(item.bytes); }); st.history = []; }
    }
    XN.bus.on("route", function () {
        if (!holder || XN.router.current.viewId === "vault.generator") { return; }
        wipeValue(holder);
        wipeTools(holder, "leave");
        vault.genKit.forget();
        if (XN.state.flags().sensitive) { wipeHistory(holder); }
    });
    XN.bus.on("vault:lock", function () {
        if (!holder) { return; }
        wipeValue(holder);
        wipeHistory(holder);
        wipeTools(holder, "lock");
        vault.genKit.forget();
    });

    /* seven tabs scroll sideways on a narrow screen: bring the chosen one into the bar, without moving the page */
    function showTab(page) {
        Promise.resolve().then(function () { // once the shell has attached the page
            const on = page.querySelector(".tabs button.on");
            const bar = on ? on.parentNode : null;
            if (bar && on.offsetLeft - bar.offsetLeft + on.offsetWidth > bar.scrollLeft + bar.clientWidth) { bar.scrollLeft = on.offsetLeft - bar.offsetLeft - 16; }
        });
        return page;
    }
    function scoreOf(bits) { return bits < 28 ? 0 : bits < 40 ? 1 : bits < 60 ? 2 : bits < 80 ? 3 : 4; }
    function crackText(bits, rate) {
        const crack = L.crackTime(bits, rate);
        return XN.t("vault.crack." + crack.unit, { n: vault.num(crack.n) });
    }
    function remember(st) {
        if (!st.bytes || !st.bytes.length) { return; }
        const text = vault.decode(st.bytes);
        if (st.history.some(function (item) { return vault.decode(item.bytes) === text; })) { return; }
        st.history.unshift({ bytes: L.toBytes(text), mode: st.mode, bits: L.generatorEntropy(st.mode, st.options[st.mode]) });
        st.history.splice(HISTORY_MAX).forEach(function (item) { vault.zero(item.bytes); });
    }

    XN.views.register("vault.generator", {
        titleKey: "vault.nav.generator", icon: "wand", section: "tools", order: 30,
        render: function (ctx) {
            const t = XN.t;
            const st = ctx.local;
            holder = st;
            const asked = ctx.params[0] || null;
            if (asked !== st.asked && (L.GEN_MODES.indexOf(asked) >= 0 || TOOLS.indexOf(asked) >= 0)) { st.mode = asked; }
            st.asked = asked;
            st.mode = st.mode || "password";
            st.history = st.history || [];
            st.options = st.options || {
                password: L.normalizePasswordOptions(), passphrase: L.normalizePassphraseOptions({ words: 6 }),
                pronounceable: L.normalizePronounceableOptions(), pin: L.normalizePinOptions(),
            };
            const opts = function () { return st.options[st.mode]; };
            function refocus(focus) {
                ctx.refresh();
                const el = focus ? document.querySelector(".vault-gen-options " + focus) || document.querySelector(focus) : null;
                if (el && el.focus) { el.focus(); }
            }
            const tabs = { options: L.GEN_MODES.concat(TOOLS).map(function (m) { return { value: m, label: t("vault.gen.mode." + m), icon: MODE_ICONS[m] }; }), value: st.mode,
                onChange: function (v) { st.mode = v; wipeValue(st); wipeTools(st, "tab"); vault.genKit.forget(); refocus(".tabs button.on"); } };
            if (TOOLS.indexOf(st.mode) >= 0) {
                return vault.genTools[st.mode](ctx, { page: function (def) {
                    const kids = Array.prototype.slice.call(arguments, 1);
                    return showTab(vault.page.apply(null, [Object.assign({ title: t("vault.nav.generator"), tabs: tabs }, def)].concat(kids)));
                } });
            }

            const value = h("code.vault-gen-value", { "aria-live": "polite", tabindex: "0" });
            const meter = h("div.vault-gen-meter");
            const warnings = h("div.stack", { role: "status" });
            const historyBox = h("div");
            const rand = vault.genKit.randomPanel(st, { onToggle: function () { changed(); } });

            function generate() {
                wipeValue(st);
                const mixing = vault.genKit.draw(st, POOL);
                if (!mixing) { st.bytes = L.toBytes(L.generate(st.mode, opts())); return; }
                const turn = st.turn;
                const mode = st.mode;
                const chosen = opts();
                mixing.then(function (r) {
                    if (turn === st.turn) {
                        st.mixed = r.mixed;
                        st.bytes = L.toBytes(L.generate(mode, chosen, XN.vaultKeys.poolInt(r.bytes, L.secureInt)));
                        st.show();
                    }
                    vault.zero(r.bytes);
                });
            }
            function show() {
                if (!st.bytes) { value.textContent = "..."; rand.paint(L.generatorEntropy(st.mode, opts()), st.mixed); return; } // a mixed draw on its way
                const text = vault.decode(st.bytes);
                const bits = text ? L.generatorEntropy(st.mode, opts()) : 0;
                const score = scoreOf(bits);
                value.textContent = text || "-";
                rand.paint(bits, st.mixed);
                XN.clear(meter);
                meter.appendChild(vault.meter({ score: score, label: LABELS[score], bits: bits }));
                meter.appendChild(h("div.small.muted", t("vault.gen.length_is", { n: text.length })));
                meter.appendChild(XN.ui.props(L.CRACK_RATES.map(function (r) { return { k: t("vault.gen.rate." + r.id), v: crackText(bits, r.rate) }; })));
                if (text) { meter.appendChild(h("div.xs.muted", t("vault.gen.checked", { n: vault.num(L.strength(text).bits) }))); }
                XN.clear(warnings);
                if (st.mode === "password") {
                    const plan = L.passwordPlan(opts());
                    plan.warnings.forEach(function (w) { warnings.appendChild(h("div.callout.warn.small", t("vault.gen.warn." + w, { n: plan.length }))); });
                }
            }
            function showHistory() {
                XN.clear(historyBox);
                historyBox.appendChild(XN.ui.panel({ title: t("vault.gen.history"), icon: "clock", count: st.history.length,
                    actions: st.history.length ? [{ label: t("vault.gen.history_clear"), icon: "trash", sm: true, ghost: true, onClick: function () { wipeHistory(st); showHistory(); } }] : [] },
                    st.history.length ? h("dl.props", st.history.map(function (item) {
                        return vault.secret({ label: t("vault.gen.mode." + item.mode) + " · " + t("vault.bits", { n: vault.num(item.bits) }), read: function () { return new Uint8Array(item.bytes); } });
                    })) : h("p.small.muted", t("vault.gen.history_empty")),
                    h("p.xs.muted", t(XN.state.flags().sensitive ? "vault.gen.history_sensitive" : "vault.gen.history_note"))));
            }
            /* an option changed: a new value, the controls stay (and keep the focus) */
            function changed() {
                generate();
                show();
            }
            function regenerate() {
                remember(st);
                generate();
                show();
                showHistory();
            }
            function copy() {
                if (!st.bytes || !st.bytes.length) { return; }
                vault.copyBytes(new Uint8Array(st.bytes), t("vault.gen.mode." + st.mode));
                remember(st);
                showHistory();
            }
            function save() {
                if (!st.bytes || !st.bytes.length) { return; }
                remember(st);
                vault.zero(vault.pendingPassword);
                vault.pendingPassword = new Uint8Array(st.bytes);
                XN.router.go(XN.router.href("vault.form", "new"));
            }

            /* ---- controls ---- */
            function check(label, key, note) {
                const o = opts();
                return h("label.vault-check", h("input", { type: "checkbox", checked: !!o[key], onchange: function (ev) { o[key] = ev.target.checked; changed(); } }),
                    h("span", label, note ? h("span.muted.xs", " " + note) : null));
            }
            /* slider + number field on the same value; arrows, Page up / down, Home and End are native on the slider */
            function slider(label, key, min, max) {
                const o = opts();
                const num = h("input", { type: "number", min: min, max: max, value: o[key], "aria-label": label });
                const range = h("input", { type: "range", min: min, max: max, value: o[key], "aria-label": label });
                function set(raw, write) {
                    const n = L.clamp(Math.round(Number(raw)) || min, min, max);
                    range.value = String(n);
                    if (write) { num.value = String(n); }
                    if (o[key] !== n) { o[key] = n; changed(); }
                }
                range.addEventListener("input", function () { set(range.value, true); });
                num.addEventListener("input", function () { const n = Number(num.value); if (n >= min && n <= max) { set(n, false); } });
                num.addEventListener("change", function () { set(num.value, true); });
                return h("div.vault-slider", h("span.small", label), range, num);
            }
            function textOption(label, key, placeholder) {
                const o = opts();
                return h("label.field", h("span", label), h("input", { type: "text", value: o[key], placeholder: placeholder, autocomplete: "off", spellcheck: "false", class: "mono",
                    oninput: function (ev) { o[key] = ev.target.value; changed(); } }));
            }
            /* a class: on / off and its minimum count */
            function classRow(key, label, sample) {
                const o = opts();
                const min = h("input.vault-gen-min", { type: "number", min: 0, max: 32, value: o.min[key], "aria-label": t("vault.gen.min_of", { set: label }), onchange: function (ev) {
                    o.min[key] = L.clamp(Math.round(Number(ev.target.value)) || 0, 0, 32);
                    ev.target.value = String(o.min[key]);
                    changed();
                } });
                return h("div.vault-gen-class", check(label, key, sample), h("label.vault-gen-minbox", h("span.xs.muted", t("vault.gen.min")), min));
            }
            function controls() {
                if (st.mode === "password") {
                    return [slider(t("vault.gen.length"), "length", 4, 128),
                        h("fieldset.vault-gen-set", h("legend", t("vault.gen.sets")),
                            classRow("lower", t("vault.gen.lower"), "a-z"), classRow("upper", t("vault.gen.upper"), "A-Z"), classRow("digits", t("vault.gen.digits"), "0-9"),
                            classRow("symbols", t("vault.gen.symbols"), "!@#$%"), classRow("custom", t("vault.gen.custom"), null), textOption(t("vault.gen.custom_chars"), "customSet", "éàç€£")),
                        textOption(t("vault.gen.exclude"), "exclude", "{}[]"),
                        h("div.vault-checks", check(t("vault.gen.ambiguous"), "avoidAmbiguous", "0 O o 1 l I |"), check(t("vault.gen.norepeat"), "noRepeat"))];
                }
                if (st.mode === "passphrase") {
                    const o = opts();
                    return [slider(t("vault.gen.words"), "words", 3, 12),
                        h("label.field", h("span", t("vault.gen.separator")), h("select", { onchange: function (ev) { o.separator = ev.target.value; changed(); } },
                            L.SEPARATORS.map(function (sep) { return h("option", { value: sep, selected: o.separator === sep }, t("vault.gen.sep." + (sep === "" ? "none" : sep === " " ? "space" : sep === "-" ? "dash" : sep === "." ? "dot" : "underscore"))); }))),
                        h("div.vault-checks", check(t("vault.gen.capitalize"), "capitalize"), check(t("vault.gen.number"), "number")),
                        h("p.small.muted", t("vault.gen.wordlist", { n: L.WORDS.length }))];
                }
                if (st.mode === "pronounceable") {
                    return [slider(t("vault.gen.length"), "length", 4, 128), slider(t("vault.gen.digit_count"), "digits", 0, 8),
                        h("div.vault-checks", check(t("vault.gen.capital_first"), "capitalize")), h("p.small.muted", t("vault.gen.pronounce_note"))];
                }
                return [slider(t("vault.gen.length"), "length", 4, opts().noRepeat ? 10 : 32),
                    h("div.vault-checks", h("label.vault-check", h("input", { type: "checkbox", checked: opts().noRepeat, onchange: function (ev) {
                        opts().noRepeat = ev.target.checked;
                        st.options.pin = L.normalizePinOptions(opts());
                        changed();
                        refocus("input[type=checkbox]"); // the upper bound of the length moves
                    } }), h("span", t("vault.gen.norepeat"))), check(t("vault.gen.notrivial"), "noTrivial", "111, 123, 321")),
                    h("p.small.muted", t("vault.gen.pin_note"))];
            }
            function preset(p) {
                const base = { password: L.normalizePasswordOptions, passphrase: L.normalizePassphraseOptions, pronounceable: L.normalizePronounceableOptions, pin: L.normalizePinOptions }[p.mode];
                remember(st);
                st.mode = p.mode;
                st.options[p.mode] = base(JSON.parse(JSON.stringify(p.options)));
                wipeValue(st);
                refocus("#vaultPreset-" + p.id);
            }

            st.show = show; // a mixed draw lands on the screen drawn last
            if (!st.bytes) { generate(); }
            show();
            showHistory();

            return showTab(vault.page({ title: t("vault.nav.generator"), lead: t("vault.gen.lead"),
                primary: { label: t("ui.copy"), icon: "copy", onClick: copy },
                secondary: [{ label: t("vault.gen.regenerate"), icon: "refresh", onClick: regenerate }, { label: t("vault.gen.save"), icon: "plus", ghost: true, onClick: save }],
                tabs: tabs },
                h("div.cluster.vault-gen-presets", { role: "group", "aria-label": t("vault.gen.presets") }, h("span.xs.muted", t("vault.gen.presets")), L.PRESETS.map(function (p) {
                    const chip = XN.ui.chip(t("vault.gen.preset." + p.id), { onClick: function () { preset(p); } });
                    chip.id = "vaultPreset-" + p.id;
                    return chip;
                })),
                h("div.cols-2.vault-gen", h("div.stack-l", XN.ui.panel({ title: t("vault.gen.result"), icon: "wand", actions: [
                    { label: t("ui.copy"), icon: "copy", sm: true, onClick: copy }, { label: t("vault.gen.regenerate"), icon: "refresh", sm: true, onClick: regenerate }] },
                    h("div.stack-l", value, warnings, meter)), historyBox),
                    h("div.stack-l", XN.ui.panel({ title: t("vault.gen.options"), icon: "settings", class: "vault-gen-options" }, h("div.stack-l", controls())), rand.el)),
                h("div.callout.small", t("vault.gen.note"))));
        },
    });
})();
