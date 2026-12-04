/* xnote POC - the shared archive export dialog, XN.ui.archiveExport(opts), and its DOM-free helpers, XN.archive.
   The export is simulated, except two cases without password: a .zip (store only, no compression, no library) and a "plain file"
   whose data format is flagged real. 7z, tar.gz, tar.zst and the AES-256 encryption are never written by the POC. A password is
   never kept after the dialog closes.

   XN.ui.archiveExport({
       title, lead,                         translated strings (both optional)
       fileName: "name",                    without extension
       formats: [{id, label,                the DATA formats; label, detail, warn = translated strings
                  ext,                      file extension without dot
                  detail, warn,             one line under the choice / a warning shown while the format is chosen
                  real,                     true = the plain file is really written; else tagged "Simulated"
                  encrypted}],              true = the format protects itself (tag, softer no-password notice)
       dataFormat: id,                      the format the user ALREADY chose: the dialog is locked to it (one read-only line).
                                            Without it (and with several formats) the dialog offers the list
       containers: ["zip", "7z", "tar.gz", "tar.zst", "file"],   "file" = plain file, no archive
       format: "zip", level: 5,             initial container and compression level
       items: [...] | (dataFormatId) => [{id, label, detail, size,   the include list; size in bytes (from data when missing)
                checked: true, required,    required = always included
                clear,                      readable content: a sensitive base then refuses an export without password
                path, data}],               path in the archive; data = string | Uint8Array | (dataFormatId) => either
       sensitive,                           default: XN.state.flags().sensitive
       confirm(result, proceed),            optional guard run before the export; call proceed() to go on
       onDone(result), onClose(),
   }) -> {el, close(), result()}

   A formats list of STRINGS is the container list (older callers). A plain file takes the extension of the single checked item:
   it is offered only while at most one item is checked; chosen before more were ticked, it gives way to zip, with a note.

   result = {name, fileName, dataFormat, container, format (= container), fallback, level, encrypted, cipher: "AES-256" | null,
             readable (readable items and no password), items: [{id, label, path, size}], count, size, outSize, sha256 (fake),
             date, downloadable} */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;

    XN.i18n.register({
        en: {
            "arc.title": "Export as an archive", "arc.file_name": "File name", "arc.format": "Format", "arc.data_format": "Data format", "arc.locked": "Format:", "arc.container": "Container",
            "arc.plain_file": "Plain file (no archive)", "arc.simulated": "Simulated", "arc.encrypted_tag": "Encrypted",
            "arc.fallback": "A plain file holds one item: the checked items go into a .zip.", "arc.total_file": "{n} item, {size} · written as it is",
            "arc.warn_plain_file": "No password: the file is not encrypted. Anyone who gets it can read it.",
            "arc.warn_own": "No password added: the data keeps the encryption of its own format.",
            "arc.done_file": "File ready (simulated).", "arc.done_file_real": "File ready.",
            "arc.download_note_file": "The downloaded file holds demo content.",
            "arc.sim_inside": "{format} is simulated: the file inside the archive is a placeholder.", "arc.level": "Compression level",
            "arc.level.store": "Store (no compression)", "arc.level.fast": "Fast", "arc.level.normal": "Normal", "arc.level.high": "High", "arc.level.max": "Maximum",
            "arc.include": "Include", "arc.all": "All", "arc.none": "None", "arc.required": "Always included", "arc.clear_item": "Readable",
            "arc.total": "{n} item(s), {size} · about {out} once packed", "arc.nothing": "Select at least one item.",
            "arc.password": "Password", "arc.password2": "Repeat the password", "arc.optional": "Optional: empty means no encryption.", "arc.show": "Show", "arc.hide": "Hide",
            "arc.warn_plain": "No password: the archive is not encrypted. Anyone who gets the file can read it.",
            "arc.aes": "Encrypted with AES-256. There is no way to recover a lost password.", "arc.mismatch": "The two passwords differ.",
            "arc.need_password": "Sensitive base: the selection holds readable data, a password is required.",
            "arc.weak": "This password is weak: a longer one protects the archive better.",
            "arc.strength.0": "Very weak", "arc.strength.1": "Weak", "arc.strength.2": "Fair", "arc.strength.3": "Strong", "arc.strength.4": "Excellent",
            "arc.strength": "Password strength", "arc.export": "Export", "arc.done": "Archive ready (simulated).", "arc.done_real": "Archive ready.",
            "arc.res.file": "File", "arc.res.format": "Format", "arc.res.level": "Level", "arc.res.encryption": "Encryption", "arc.res.items": "Items", "arc.res.size": "Size",
            "arc.res.sha": "SHA-256", "arc.res.plain": "None", "arc.size_pair": "{size} → about {out}",
            "arc.download": "Download .{ext}", "arc.download_note": "The downloaded file holds demo content, stored without compression.",
            "arc.sim_note": "POC: this format is not written to disk. The sizes and the fingerprint are made up.", "arc.back": "Change options",
        },
        fr: {
            "arc.title": "Exporter en archive", "arc.file_name": "Nom du fichier", "arc.format": "Format", "arc.data_format": "Format des données", "arc.locked": "Format :", "arc.container": "Conteneur",
            "arc.plain_file": "Fichier seul (sans archive)", "arc.simulated": "Simulé", "arc.encrypted_tag": "Chiffré",
            "arc.fallback": "Un fichier seul ne tient qu'un élément : les éléments cochés vont dans un .zip.", "arc.total_file": "{n} élément, {size} · écrit tel quel",
            "arc.warn_plain_file": "Sans mot de passe : le fichier n'est pas chiffré. Quiconque l'obtient peut le lire.",
            "arc.warn_own": "Aucun mot de passe ajouté : les données gardent le chiffrement de leur propre format.",
            "arc.done_file": "Fichier prêt (simulé).", "arc.done_file_real": "Fichier prêt.",
            "arc.download_note_file": "Le fichier téléchargé contient des données de démonstration.",
            "arc.sim_inside": "{format} est simulé : le fichier dans l'archive est un contenu factice.", "arc.level": "Niveau de compression",
            "arc.level.store": "Stockage (sans compression)", "arc.level.fast": "Rapide", "arc.level.normal": "Normal", "arc.level.high": "Élevé", "arc.level.max": "Maximal",
            "arc.include": "Contenu", "arc.all": "Tout", "arc.none": "Rien", "arc.required": "Toujours inclus", "arc.clear_item": "Lisible",
            "arc.total": "{n} élément(s), {size} · environ {out} une fois compressé", "arc.nothing": "Choisissez au moins un élément.",
            "arc.password": "Mot de passe", "arc.password2": "Répétez le mot de passe", "arc.optional": "Facultatif : vide = pas de chiffrement.", "arc.show": "Afficher", "arc.hide": "Masquer",
            "arc.warn_plain": "Sans mot de passe : l'archive n'est pas chiffrée. Quiconque obtient le fichier peut le lire.",
            "arc.aes": "Chiffrée en AES-256. Un mot de passe perdu ne peut pas être retrouvé.", "arc.mismatch": "Les deux mots de passe diffèrent.",
            "arc.need_password": "Base sensible : la sélection contient des données lisibles, un mot de passe est obligatoire.",
            "arc.weak": "Ce mot de passe est faible : un plus long protège mieux l'archive.",
            "arc.strength.0": "Très faible", "arc.strength.1": "Faible", "arc.strength.2": "Moyen", "arc.strength.3": "Fort", "arc.strength.4": "Excellent",
            "arc.strength": "Force du mot de passe", "arc.export": "Exporter", "arc.done": "Archive prête (simulée).", "arc.done_real": "Archive prête.",
            "arc.res.file": "Fichier", "arc.res.format": "Format", "arc.res.level": "Niveau", "arc.res.encryption": "Chiffrement", "arc.res.items": "Éléments", "arc.res.size": "Taille",
            "arc.res.sha": "SHA-256", "arc.res.plain": "Aucun", "arc.size_pair": "{size} → environ {out}",
            "arc.download": "Télécharger le .{ext}", "arc.download_note": "Le fichier téléchargé contient des données de démonstration, sans compression.",
            "arc.sim_note": "POC : ce format n'est pas écrit sur le disque. Les tailles et l'empreinte sont inventées.", "arc.back": "Modifier les options",
        },
    });

    XN.ui = XN.ui || {};
    const ui = XN.ui;
    const A = (XN.archive = {});

    /* ---------- DOM-free helpers ---------- */
    A.FORMATS = [{ id: "zip", ext: "zip", gain: 0.55 }, { id: "7z", ext: "7z", gain: 0.68 }, { id: "tar.gz", ext: "tar.gz", gain: 0.56 }, { id: "tar.zst", ext: "tar.zst", gain: 0.62 }];
    /* "no archive": one data file written as it is. Not in FORMATS, which lists the archives only */
    A.PLAIN = { id: "file", ext: "", gain: 0 };
    A.format = function (id) { return id === A.PLAIN.id ? A.PLAIN : A.FORMATS.filter(function (f) { return f.id === id; })[0] || A.FORMATS[0]; };
    A.extOf = function (path) {
        const m = /\.([A-Za-z0-9]+)$/.exec(String(path || ""));
        return m ? m[1].toLowerCase() : "";
    };
    A.MIME = { csv: "text/csv", json: "application/json", md: "text/markdown", html: "text/html", txt: "text/plain", zip: "application/zip" };
    A.mime = function (name) { return A.MIME[A.extOf(name)] || "application/octet-stream"; };
    A.levelName = function (level) { return level <= 0 ? "store" : level <= 3 ? "fast" : level <= 6 ? "normal" : level <= 8 ? "high" : "max"; };
    /* estimated size of the packed archive: 128 bytes of headers per item, the gain grows with the level */
    A.estimate = function (size, count, formatId, level) {
        if (formatId === A.PLAIN.id) { return size; }
        const gain = level <= 0 ? 0 : A.format(formatId).gain * (0.6 + 0.4 * Math.min(9, level) / 9);
        return Math.round(size * (1 - gain)) + count * 128;
    };
    /* the name of the written file; an encrypted tar or plain file has no encryption of its own, hence ".enc".
       ext = the extension of the data file, for a plain file only */
    A.outName = function (fileName, formatId, encrypted, ext) {
        const clean = String(fileName || "").replace(/[\\/:*?"<>|\u0000-\u001f]+/g, "-").replace(/^[.\s]+|[.\s]+$/g, "") || "export";
        const plain = formatId === A.PLAIN.id;
        const suffix = plain ? String(ext || "") : A.format(formatId).ext;
        const stem = suffix && clean.toLowerCase().endsWith("." + suffix) ? clean.slice(0, -(suffix.length + 1)) : clean;
        return stem + (suffix ? "." + suffix : "") + (encrypted && (plain || suffix.indexOf("tar") === 0) ? ".enc" : "");
    };
    A.bytes = function (value, arg) {
        const v = typeof value === "function" ? value(arg) : value;
        if (v instanceof Uint8Array) { return v; }
        return new TextEncoder().encode(v === undefined || v === null ? "" : String(v));
    };
    const CRC = (function () {
        const table = new Uint32Array(256);
        for (let n = 0; n < 256; n += 1) {
            let c = n;
            for (let k = 0; k < 8; k += 1) { c = (c & 1) ? (0xedb88320 ^ (c >>> 1)) : (c >>> 1); }
            table[n] = c >>> 0;
        }
        return table;
    })();
    A.crc32 = function (bytes) {
        let c = 0xffffffff;
        for (let i = 0; i < bytes.length; i += 1) { c = CRC[(c ^ bytes[i]) & 255] ^ (c >>> 8); }
        return (c ^ 0xffffffff) >>> 0;
    };
    /* a store-only .zip: files = [{path, data: Uint8Array}] -> Uint8Array (UTF-8 names, the fixed demo date) */
    A.zip = function (files) {
        const DOS_DATE = ((2026 - 1980) << 9) | (12 << 5) | 2;
        const DOS_TIME = 9 << 11;
        const chunks = [];
        const central = [];
        let offset = 0;
        function record(fields) {
            const out = [];
            fields.forEach(function (f) { for (let i = 0; i < f[1]; i += 1) { out.push((f[0] >>> (8 * i)) & 255); } });
            return new Uint8Array(out);
        }
        function push(list, bytes) { list.push(bytes); return bytes.length; }
        files.forEach(function (file) {
            const name = new TextEncoder().encode(file.path);
            const crc = A.crc32(file.data);
            const common = [[20, 2], [0x0800, 2], [0, 2], [DOS_TIME, 2], [DOS_DATE, 2], [crc, 4], [file.data.length, 4], [file.data.length, 4], [name.length, 2], [0, 2]];
            const start = offset;
            offset += push(chunks, record([[0x04034b50, 4]].concat(common)));
            offset += push(chunks, name);
            offset += push(chunks, file.data);
            central.push(record([[0x02014b50, 4], [20, 2]].concat(common, [[0, 2], [0, 2], [0, 2], [0, 4], [start, 4]])), name);
        });
        const dirSize = central.reduce(function (n, c) { return n + c.length; }, 0);
        const all = chunks.concat(central, [record([[0x06054b50, 4], [0, 2], [0, 2], [files.length, 2], [files.length, 2], [dirSize, 4], [offset, 4], [0, 2]])]);
        const out = new Uint8Array(all.reduce(function (n, c) { return n + c.length; }, 0));
        let at = 0;
        all.forEach(function (c) { out.set(c, at); at += c.length; });
        return out;
    };
    /* strength of the archive password: the vault heuristic when it is loaded, else length x pool */
    A.strength = function (password) {
        const text = String(password);
        if (XN.vaultLogic) { const s = XN.vaultLogic.strength(text); return { score: s.score, bits: s.bits }; }
        let pool = 0;
        [[/[a-z]/, 26], [/[A-Z]/, 26], [/[0-9]/, 10], [/[^A-Za-z0-9]/, 33]].forEach(function (p) { if (p[0].test(text)) { pool += p[1]; } });
        const bits = text.length * Math.log2(pool || 1);
        return { score: bits < 28 ? 0 : bits < 40 ? 1 : bits < 60 ? 2 : bits < 80 ? 3 : 4, bits: Math.round(bits) };
    };

    /* ---------- The dialog ---------- */
    let live = null;
    XN.bus.on("vault:lock", function () { if (live) { live.close(); } });

    function fakeSha(seed) {
        const rnd = XN.util.rng("archive" + seed);
        let sha = "";
        for (let i = 0; i < 64; i += 1) { sha += Math.floor(rnd() * 16).toString(16); }
        return sha;
    }
    function sizeOf(item, dataFormat) {
        if (typeof item.size === "number") { return item.size; }
        return item.data === undefined ? 0 : A.bytes(item.data, dataFormat).length;
    }
    function download(bytes, name) {
        const url = URL.createObjectURL(new Blob([bytes], { type: A.mime(name) }));
        const a = h("a", { href: url, download: name });
        document.body.appendChild(a);
        a.click();
        a.remove();
        setTimeout(function () { URL.revokeObjectURL(url); }, 1000);
    }

    ui.archiveExport = function (opts) {
        const t = XN.t;
        const fmtSize = XN.util.fmtSize;
        const given = opts.formats || [];
        const kinds = given.filter(function (f) { return typeof f === "object"; });
        const named = given.filter(function (f) { return typeof f === "string"; });
        const containers = opts.containers && opts.containers.length ? opts.containers
            : named.length ? named : A.FORMATS.map(function (f) { return f.id; }).concat(A.PLAIN.id);
        const sensitive = opts.sensitive !== undefined ? !!opts.sensitive : !!XN.state.flags().sensitive;
        const st = { format: containers.indexOf(opts.format) >= 0 ? opts.format : containers[0], level: opts.level === undefined ? 5 : opts.level,
            kind: kinds.filter(function (k) { return k.id === opts.dataFormat; })[0] || kinds[0] || null, result: null };
        const kindId = function () { return st.kind ? st.kind.id : null; };
        let items = [];
        /* the include list of the chosen data format; what was checked or unchecked stays so */
        function loadItems() {
            const before = {};
            items.forEach(function (it) { before[it.id] = it.on; });
            const source = typeof opts.items === "function" ? opts.items(kindId()) : opts.items;
            items = (source || []).map(function (it, i) {
                const id = it.id || "item-" + i;
                return { src: it, id: id, label: it.label, detail: it.detail || "", size: sizeOf(it, kindId()),
                    on: !!it.required || (before[id] !== undefined ? before[id] : it.checked !== false), required: !!it.required, clear: !!it.clear,
                    path: it.path || id + "." + ((st.kind && st.kind.ext) || "txt") };
            });
        }
        loadItems();
        let modal = null;

        /* --- form --- */
        const nameInput = h("input", { type: "text", value: opts.fileName || "export", autocomplete: "off", spellcheck: "false", oninput: refresh });
        const nameHint = h("span.xs.muted.mono.arc-name");
        const containerOptions = containers.map(function (id) {
            const input = h("input", { type: "radio", name: "arc-format", value: id, checked: id === st.format, onchange: function () { st.format = id; refresh(); } });
            return { id: id, input: input, label: h("label.arc-format", input, id === A.PLAIN.id ? h("span", t("arc.plain_file")) : h("span.mono", "." + A.format(id).ext)) };
        });
        const radios = h("div.arc-formats", { role: "radiogroup", "aria-label": t(st.kind ? "arc.container" : "arc.format") }, containerOptions.map(function (o) { return o.label; }));
        const fallback = h("p.xs.muted.arc-fallback", { role: "status" }, t("arc.fallback"));
        const tagsOf = function (k) { return [k.encrypted ? ui.tag(t("arc.encrypted_tag"), "ok") : null, k.warn ? ui.tag(t("arc.clear_item"), "warn") : null, k.real === true ? null : ui.tag(t("arc.simulated"))]; };
        /* a format already chosen by the caller (or the only one) is not asked twice: one read-only line instead of the list */
        const locked = !!st.kind && (st.kind.id === opts.dataFormat || kinds.length === 1);
        const kindRadios = st.kind && !locked ? h("div.arc-kinds", { role: "radiogroup", "aria-label": t("arc.data_format") }, kinds.map(function (k) {
            return h("label.arc-format.arc-kind", h("input", { type: "radio", name: "arc-data", value: k.id, checked: k === st.kind, onchange: function () { st.kind = k; loadItems(); drawList(); refresh(); } }),
                h("span", k.label), tagsOf(k));
        })) : null;
        const kindLine = locked ? h("p.arc-locked", { "data-format": st.kind.id }, h("span.muted", t("arc.locked")), h("b", st.kind.label), tagsOf(st.kind)) : null;
        const kindDetail = h("p.xs.muted.arc-kind-detail", { "aria-live": "polite" });
        const kindWarn = h("div.callout.warn.small.arc-kind-warn", { role: "note" });
        const levelText = h("span.xs.muted");
        const level = h("input", { type: "range", min: 0, max: 9, step: 1, value: st.level, "aria-label": t("arc.level"), oninput: function (ev) { st.level = Number(ev.target.value); refresh(); } });
        const levelField = h("div.field", h("span", t("arc.level")), level, levelText);
        const list = h("ul.arc-items");
        let boxes = [];
        function drawList() {
            XN.clear(list);
            boxes = [];
            items.forEach(function (it) {
                const box = h("input", { type: "checkbox", checked: it.on, disabled: it.required, onchange: function (ev) { it.on = ev.target.checked; refresh(); } });
                boxes.push(box);
                list.appendChild(h("li", h("label.arc-item", box,
                    h("span.arc-item-text", h("span", it.label, it.clear ? ui.tag(t("arc.clear_item"), "warn") : null, it.required ? ui.tag(t("arc.required")) : null), it.detail ? h("span.xs.muted", it.detail) : null),
                    h("span.xs.muted.num.arc-item-size", fmtSize(it.size)))));
            });
        }
        drawList();
        function setAll(on) {
            items.forEach(function (it, i) { if (!it.required) { it.on = on; boxes[i].checked = on; } });
            refresh();
        }
        const total = h("p.small.muted.arc-total", { "aria-live": "polite" });
        const pw = h("input", { type: "password", autocomplete: "new-password", spellcheck: "false", "aria-label": t("arc.password"), oninput: refresh });
        const pw2 = h("input", { type: "password", autocomplete: "new-password", spellcheck: "false", "aria-label": t("arc.password2"), oninput: refresh });
        const show = h("button.btn", { type: "button", "aria-pressed": "false", onclick: function () {
            const reveal = pw.type === "password";
            pw.type = reveal ? "text" : "password";
            pw2.type = pw.type;
            show.setAttribute("aria-pressed", reveal ? "true" : "false");
            show.lastChild.textContent = t(reveal ? "arc.hide" : "arc.show");
        } }, XN.icon("eye"), h("span", t("arc.show")));
        const meterSegs = [0, 1, 2, 3, 4].map(function () { return h("i"); });
        const meterText = h("span.small");
        const meter = h("div.arc-meter", { role: "meter", "aria-label": t("arc.strength"), "aria-valuemin": 0, "aria-valuemax": 4 }, h("div.segs", meterSegs), meterText);
        const repeat = h("label.field", h("span", t("arc.password2")), pw2);
        const notice = h("div.callout.small.arc-notice", { role: "status" });
        const form = h("form.arc", { autocomplete: "off", novalidate: true, onsubmit: function (ev) { ev.preventDefault(); run(); } },
            opts.lead ? h("p.small.muted", opts.lead) : null,
            st.kind ? h("div.field.arc-data", kindRadios ? h("span", t("arc.data_format")) : null, kindRadios, kindLine, kindDetail, kindWarn) : null,
            h("label.field", h("span", t("arc.file_name")), nameInput, nameHint),
            h("div.arc-row", h("div.field", h("span", t(st.kind ? "arc.container" : "arc.format")), radios, fallback), levelField),
            h("fieldset.arc-include", h("legend", t("arc.include")),
                h("div.cluster", ui.action({ label: t("arc.all"), sm: true, ghost: true, onClick: function () { setAll(true); } }), ui.action({ label: t("arc.none"), sm: true, ghost: true, onClick: function () { setAll(false); } })),
                list, total),
            h("div.arc-row", h("label.field", h("span", t("arc.password")), h("div.arc-pw", pw, show), h("span.xs.muted", t("arc.optional"))), repeat),
            meter, notice, h("button", { type: "submit", hidden: true, tabindex: "-1" }));
        const body = h("div", form);
        const foot = h("div.modal-foot");

        function selected() { return items.filter(function (it) { return it.on; }); }
        /* a plain file holds one item: several checked items are packed in a zip */
        function container() { return st.format === A.PLAIN.id && selected().length > 1 ? "zip" : st.format; }
        function outName() {
            const first = selected()[0] || items[0];
            return A.outName(nameInput.value, container(), !!pw.value, first ? A.extOf(first.path) : "");
        }
        function problem() {
            const sel = selected();
            if (!sel.length) { return "arc.nothing"; }
            if (pw.value && pw.value !== pw2.value) { return "arc.mismatch"; }
            if (!pw.value && sensitive && sel.some(function (it) { return it.clear; })) { return "arc.need_password"; }
            return null;
        }
        /* what the POC can write for real: a zip, or a plain file of a real data format, both without password */
        function writable() {
            if (pw.value) { return false; }
            const sel = selected();
            if (container() === "zip") { return true; }
            return container() === A.PLAIN.id && sel.length === 1 && sel[0].src.data !== undefined && (!st.kind || st.kind.real === true);
        }
        let exportButton = null;
        function refresh() {
            const sel = selected();
            const size = sel.reduce(function (n, it) { return n + it.size; }, 0);
            const encrypted = !!pw.value;
            const where = container();
            const plain = where === A.PLAIN.id;
            if (st.kind) {
                kindDetail.textContent = st.kind.detail || "";
                kindDetail.hidden = !st.kind.detail;
                kindWarn.textContent = st.kind.warn || "";
                kindWarn.hidden = !st.kind.warn;
            }
            /* a plain file is not offered while it would do nothing (several items checked) */
            containerOptions.forEach(function (o) {
                o.label.hidden = o.id === A.PLAIN.id && sel.length > 1;
                o.input.checked = o.id === where;
            });
            fallback.hidden = where === st.format;
            levelField.hidden = plain;
            nameHint.textContent = outName();
            levelText.textContent = st.level + " · " + t("arc.level." + A.levelName(st.level));
            total.textContent = t(plain ? "arc.total_file" : "arc.total", { n: sel.length, size: fmtSize(size), out: fmtSize(A.estimate(size, sel.length, where, st.level)) });
            repeat.hidden = !encrypted;
            meter.hidden = !encrypted;
            const strength = A.strength(pw.value);
            meter.setAttribute("data-score", String(strength.score));
            meter.setAttribute("aria-valuenow", String(strength.score));
            meterSegs.forEach(function (seg, i) { seg.className = i <= strength.score ? "on" : ""; });
            meterText.textContent = t("arc.strength." + strength.score);
            const bad = problem();
            const weak = encrypted && strength.score <= 1;
            const own = !encrypted && !!(st.kind && st.kind.encrypted) && !sel.some(function (it) { return it.clear; });
            notice.className = "callout small arc-notice" + (bad || weak || (!encrypted && !own) ? " warn" : " ok");
            notice.textContent = bad ? t(bad) : encrypted ? t("arc.aes") + (weak ? " " + t("arc.weak") : "") : t(own ? "arc.warn_own" : plain ? "arc.warn_plain_file" : "arc.warn_plain");
            if (exportButton) { exportButton.disabled = !!bad; }
        }

        function compose() {
            const sel = selected();
            const size = sel.reduce(function (n, it) { return n + it.size; }, 0);
            const encrypted = !!pw.value;
            const where = container();
            const used = where === A.PLAIN.id ? 0 : st.level;
            const name = outName();
            return { name: name, fileName: nameInput.value, dataFormat: kindId(), container: where, format: where, fallback: where !== st.format, level: used,
                encrypted: encrypted, cipher: encrypted ? "AES-256" : null, readable: !encrypted && sel.some(function (it) { return it.clear; }),
                items: sel.map(function (it) { return { id: it.id, label: it.label, path: it.path, size: it.size }; }), count: sel.length, size: size,
                outSize: A.estimate(size, sel.length, where, used), sha256: fakeSha(name + sel.length + size + used + kindId()), date: XN.util.today(),
                downloadable: writable() };
        }
        function wipe() {
            pw.value = "";
            pw2.value = "";
        }
        /* the first control of the form, so that a long dialog opens at its top */
        function focusStart() {
            const kind = kindRadios ? Array.prototype.filter.call(kindRadios.querySelectorAll("input"), function (r) { return r.checked; })[0] : null;
            (kind || nameInput).focus();
        }
        function drawForm() {
            st.result = null;
            XN.clear(body);
            body.appendChild(form);
            XN.clear(foot);
            exportButton = ui.action({ label: t("arc.export"), icon: "archive", primary: true, onClick: run });
            foot.appendChild(ui.action({ label: t("ui.cancel"), onClick: function () { modal.close(); } }));
            foot.appendChild(exportButton);
            refresh();
        }
        function content(it) { return A.bytes(it.src.data !== undefined ? it.src.data : "xnote POC demo content: " + it.label + "\n", kindId()); }
        function drawResult(r) {
            XN.clear(body);
            XN.clear(foot);
            const real = r.downloadable;
            const plain = r.container === A.PLAIN.id;
            const rows = [{ k: t("arc.res.file"), v: r.name, mono: true, copy: true }];
            if (st.kind) { rows.push({ k: t("arc.data_format"), v: st.kind.label }); }
            rows.push({ k: t(st.kind ? "arc.container" : "arc.res.format"), v: plain ? t("arc.plain_file") : "." + A.format(r.container).ext, mono: !plain });
            if (!plain) { rows.push({ k: t("arc.res.level"), v: r.level + " · " + t("arc.level." + A.levelName(r.level)) }); }
            rows.push({ k: t("arc.res.encryption"), v: r.encrypted ? r.cipher : t("arc.res.plain"), tone: r.encrypted ? null : "warn-text" },
                { k: t("arc.res.items"), v: r.count + " · " + r.items.map(function (i) { return i.label; }).join(", ") },
                { k: t("arc.res.size"), v: plain ? fmtSize(r.size) : t("arc.size_pair", { size: fmtSize(r.size), out: fmtSize(r.outSize) }) },
                { k: t("arc.res.sha"), v: r.sha256, mono: true, copy: true });
            body.appendChild(h("div.stack-l.arc-result", { role: "status" },
                h("div.callout.ok", XN.icon("check"), " ", h("b", t(plain ? (real ? "arc.done_file_real" : "arc.done_file") : (real ? "arc.done_real" : "arc.done")))),
                ui.props(rows),
                r.fallback ? h("p.small.muted", t("arc.fallback")) : null,
                real && !plain && st.kind && st.kind.real !== true ? h("p.small.muted", t("arc.sim_inside", { format: st.kind.label })) : null,
                h("p.small.muted", t(real ? (plain ? "arc.download_note_file" : "arc.download_note") : "arc.sim_note"))));
            const done = ui.action({ label: t("ui.close"), primary: !real, onClick: function () { modal.close(); } });
            const get = real ? ui.action({ label: t("arc.download", { ext: plain ? A.extOf(r.name) : "zip" }), icon: "download", primary: true, onClick: function () {
                if (plain) { download(content(selected()[0]), r.name); return; }
                download(A.zip(selected().map(function (it) { return { path: it.path, data: content(it) }; })), r.name);
            } }) : null;
            foot.appendChild(ui.action({ label: t("arc.back"), icon: "left", ghost: true, onClick: function () { drawForm(); focusStart(); } }));
            foot.appendChild(done);
            if (get) { foot.appendChild(get); }
            if (modal.body) { modal.body.scrollTop = 0; }
            (get || done).focus();
        }
        function run() {
            if (problem()) { refresh(); return; }
            const r = compose();
            function proceed() {
                st.result = r;
                wipe();
                drawResult(r);
                if (opts.onDone) { opts.onDone(r); }
            }
            if (opts.confirm) { opts.confirm(r, proceed); } else { proceed(); }
        }

        if (live) { live.close(); }
        modal = ui.modal({ title: opts.title || t("arc.title"), width: 640, body: body, onClose: function () { wipe(); if (live === api) { live = null; } if (opts.onClose) { opts.onClose(); } } });
        modal.el.appendChild(foot);
        const api = { el: modal.el, close: modal.close, result: function () { return st.result; } };
        live = api;
        drawForm();
        focusStart();
        return api;
    };
})();
