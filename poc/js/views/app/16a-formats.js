/* xnote POC - application screens: what Import / export writes and reads, per kind of content (whole base, Vault, Notebook,
   Profiler, settings): the data formats, the items of the export dialog and the detection of an imported file. The vault and the
   profiler builders are reused (XN.vaultLogic, XN.profiler.lib); the data is the demo's and never holds a secret. */
(function () {
    "use strict";

    const XN = window.XN;
    const app = XN.app;
    const UNITS = { B: 1, KB: 1024, MB: 1048576, GB: 1073741824 };
    const PREFS = ["author.default", "content.defaultLang", "content.langs", "content.fallback", "theme", "lang"];
    /* [id, extension, flag]: "real" = the POC writes a true file of it, "enc" = the format encrypts by itself */
    const OWN = {
        base: [["xnote", "xnote", ""], ["json", "json", "real"], ["backup", "xnbak", "enc"]],
        notebook: [["markdown", "md", "real"], ["html", "html", "real"], ["pdf", "pdf", ""], ["json", "json", "real"], ["obsidian", "md", ""]],
        profiler: [["json", "json", "real"], ["csv", "csv", "real"], ["pdf", "pdf", ""], ["graphml", "graphml", ""], ["gexf", "gexf", ""], ["markdown", "md", "real"], ["compact", "txt", "real"]],
        settings: [["json", "json", "real"]],
    };
    /* the content kinds; mode = the content comes from one base of that mode */
    app.CONTENT_KINDS = [{ id: "base", icon: "database" }, { id: "vault", mode: "vault", icon: "key" }, { id: "notebook", mode: "notebook", icon: "book" },
        { id: "profiler", mode: "profiler", icon: "user" }, { id: "settings", icon: "settings" }];
    app.contentKind = function (id) { return XN.util.byId(app.CONTENT_KINDS, id) || app.CONTENT_KINDS[0]; };
    /* the bases a kind can be taken from */
    app.contentBases = function (inst, kind) {
        const mode = app.contentKind(kind).mode;
        return app.listedBases(inst).filter(function (b) { return !mode || b.mode === mode; });
    };

    /* the data formats of a kind, as the shared dialog takes them */
    app.dataFormats = function (kind) {
        const t = XN.t;
        const logic = XN.vaultLogic;
        if (kind === "vault") {
            return logic.EXPORT_FORMATS.map(function (f) {
                return { id: f.id, ext: f.ext, label: t("vault.fmt." + f.id), detail: t("vault.exp.desc_" + f.id) + (f.real ? " " + t("vault.exp.no_secret") : ""),
                    real: f.real, encrypted: !f.clear, warn: f.clear ? t("vault.exp.warn_clear") : null };
            });
        }
        return OWN[app.contentKind(kind).id].map(function (f) {
            const key = kind + "_" + f[0];
            return { id: f[0], ext: f[1], label: t("app.tx.fmt." + key), detail: t("app.tx.fmtd." + key), real: f[2] === "real", encrypted: f[2] === "enc",
                warn: f[2] === "enc" || kind === "settings" ? null : t("app.tx.warn_clear") };
        });
    };
    function formatOf(kind, id) {
        const list = app.dataFormats(kind);
        return XN.util.byId(list, id) || list[0];
    }

    /* ---------- Text builders ---------- */
    function json(value) { return JSON.stringify(value, null, 2) + "\n"; }
    function pick(value) { return XN.i18n.pick(value); }
    function csv(rows) { return rows.map(XN.vaultLogic.csvLine).join(""); }
    function escape(text) { return String(text).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;"); }
    function placeholder(label, format) { return "xnote POC demo export (" + format + "): " + label + ".\n"; }

    function prefs() {
        const out = {};
        PREFS.forEach(function (k) { out[k] = XN.state.get(k); });
        return out;
    }

    /* the Notebook, one section per kind of record */
    const SECTIONS = ["pages", "journal", "tasks", "bookmarks", "snippets", "tables"];
    function tableMarkdown(table) {
        const cell = function (v) { return String(Array.isArray(v) ? v.join(", ") : v === undefined || v === null ? "" : pick(v)).replace(/\|/g, "\\|").replace(/\n/g, " "); };
        const line = function (cells) { return "| " + cells.join(" | ") + " |"; };
        return ["## " + pick(table.name), "", line(table.columns.map(function (c) { return cell(c.name); })), line(table.columns.map(function () { return "---"; }))]
            .concat(table.rows.map(function (r) { return line(table.columns.map(function (c) { return cell(r.cells[c.id]); })); })).join("\n");
    }
    const MARKDOWN = {
        pages: function (list) { return list.map(function (p) { return String(pick(p.body)).trim(); }).join("\n\n---\n\n"); },
        journal: function (list) { return "# Journal\n\n" + list.map(function (e) { return "## " + e.date + "\n\n" + pick(e.body); }).join("\n\n"); },
        tasks: function (list) { return "# Tasks\n\n" + list.map(function (k) { return "- [" + (k.done ? "x" : " ") + "] " + pick(k.title) + (k.due ? " (" + k.due + ")" : ""); }).join("\n"); },
        bookmarks: function (list) { return "# Bookmarks\n\n" + list.map(function (b) { return "- [" + pick(b.title) + "](" + b.url + ")"; }).join("\n"); },
        snippets: function (list) { return "# Snippets\n\n" + list.map(function (s) { return "## " + pick(s.title) + "\n\n```" + s.lang + "\n" + s.code + "\n```"; }).join("\n\n"); },
        tables: function (list) { return list.map(tableMarkdown).join("\n\n"); },
    };
    /* headings, lists, code blocks and paragraphs: enough for a readable page */
    app.simpleHtml = function (title, markdown) {
        const out = [];
        let code = false;
        let list = false;
        const close = function () { if (list) { out.push("</ul>"); list = false; } };
        String(markdown).split("\n").forEach(function (line) {
            if (/^```/.test(line)) { close(); out.push(code ? "</code></pre>" : "<pre><code>"); code = !code; return; }
            if (code) { out.push(escape(line)); return; }
            const head = /^(#{1,6})\s+(.*)$/.exec(line);
            const item = /^\s*[-*]\s+(.*)$/.exec(line);
            if (item) { if (!list) { out.push("<ul>"); list = true; } out.push("<li>" + escape(item[1]) + "</li>"); return; }
            close();
            if (head) { out.push("<h" + head[1].length + ">" + escape(head[2]) + "</h" + head[1].length + ">"); } else if (line.trim()) { out.push("<p>" + escape(line) + "</p>"); }
        });
        close();
        if (code) { out.push("</code></pre>"); }
        return "<!doctype html>\n<html lang=\"" + XN.i18n.lang + "\">\n<head><meta charset=\"utf-8\"><title>" + escape(title) + "</title></head>\n<body>\n" + out.join("\n") + "\n</body>\n</html>\n";
    };
    function notebookText(section, format) {
        const list = XN.data.get("notebook")[section];
        if (format === "json") {
            const out = {};
            out[section] = list;
            return json(out);
        }
        const text = MARKDOWN[section](list) + "\n";
        return format === "html" ? app.simpleHtml(XN.t("app.tx.nb." + section), text) : text;
    }

    /* the graph of a case: nodes = entities, edges = relations */
    app.graphText = function (data, format) {
        const gexf = format === "gexf";
        const nodes = data.entities.map(function (e) {
            return gexf ? "      <node id=\"" + escape(e.id) + "\" label=\"" + escape(e.name) + "\"/>"
                : "    <node id=\"" + escape(e.id) + "\"><data key=\"label\">" + escape(e.name) + "</data></node>";
        });
        const edges = data.relations.map(function (r, i) {
            const ends = " id=\"e" + i + "\" source=\"" + escape(r.from) + "\" target=\"" + escape(r.to) + "\"";
            return gexf ? "      <edge" + ends + " label=\"" + escape(r.type) + "\"/>" : "    <edge" + ends + "><data key=\"type\">" + escape(r.type) + "</data></edge>";
        });
        const head = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>";
        if (gexf) { return [head, "<gexf version=\"1.3\">", "  <graph defaultedgetype=\"directed\">", "    <nodes>"].concat(nodes, ["    </nodes>", "    <edges>"], edges, ["    </edges>", "  </graph>", "</gexf>"]).join("\n") + "\n"; }
        return [head, "<graphml>", "  <key id=\"label\" for=\"node\" attr.name=\"label\" attr.type=\"string\"/>", "  <key id=\"type\" for=\"edge\" attr.name=\"type\" attr.type=\"string\"/>", "  <graph edgedefault=\"directed\">"]
            .concat(nodes, edges, ["  </graph>", "</graphml>"]).join("\n") + "\n";
    };
    /* the case under the label of the chosen base, never another name */
    function caseData(label) { return Object.assign({}, XN.data.get("profiler"), { base: { name: label } }); }
    const CASE_CSV = {
        entities: function (d) { return csv([["id", "type", "name", "aliases", "tags", "summary"]].concat(d.entities.map(function (e) { return [e.id, e.type, e.name, e.aliases.join("; "), e.tags.join("; "), pick(e.summary)]; }))); },
        relations: function (d) { return csv([["from", "relation", "to", "since", "until", "source"]].concat(d.relations.map(function (r) { return [r.from, r.type, r.to, r.since, r.until || "", r.source]; }))); },
        events: function (d) { return csv([["date", "kind", "title", "entities", "source"]].concat(d.timeline.map(function (e) { return [e.date, e.kind, pick(e.title), e.entities.join("; "), e.source]; }))); },
        sources: function (d) { return csv([["id", "reliability", "date", "title", "url", "sha256"]].concat(d.sources.map(function (s) { return [s.id, s.reliability, s.date, pick(s.title), s.url || "", s.sha256 || ""]; }))); },
    };
    function profilerText(format, label) {
        const data = caseData(label);
        const options = { scope: "case", lang: XN.i18n.lang, today: XN.util.today(), sources: true, t: XN.t };
        if (format === "json") { return json({ name: label, entities: data.entities, relations: data.relations, timeline: data.timeline, sources: data.sources }); }
        if (format === "graphml" || format === "gexf") { return app.graphText(data, format); }
        if (format === "compact") { return XN.profiler.lib.exportCompact(data, options); }
        return XN.profiler.lib.exportMarkdown(data, options); /* markdown, and the text a PDF report would hold */
    }

    /* the readable fields of the vault entries: no secret, no hidden note */
    function vaultRows(data) {
        return data.entries.map(function (e) {
            const folder = XN.util.byId(data.folders, e.folder);
            return { title: e.title, type: e.type, folder: folder ? pick(folder.name) : "", url: e.url || "", user: e.user || "", note: e.noteHidden ? "" : XN.vault.noteText(e), favorite: !!e.favorite };
        });
    }

    /* ---------- Items of the export dialog ---------- */
    app.bytesOf = function (size) {
        const m = /^([\d.]+)\s*([KMG]?B)$/.exec(String(size));
        return m ? Math.round(Number(m[1]) * UNITS[m[2]]) : 0;
    };
    function settingsItem(required, checked) {
        return { id: "settings", label: XN.t("app.tx.item.settings"), detail: XN.t("app.tx.item.settings_d"), required: required, checked: checked, clear: true,
            path: "settings/preferences.json", data: function () { return json(prefs()); } };
    }
    /* the JSON of a base: what the POC knows about it, and the demo content when it is readable */
    function baseJson(base, label) {
        if (app.isEncrypted(base)) { return json({ format: "xnote-base", name: label, sealed: true }); }
        return json({ format: "xnote-base", name: label, mode: base.mode, content: base.mode === "notebook" ? XN.data.get("notebook") : null });
    }
    /* whole base: one item per listed base. A locked base is only ever named by its listing label and stays sealed.
       only: the one base asked for (nothing else is ticked, so it can leave as a plain file) */
    app.exportItems = function (inst, only, formatId) {
        const t = XN.t;
        const format = formatOf("base", formatId);
        const labels = app.baseLabels(inst.bases);
        const bases = app.listedBases(inst);
        const open = bases.filter(function (b) { return !app.isEncrypted(b) && (!only || b.id === only); });
        const total = open.reduce(function (n, b) { return n + app.bytesOf(b.size); }, 0);
        const items = bases.map(function (b) {
            const sealed = app.isEncrypted(b);
            const item = { id: "base:" + b.id, label: t("app.tx.item.base", { name: labels[b.id] }), detail: sealed ? t("app.tx.item.sealed") : app.modeName(b.mode) + " · " + app.basePath(b, inst),
                checked: !only || b.id === only, clear: !sealed && !format.encrypted, path: "bases/" + b.folder + "/data." + (sealed && !format.encrypted ? "enc" : format.ext),
                data: format.id === "json" ? function () { return baseJson(b, labels[b.id]); } : placeholder(labels[b.id], format.label) };
            if (!format.real) { item.size = app.bytesOf(b.size); }
            return item;
        });
        if (open.length) {
            const kept = !format.encrypted;
            items.push({ id: "attachments", label: t("app.tx.item.attachments"), detail: t("app.tx.item.attachments_d"), size: Math.round(total * 0.4), checked: !only, clear: kept,
                path: "attachments/index." + (kept ? "txt" : format.ext) });
            items.push({ id: "history", label: t("app.tx.item.history"), detail: t("app.tx.item.history_d"), size: Math.round(total * 0.15), checked: false, clear: kept,
                path: "history/index." + (kept ? "txt" : format.ext) });
        }
        items.push(settingsItem(false, !only));
        return items;
    };
    /* the items of one data format of the other kinds: the first one makes a plain file on its own, the others start unticked */
    app.contentItems = function (kind, base, formatId, label) {
        const t = XN.t;
        const format = formatOf(kind, formatId);
        if (kind === "settings") { return [settingsItem(true, true)]; }
        const clear = !format.encrypted;
        const item = function (id, name, detail, path, data, first) {
            const out = { id: id, label: name, detail: detail, required: !!first, checked: !!first, clear: clear, path: path, data: data };
            if (!format.real) { out.size = 24576; } /* a made-up size for what the POC does not write */
            return out;
        };
        if (kind === "vault") {
            const data = XN.data.get("vault");
            const files = data.entries.reduce(function (all, e) { return all.concat((e.attachments || []).map(function (f) { return { entry: e.title, name: f.name, size: f.size }; })); }, []);
            const items = [item("data", t("vault.exp.item_data", { format: format.label }), t("vault.exp.item_entries", { n: data.entries.length }), "vault." + format.ext,
                function () { return XN.vaultLogic.exportText(format.id, vaultRows(data)) || placeholder(label, format.label); }, true)];
            if (files.length) {
                items.push({ id: "attachments", label: t("vault.att.title"), detail: t("vault.exp.item_files", { n: files.length }), size: files.reduce(function (n, f) { return n + f.size; }, 0),
                    checked: false, clear: true, path: "attachments/index.txt", data: files.map(function (f) { return f.entry + ": " + f.name + "\n"; }).join("") });
            }
            return items;
        }
        if (kind === "notebook") {
            const written = format.id === "html" || format.id === "json" ? format.id : "markdown";
            return SECTIONS.map(function (section, i) {
                return item(section, t("app.tx.nb." + section), t("app.tx.records", { n: XN.data.get("notebook")[section].length }), section + "." + format.ext,
                    function () { return notebookText(section, written); }, i === 0);
            });
        }
        if (format.id === "csv") {
            const data = XN.data.get("profiler");
            return Object.keys(CASE_CSV).map(function (part, i) {
                return item(part, t("app.tx.case." + part), t("app.tx.records", { n: data[part === "events" ? "timeline" : part].length }), part + ".csv", function () { return CASE_CSV[part](data); }, i === 0);
            });
        }
        return [item("case", t("app.tx.case.whole"), t("app.tx.records", { n: XN.data.get("profiler").entities.length }), "case." + format.ext, function () { return profilerText(format.id, label); }, true)];
    };

    /* ---------- Import: which data format a file name says ---------- */
    const ARCHIVE_RE = /\.(zip|7z|tar|tgz|tzst|tar\.gz|tar\.zst|tar\.xz|tar\.bz2)(\.enc)?$/;
    const BY_EXT = { kdbx: "vault/kdbx", "1pux": "vault/1pux", xnbak: "base/backup", xnote: "base/xnote", graphml: "profiler/graphml", gexf: "profiler/gexf",
        md: "notebook/markdown", html: "notebook/html", htm: "notebook/html", pdf: "profiler/pdf", csv: "vault/csv", json: "base/json", txt: "profiler/compact" };
    /* [words of the name, extensions, format]: what a name tells beyond its extension */
    const HINTS = [[/bitwarden.*enc/, "json", "vault/bitwarden-enc"], [/bitwarden/, "json", "vault/bitwarden-json"], [/proton/, "json", "vault/proton"], [/setting|preference/, "json", "settings/json"],
        [/note|journal|page/, "json", "notebook/json"], [/note|journal|page/, "pdf", "notebook/pdf"], [/case|profil|entit|relation/, "json", "profiler/json"], [/case|profil|entit|relation/, "csv", "profiler/csv"],
        [/vault|keepass/, "xnote", "vault/xnote"]];
    /* "kind/format" of a plain data file, null for an archive or an unknown extension */
    app.detectData = function (name) {
        const low = String(name || "").toLowerCase();
        const ext = low.slice(low.lastIndexOf(".") + 1);
        if (ARCHIVE_RE.test(low) || !Object.prototype.hasOwnProperty.call(BY_EXT, ext)) { return null; }
        const hint = HINTS.filter(function (x) { return x[1] === ext && x[0].test(low); })[0];
        return hint ? hint[2] : BY_EXT[ext];
    };
    /* what an archive most likely holds, from its name */
    app.archiveHolds = function (name) {
        const low = String(name || "").toLowerCase();
        if (/bitwarden|keepass|vault/.test(low)) { return /bitwarden/.test(low) ? "vault/bitwarden-json" : "vault/kdbx"; }
        if (/obsidian/.test(low)) { return "notebook/obsidian"; }
        if (/case|profil/.test(low)) { return "profiler/json"; }
        return "base/xnote";
    };
    /* every data format an import reads: [{value: "kind/format", kind, label, encrypted}] */
    app.importFormats = function () {
        return app.CONTENT_KINDS.reduce(function (all, k) {
            return all.concat(app.dataFormats(k.id).map(function (f) {
                return { value: k.id + "/" + f.id, kind: k.id, label: XN.t("app.tx.kind." + k.id) + " · " + f.label, encrypted: !!f.encrypted };
            }));
        }, []);
    };
})();
