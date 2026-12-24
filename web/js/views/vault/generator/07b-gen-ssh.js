/* xnote POC - Vault > Generator > SSH key: Ed25519 (default), RSA 3072 / 4096 or ECDSA P-256 from WebCrypto, shown as a public
   line, an OpenSSH private key (hidden like a password) and a SHA256 fingerprint; simulated (and tagged) where the browser
   cannot. "Save as entry" creates an SSH key entry. The key material is wiped on leave, tab change and lock. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const L = vault.logic;
    const K = XN.vaultKeys;
    const kit = vault.genKit;

    const FOLDER = "dev";

    function wipe(s) {
        if (!s) { return; }
        s.turn += 1;
        K.sshWipe(s.material);
        s.material = null;
        s.busy = false;
    }
    vault.genWipers.push(function (st) {
        wipe(st.ssh);
        if (st.ssh) { st.ssh.pass = ""; }
    });

    /* on a real server the pair is made there, the private key encrypted with the passphrase */
    function serverPair(s) {
        const algorithm = s.alg === "ecdsa256" ? "ecdsa-p256" : s.alg;
        return XN.api.post("/vault/generate", { type: "ssh", algorithm: algorithm, passphrase: s.pass, comment: K.sshComment(s.comment) }).then(function (res) {
            const none = new Uint8Array(0);
            return { alg: s.alg, simulated: false, server: true, publicLine: res.data.public, privateText: res.data.private, print: res.data.fingerprint, pub: none, priv: none, check: none };
        });
    }

    function generate(s) {
        wipe(s);
        s.failed = false;
        if (vault.base && String(s.pass || "").length < 8) { s.paint(); return null; }
        s.busy = true;
        const turn = s.turn;
        s.paint();
        return (vault.base ? serverPair(s) : K.sshGenerate(s.alg)).then(function (material) {
            return (material.server ? Promise.resolve(material.print) : K.sshFingerprint(material)).then(function (print) {
                if (turn !== s.turn) { K.sshWipe(material); return; }
                s.material = material;
                s.print = print;
                s.busy = false;
                s.paint();
            });
        }, function () {
            if (turn !== s.turn) { return; }
            s.busy = false;
            s.failed = true;
            s.paint();
        });
    }

    /* a new "ssh" entry holding the pair; the private key is sealed like any secret */
    vault.addSshEntry = function (material, comment, print) {
        const data = vault.data();
        const today = XN.util.today();
        let n = 1;
        while (XN.util.byId(data.entries, "ssh-new-" + n)) { n += 1; }
        const field = function (key, en, fr, value, secret) { return { key: key, label: { en: en, fr: fr }, value: value, secret: !!secret }; };
        const e = {
            id: "ssh-new-" + n, type: "ssh", title: K.sshComment(comment) || XN.t("vault.gk.ssh.title"), folder: FOLDER, created: today, updated: today, strength: 5,
            tags: material.simulated ? ["ssh", "simulated"] : ["ssh"], history: [{ date: today, author: XN.author.stamp().author, what: "created" }],
            fields: [field("type", "Type", "Type", K.sshInfo(material.alg).entryType), field("fingerprint", "Fingerprint", "Empreinte", print),
                field("public", "Public key", "Clé publique", K.sshPublicLine(material, comment)), field("private", "Private key", "Clé privée", K.sshPrivateText(material, comment), true)],
        };
        data.entries.push(e);
        vault.seal(data);
        XN.search.invalidate("vault");
        XN.bus.emit("data", { mode: "vault" });
        return e;
    };

    vault.genTools.ssh = function (ctx, shell) {
        const t = XN.t;
        const st = ctx.local;
        const s = (st.ssh = st.ssh || { alg: "ed25519", comment: "demo@laptop.example", material: null, print: "", busy: false, turn: 0 });
        const result = h("div.stack-l", { "aria-live": "polite" });
        const rand = kit.randomPanel(st, { keys: true });

        function copyPublic() {
            if (s.material) { vault.copyText(K.sshPublicLine(s.material, s.comment), t("vault.gk.ssh.public")); }
        }
        function save() {
            if (!s.material) { return; }
            const e = vault.addSshEntry(s.material, s.comment, s.print);
            XN.ui.toast(t("vault.gk.ssh.saved"));
            XN.router.go(vault.href(e.id));
        }
        s.paint = function () {
            XN.ui.hideSecrets();
            XN.clear(result);
            rand.paint(K.sshInfo(s.alg).bits);
            if (!s.material) {
                const state = s.failed ? "failed" : (s.busy ? "busy" : "need");
                result.appendChild(h("p.small.muted", { role: "status" }, t("vault.gk.ssh." + state)));
                return;
            }
            const m = s.material;
            result.appendChild(h("div.cluster", kit.tag(m.simulated), h("span.small.muted", K.sshInfo(m.alg).name)));
            if (m.simulated) { result.appendChild(h("div.callout.warn.small", t("vault.gk.ssh.fake"))); }
            result.appendChild(kit.output(t("vault.gk.ssh.public"), K.sshPublicLine(m, s.comment), copyPublic));
            result.appendChild(kit.output(t("vault.gk.ssh.fingerprint"), s.print));
            result.appendChild(h("dl.props", vault.secret({ label: t("vault.gk.ssh.private"), block: true, render: vault.keyRender,
                read: function () { return L.toBytes(K.sshPrivateText(m, s.comment)); } })));
            result.appendChild(h("p.xs.muted", t(m.server ? "vault.gk.ssh.server" : "vault.gk.ssh.nopass")));
        };

        const algorithms = h("fieldset.vault-gen-set", h("legend", t("vault.gk.ssh.algorithm")), K.SSH.map(function (a) {
            return h("label.vault-check", h("input", { type: "radio", name: "vault-ssh-alg", value: a.id, checked: s.alg === a.id, onchange: function () { s.alg = a.id; generate(s); } }),
                h("span", a.name, a.id === "ed25519" ? h("span.muted.xs", " " + t("vault.gk.ssh.default")) : null));
        }));
        const comment = h("label.field", h("span", t("vault.gk.ssh.comment")), h("input", { type: "text", value: s.comment, maxlength: "64", autocomplete: "off", spellcheck: "false", class: "mono",
            oninput: function (ev) { s.comment = ev.target.value; if (s.material) { s.paint(); } } }));

        const passphrase = !vault.base ? null : h("label.field", h("span", t("vault.gk.ssh.pass")), h("input", { type: "password", value: s.pass || "", maxlength: "256", autocomplete: "new-password",
            oninput: function (ev) { s.pass = ev.target.value; } }));

        if (s.material || s.busy) { s.paint(); } else { generate(s); }
        return shell.page({ lead: t("vault.gk.ssh.lead"), primary: { label: t("vault.gk.ssh.copy_public"), icon: "copy", onClick: copyPublic },
            secondary: [{ label: t("vault.gen.regenerate"), icon: "refresh", onClick: function () { generate(s); } }, { label: t("vault.gen.save"), icon: "plus", ghost: true, onClick: save }] },
            h("div.cols-2.vault-gen", XN.ui.panel({ title: t("vault.gk.ssh.result"), icon: "terminal" }, result),
                h("div.stack-l", XN.ui.panel({ title: t("vault.gen.options"), icon: "settings", class: "vault-gen-options" }, h("div.stack-l", algorithms, comment, passphrase)), rand.el)));
    };
})();
