/* xnote POC - Vault > Generator: password (length, sets, no ambiguous characters) and passphrase (words, separator), entropy /
   strength meter, copy with the clipboard countdown. The generated value lives in a Uint8Array, zeroed when replaced, when
   the page is left or when the vault locks. Route: #/vault/generator. View id: vault.generator */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const L = vault.logic;

    let holder = null; // the state of the open generator page: {bytes}
    function wipe(st) {
        if (st && st.bytes) { vault.zero(st.bytes); st.bytes = null; }
    }
    XN.bus.on("route", function () { if (holder && XN.router.current.viewId !== "vault.generator") { wipe(holder); } });
    XN.bus.on("vault:lock", function () { wipe(holder); });

    function scoreOf(bits) { return bits < 28 ? 0 : bits < 40 ? 1 : bits < 60 ? 2 : bits < 80 ? 3 : 4; }
    const LABELS = ["very_weak", "weak", "fair", "strong", "excellent"];

    XN.views.register("vault.generator", {
        titleKey: "vault.nav.generator", icon: "wand", section: "tools", order: 30,
        render: function (ctx) {
            const st = ctx.local;
            holder = st;
            st.mode = st.mode || "password";
            st.pw = st.pw || { length: 20, lower: true, upper: true, digits: true, symbols: true, avoidAmbiguous: false };
            st.pp = st.pp || { words: 8, separator: "-", capitalize: false, number: false };

            function generate() {
                wipe(st);
                const text = st.mode === "password" ? L.generatePassword(st.pw) : L.generatePassphrase(st.pp);
                st.bytes = L.toBytes(text);
            }
            if (!st.bytes) { generate(); }
            const value = vault.decode(st.bytes);
            const bits = st.mode === "password" ? L.passwordEntropy(st.pw) : L.passphraseEntropy(st.pp);
            const score = scoreOf(bits);
            const crack = L.crackTime(bits);
            const fresh = L.strength(value);

            const out = h("div.vault-gen-out", h("code.vault-gen-value", { "aria-live": "polite" }, value));
            const label = XN.t(st.mode === "password" ? "vault.gen.password" : "vault.gen.passphrase");

            const meter = h("div.vault-gen-meter", vault.meter({ score: score, label: LABELS[score], bits: bits }),
                h("div.small.muted", crack.unit === "forever" ? XN.t("vault.crack.forever") : XN.t("vault.crack." + crack.unit, { n: vault.num(crack.n) })),
                h("div.xs.muted", XN.t("vault.gen.checked", { n: vault.num(fresh.bits) })));

            function setPw(k, v) { st.pw[k] = v; generate(); ctx.refresh(); }
            function setPp(k, v) { st.pp[k] = v; generate(); ctx.refresh(); }
            function toggle(label, key, obj, setter, note) {
                return h("label.vault-check", h("input", { type: "checkbox", checked: obj[key], onchange: function (ev) { setter(key, ev.target.checked); } }), h("span", label, note ? h("span.muted.xs", " " + note) : null));
            }
            function slider(label, min, max, val, onSet) {
                const num = h("input", { type: "number", min: min, max: max, value: val, "aria-label": label, onchange: function (ev) { onSet(L.clamp(Number(ev.target.value) || min, min, max)); } });
                const range = h("input", { type: "range", min: min, max: max, value: val, "aria-label": label, oninput: function (ev) { num.value = ev.target.value; }, onchange: function (ev) { onSet(Number(ev.target.value)); } });
                return h("div.vault-slider", h("span.small", label), range, num);
            }

            let controls;
            if (st.mode === "password") {
                controls = h("div.stack-l", slider(XN.t("vault.gen.length"), 8, 64, st.pw.length, function (v) { setPw("length", v); }),
                    h("div.vault-checks", toggle(XN.t("vault.gen.lower"), "lower", st.pw, setPw, "a-z"), toggle(XN.t("vault.gen.upper"), "upper", st.pw, setPw, "A-Z"),
                        toggle(XN.t("vault.gen.digits"), "digits", st.pw, setPw, "0-9"), toggle(XN.t("vault.gen.symbols"), "symbols", st.pw, setPw, "!@#$%"),
                        toggle(XN.t("vault.gen.ambiguous"), "avoidAmbiguous", st.pw, setPw, "O 0 o I l 1 |")));
            } else {
                controls = h("div.stack-l", slider(XN.t("vault.gen.words"), 3, 12, st.pp.words, function (v) { setPp("words", v); }),
                    XN.ui.field(XN.t("vault.gen.separator"), h("select", { onchange: function (ev) { setPp("separator", ev.target.value); } },
                        L.SEPARATORS.map(function (sep) { return h("option", { value: sep, selected: st.pp.separator === sep }, XN.t("vault.gen.sep." + (sep === "" ? "none" : sep === " " ? "space" : sep === "-" ? "dash" : sep === "." ? "dot" : "underscore"))); }))),
                    h("div.vault-checks", toggle(XN.t("vault.gen.capitalize"), "capitalize", st.pp, setPp), toggle(XN.t("vault.gen.number"), "number", st.pp, setPp)),
                    h("p.small.muted", XN.t("vault.gen.wordlist", { n: L.WORDS.length })));
            }

            return vault.page({ title: XN.t("vault.nav.generator"), lead: XN.t("vault.gen.lead"),
                primary: { label: XN.t("ui.copy"), icon: "copy", onClick: function () { vault.copyBytes(L.toBytes(vault.decode(st.bytes)), label); } },
                secondary: [{ label: XN.t("vault.gen.regenerate"), icon: "refresh", onClick: function () { generate(); ctx.refresh(); } },
                    { label: XN.t("vault.gen.save"), icon: "plus", ghost: true, onClick: function () { XN.ui.toast(XN.t("ui.simulated")); } }],
                tabs: { options: [{ value: "password", label: XN.t("vault.gen.password"), icon: "key" }, { value: "passphrase", label: XN.t("vault.gen.passphrase"), icon: "text" }], value: st.mode,
                    onChange: function (v) { st.mode = v; generate(); ctx.refresh(); } } },
                h("div.cols-2", XN.ui.panel({ title: XN.t("vault.gen.result"), icon: "wand" }, h("div.stack-l", out, meter)), XN.ui.panel({ title: XN.t("vault.gen.options"), icon: "settings" }, controls)),
                h("div.callout.small", XN.t("vault.gen.note")));
        },
    });
})();
