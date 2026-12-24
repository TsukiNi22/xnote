/* xnote POC - Vault > Generator > Hash and Token. Hash: a text or a local file with SHA-256/384/512 (real, crypto.subtle) or a
   simulated SHA3 / BLAKE2b / BLAKE3, alone or chained, in hex or base64; Argon2id is "real app only". Token: N random bytes
   in hex, base64 or base32. Nothing leaves the page. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const L = vault.logic;
    const K = XN.vaultKeys;
    const kit = vault.genKit;

    const FILE_MAX = 64 * 1048576;
    const STEPS_MIN = 2;
    const STEPS_MAX = 4;
    const ARGON = "argon2id";

    vault.genWipers.push(function (st, reason) {
        if (st.token) { st.token.turn += 1; K.wipe(st.token.bytes); st.token.bytes = null; }
        const s = st.hash;
        if (s && (reason === "lock" || (reason === "leave" && XN.state.flags().sensitive))) {
            s.turn += 1;
            s.text = "";
            s.out = null;
            if (s.file) { K.wipe(s.file.bytes); s.file = null; }
        }
    });

    function compute(s) {
        s.turn += 1;
        const turn = s.turn;
        const data = s.source === "file" ? (s.file ? s.file.bytes : null) : (s.text ? L.toBytes(s.text) : null);
        if (!s.chain && s.algo === ARGON) { s.out = { argon: true }; s.paint(); return null; }
        if (!data) { s.out = null; s.paint(); return null; }
        const steps = s.chain ? s.steps : [s.algo];
        return (vault.base ? serverHash(steps, data) : K.chain(steps, data)).then(function (r) {
            if (turn !== s.turn) { return; }
            s.out = r;
            s.paint();
        });
    }

    /* on a real server every algorithm is computed by it (nothing simulated); the bytes go raw, never in JSON */
    function serverHash(steps, data) {
        const body = new Blob([data], { type: "application/octet-stream" });
        return XN.api.upload("/vault/hash", body, { query: { steps: steps.join(","), format: "hex" } }).then(function (res) {
            const bytes = Uint8Array.from(res.data.value.match(/../g) || [], function (x) { return parseInt(x, 16); });
            return { bytes: bytes, simulated: false, steps: steps.map(function (id) { return { id: id }; }) };
        });
    }
    function hashName(id) { const name = K.hashInfo(id).name; return vault.base || K.isReal(id) ? name : XN.t("vault.gk.hash.sim_name", { name: name }); }
    function algoSelect(label, value, onChange, withArgon) {
        const options = K.HASHES.map(function (a) { return h("option", { value: a.id, selected: value === a.id }, hashName(a.id)); });
        if (withArgon) { options.push(h("option", { value: ARGON, selected: value === ARGON }, XN.t("vault.gk.hash.argon_name"))); }
        return h("select", { "aria-label": label, onchange: function (ev) { onChange(ev.target.value); } }, options);
    }

    vault.genTools.hash = function (ctx, shell) {
        const t = XN.t;
        const st = ctx.local;
        const s = (st.hash = st.hash || { source: "text", text: "", file: null, algo: "sha256", chain: false, steps: ["sha3-512", "blake2b", "sha256"], format: "hex", out: null, turn: 0 });
        const result = h("div.stack", { "aria-live": "polite" });
        const input = h("div.stack");
        const algorithm = h("div.stack");

        function outputText() { return s.out && s.out.bytes ? K.encode(s.out.bytes, s.format) : ""; }
        function copy() { if (outputText()) { vault.copyText(outputText(), t("vault.gk.hash.result")); } }
        s.paint = function () {
            XN.clear(result);
            if (!s.out) { result.appendChild(h("p.small.muted", t("vault.gk.hash.empty"))); return; }
            if (s.out.argon) { result.appendChild(h("div.callout.small", t("vault.gk.hash.argon"))); return; }
            result.appendChild(h("div.cluster", kit.tag(s.out.simulated), h("span.small.muted", s.out.steps.map(function (x) { return K.hashInfo(x.id).name; }).join(" → "))));
            if (s.out.simulated) { result.appendChild(h("div.callout.warn.small", t("vault.gk.hash.simulated"))); }
            result.appendChild(kit.output(t("vault.gk.hash.result"), outputText(), copy));
            result.appendChild(h("span.xs.muted", t("vault.gk.hash.size", { n: s.out.bytes.length })));
        };

        function drawInput() {
            XN.clear(input);
            if (s.source === "text") {
                const area = h("textarea.vault-note-input", { rows: 6, spellcheck: "false", "aria-label": t("vault.gk.hash.text_label") });
                area.value = s.text;
                const later = XN.util.debounce(function () { compute(s); }, 200);
                area.addEventListener("input", function () { s.text = area.value; later(); });
                input.appendChild(area);
                return;
            }
            const info = h("p.small.muted", { role: "status" }, s.file ? t("vault.gk.hash.file_info", { name: s.file.name, size: XN.util.fmtSize(s.file.size) }) : "");
            const picker = h("input", { type: "file", "aria-label": t("vault.gk.hash.file_label"), onchange: function (ev) {
                const file = ev.target.files && ev.target.files[0];
                if (!file) { return; }
                if (file.size > FILE_MAX) { info.textContent = t("vault.gk.hash.too_big", { size: XN.util.fmtSize(FILE_MAX) }); return; }
                file.arrayBuffer().then(function (buffer) {
                    s.file = { name: file.name, size: file.size, bytes: new Uint8Array(buffer) };
                    info.textContent = t("vault.gk.hash.file_info", { name: file.name, size: XN.util.fmtSize(file.size) });
                    compute(s);
                });
            } });
            input.appendChild(picker);
            input.appendChild(info);
        }
        /* the algorithm list, or the steps of the chain with what a chain does and does not do */
        function drawAlgorithm(focusStep) {
            XN.clear(algorithm);
            if (!s.chain) {
                algorithm.appendChild(h("label.field", h("span", t("vault.gk.hash.algorithm")), algoSelect(t("vault.gk.hash.algorithm"), s.algo, function (v) { s.algo = v; compute(s); }, true)));
                return;
            }
            const selects = s.steps.map(function (id, i) {
                const label = t("vault.gk.hash.step", { n: i + 1 });
                return algoSelect(label, id, function (v) { s.steps[i] = v; compute(s); }, false);
            });
            algorithm.appendChild(h("ol.vault-steps", selects.map(function (select, i) {
                return h("li", select, XN.ui.action({ icon: "trash", title: t("vault.gk.hash.remove", { n: i + 1 }), sm: true, ghost: true, disabled: s.steps.length <= STEPS_MIN, onClick: function () {
                    s.steps.splice(i, 1);
                    drawAlgorithm(Math.min(i, s.steps.length - 1));
                    compute(s);
                } }));
            })));
            if (s.steps.length < STEPS_MAX) {
                algorithm.appendChild(h("div", XN.ui.action({ label: t("vault.gk.hash.add"), icon: "plus", sm: true, onClick: function () { s.steps.push("sha256"); drawAlgorithm(s.steps.length - 1); compute(s); } })));
            }
            algorithm.appendChild(h("div.callout.small.vault-chain-help", h("b", t("vault.gk.chain.title")),
                h("ul", ["preimage", "collision", "secret", "password"].map(function (k) { return h("li", t("vault.gk.chain." + k)); }))));
            if (focusStep !== undefined && selects[focusStep] && selects[focusStep].focus) { selects[focusStep].focus(); }
        }

        const source = kit.segment([{ value: "text", label: t("vault.gk.hash.text") }, { value: "file", label: t("vault.gk.hash.file") }], s.source,
            function (v) { s.source = v; drawInput(); compute(s); }, t("vault.gk.hash.input"));
        const chain = h("label.vault-check", h("input", { type: "checkbox", checked: s.chain, onchange: function (ev) { s.chain = ev.target.checked; drawAlgorithm(); compute(s); } }),
            h("span", t("vault.gk.hash.chain")));
        const format = kit.segment([{ value: "hex", label: "hex" }, { value: "base64", label: "base64" }], s.format, function (v) { s.format = v; s.paint(); }, t("vault.gk.hash.output"));
        drawInput();
        drawAlgorithm();
        compute(s);

        return shell.page({ lead: t("vault.gk.hash.lead"), primary: { label: t("ui.copy"), icon: "copy", onClick: copy } },
            h("div.cols-2.vault-gen", h("div.stack-l", XN.ui.panel({ title: t("vault.gk.hash.input"), icon: "text" }, h("div.stack", source, input)),
                XN.ui.panel({ title: t("vault.gk.hash.result"), icon: "fingerprint" }, result)),
                XN.ui.panel({ title: t("vault.gen.options"), icon: "settings", class: "vault-gen-options" },
                    h("div.stack-l", chain, algorithm, h("div.field", h("span", t("vault.gk.hash.output")), format)))));
    };

    vault.genTools.token = function (ctx, shell) {
        const t = XN.t;
        const st = ctx.local;
        const s = (st.token = st.token || { n: 32, format: "hex", bytes: null, mixed: true, turn: 0 });
        const result = h("div.stack", { "aria-live": "polite" });
        const rand = kit.randomPanel(st, { onToggle: function () { generate(); } });
        const number = h("input", { type: "number", min: 1, max: 1024, value: s.n, "aria-label": t("vault.gk.token.bytes"), onchange: function () { setSize(number.value); } });

        function text() { return s.bytes ? K.encode(s.bytes, s.format) : ""; }
        function paint() {
            XN.clear(result);
            rand.paint(s.n * 8, s.mixed);
            if (!s.bytes) { return; }
            result.appendChild(kit.output(t("vault.gk.token.result"), text(), copy));
            result.appendChild(h("span.xs.muted", t("vault.gk.token.size", { n: s.bytes.length, bits: s.bytes.length * 8 })));
        }
        function generate() {
            s.turn += 1;
            const turn = s.turn;
            K.wipe(s.bytes);
            s.bytes = null;
            const mixed = kit.draw(st, s.n);
            if (!mixed) { s.bytes = K.random(s.n); paint(); return; }
            paint();
            mixed.then(function (r) {
                if (turn !== s.turn) { K.wipe(r.bytes); return; }
                s.bytes = r.bytes;
                s.mixed = r.mixed;
                paint();
            });
        }
        function setSize(raw) {
            s.n = L.clamp(Math.round(Number(raw)) || 32, 1, 1024);
            number.value = String(s.n);
            generate();
        }
        function copy() { if (s.bytes) { vault.copyBytes(L.toBytes(text()), t("vault.gk.token.result")); } }
        function save() {
            if (!s.bytes) { return; }
            vault.zero(vault.pendingPassword);
            vault.pendingPassword = L.toBytes(text());
            XN.router.go(XN.router.href("vault.form", "new"));
        }

        const sizes = h("div.cluster", [16, 32, 64].map(function (n) { return XN.ui.chip(String(n), { onClick: function () { setSize(n); } }); }));
        const format = kit.segment(K.FORMATS.map(function (f) { return { value: f, label: f }; }), s.format, function (v) { s.format = v; paint(); }, t("vault.gk.token.format"));
        if (s.bytes) { paint(); } else { generate(); }

        return shell.page({ lead: t("vault.gk.token.lead"), primary: { label: t("ui.copy"), icon: "copy", onClick: copy },
            secondary: [{ label: t("vault.gen.regenerate"), icon: "refresh", onClick: generate }, { label: t("vault.gen.save"), icon: "plus", ghost: true, onClick: save }] },
            h("div.cols-2.vault-gen", XN.ui.panel({ title: t("vault.gk.token.result"), icon: "bolt" }, result),
                h("div.stack-l", XN.ui.panel({ title: t("vault.gen.options"), icon: "settings", class: "vault-gen-options" },
                    h("div.stack-l", h("label.field", h("span", t("vault.gk.token.bytes")), number), sizes, h("div.field", h("span", t("vault.gk.token.format")), format))), rand.el)));
    };
})();
