/* xnote POC - Vault generator, shared by its tools: the randomness panel (OS CSPRNG, optional extra entropy mixed in), the
   collector of the extra sources (timings only, never which key), a segmented control that keeps the focus and key blocks. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const K = XN.vaultKeys;

    const kit = (vault.genKit = {});
    vault.genTools = {};  // id -> render(ctx, shell), the tools that are not a password mode
    vault.genWipers = []; // fn(st, reason: "tab" | "leave" | "lock"): what a tool must forget

    /* a PEM block keeps its lines */
    vault.keyRender = function (text, box) { box.appendChild(h("pre.vault-key", text)); };

    /* ---------- Extra sources: a ring of pointer / key timings, plus timer jitter measured when drawing ---------- */
    const RING = 512;
    const ring = new Float64Array(RING);
    const EVENTS = ["pointermove", "pointerdown", "keydown", "keyup"];
    let samples = 0;
    let listening = false;
    let onSample = null;
    function sample(ev) {
        const at = (samples * 2) % RING;
        ring[at] = performance.now();
        ring[at + 1] = ev.type.indexOf("pointer") === 0 ? (ev.clientX || 0) * 8192 + (ev.clientY || 0) : (ev.timeStamp || 0); // never ev.key
        samples += 1;
        if (onSample) { onSample(samples); }
    }
    function listen(on) {
        if (on === listening) { return; }
        listening = on;
        EVENTS.forEach(function (name) { document[on ? "addEventListener" : "removeEventListener"](name, sample, true); });
    }
    function jitter() {
        const out = new Float64Array(32);
        let previous = performance.now();
        for (let i = 0; i < out.length; i += 1) {
            let spins = 0;
            let now = previous;
            while (now === previous && spins < 20000) { now = performance.now(); spins += 1; }
            out[i] = (now - previous) * 1000 + spins;
            previous = now;
        }
        return out;
    }
    kit.forget = function () { listen(false); onSample = null; ring.fill(0); samples = 0; };
    /* null when mixing is off (draw synchronously then), else a promise of {bytes, mixed} */
    kit.draw = function (st, n) {
        if (!st.mix) { return null; }
        const noise = jitter();
        return K.mix(n, K.concat([new Uint8Array(ring.buffer), new Uint8Array(noise.buffer)]));
    };

    /* ---------- Small controls ---------- */
    /* ui.seg that redraws itself and keeps the focus on the chosen button */
    kit.segment = function (options, value, onChange, label) {
        const wrap = h("div");
        function draw(current) {
            XN.clear(wrap);
            wrap.appendChild(XN.ui.seg(options, current, function (next) {
                draw(next);
                const on = wrap.querySelector("button.on");
                if (on && on.focus) { on.focus(); }
                onChange(next);
            }, label));
        }
        draw(value);
        return wrap;
    };
    kit.tag = function (simulated) { return XN.ui.tag(XN.t(simulated ? "vault.gk.simulated" : "vault.gk.real"), simulated ? "warn" : "ok"); };
    /* a copyable block of output text */
    kit.output = function (label, text, onCopy) {
        return h("div.vault-out-block", h("div.cluster", h("span.xs.muted.grow", label), XN.ui.copyButton(null, label, onCopy || function () { vault.copyText(text, label); })),
            h("code.vault-out", { tabindex: "0" }, text));
    };

    /* ---------- The randomness panel: source, estimated bits, the mix switch ----------
       opts: {keys: true} for key pairs (no switch), onToggle() when the switch moves. -> {el, paint(bits, mixed)} */
    kit.randomPanel = function (st, opts) {
        const t = XN.t;
        const body = h("div.stack");
        const count = h("span.num");
        let last = { bits: 0, mixed: true };
        function paint(bits, mixed) {
            last = { bits: bits, mixed: mixed !== false };
            XN.clear(body);
            if (opts.keys) {
                body.appendChild(XN.ui.props([{ k: t("vault.gk.rand.source"), v: t("vault.gk.rand.keys") }, { k: t("vault.gk.rand.security"), v: t("vault.gk.rand.security_value", { n: bits }) }]));
                body.appendChild(h("p.xs.muted", t("vault.gk.rand.keys_mix")));
            } else {
                const source = st.mix ? (last.mixed ? "mixed" : "unavailable") : "os";
                count.textContent = String(samples);
                body.appendChild(XN.ui.props([{ k: t("vault.gk.rand.source"), v: t("vault.gk.rand." + source) }, { k: t("vault.gk.rand.bits"), v: t("vault.gk.rand.bits_value", { n: vault.num(bits) }) },
                    st.mix ? { k: t("vault.gk.rand.samples"), v: count } : null]));
            }
            body.appendChild(h("p.xs.muted", t("vault.gk.rand.help")));
        }
        const toggle = opts.keys ? null : h("label.vault-check", h("input", { type: "checkbox", checked: !!st.mix, onchange: function (ev) {
            st.mix = ev.target.checked;
            if (!st.mix) { kit.forget(); } else { listen(true); }
            paint(last.bits, true);
            if (opts.onToggle) { opts.onToggle(); }
        } }), h("span", t("vault.gk.rand.mix"), h("span.muted.xs", " " + t("vault.gk.rand.mix_help"))));
        if (st.mix && !opts.keys) { listen(true); }
        onSample = function (n) { count.textContent = String(n); };
        return { el: XN.ui.panel({ title: t("vault.gk.rand.title"), icon: "shield", class: "vault-rand" }, h("div.stack", toggle, body)), paint: paint };
    };
})();
