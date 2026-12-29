/* xnote POC - small safe Markdown renderer (no raw HTML allowed: everything is escaped).
   XN.md.render(src, opts) -> HTML string;  XN.md.mount(node, src, opts) renders + wires links / media / external clicks.
   Supported: # headings (fences: ``` or ~~~), paragraphs, **bold** *italic* ~~strike~~ `code`, [text](url), [[Wiki link]] / [[Target|label]],
   ![alt](media:id), #tags, <https://...> and <name@example.org> autolinks, lists (nested, ordered, - [ ] tasks),
   > quotes and > [!note|warn|ok] callouts, ``` fences (highlighted), pipe tables (:--- alignment, \| escapes),
   [^id] footnotes, ---.
   opts: { resolveLink(target) -> {href, exists, label?} , headings: [] (collects {level, text, id}), idPrefix } */
(function () {
    "use strict";

    const XN = window.XN;
    const esc = XN.util.esc;
    /* a code span longer than this and without any space is a token (hash, path, key): it may break anywhere */
    const LONG_CODE = 28;
    const AUTOLINK_RE = /<((?:https?|ftp):\/\/[^\s<>]+|mailto:[^\s<>]+|[\w.+-]+@[\w-]+(?:\.[\w-]+)+)>/g;
    const BAD_SCHEME_RE = /^\s*(?:javascript|data|vbscript|file):/i;

    function codeSpan(code) {
        return "<code" + (code.length > LONG_CODE && !/\s/.test(code) ? " class='long'" : "") + ">" + esc(code) + "</code>";
    }

    function inline(text, opts) {
        const stash = [];
        function keep(html) { stash.push(html); return "\u0002" + (stash.length - 1) + "\u0002"; }
        let s = text.replace(/`([^`]+)`/g, function (all, code) { return keep(codeSpan(code)); });
        s = s.replace(AUTOLINK_RE, function (all, target) {
            const mail = !/^[a-z]+:/i.test(target);
            return keep("<a class='autolink' href='" + esc(mail ? "mailto:" + target : target) + "' data-ext='1' rel='noopener noreferrer'>" + esc(target) + "</a>");
        });
        s = esc(s);
        s = s.replace(/!\[([^\]]*)\]\(media:([\w-]+)\)/g, function (all, alt, id) {
            return keep("<figure class='md-media' data-media='" + id + "'><figcaption class='muted xs'>" + alt + "</figcaption></figure>");
        });
        s = s.replace(/\[\[([^\]|]+)(?:\|([^\]]+))?\]\]/g, function (all, target, label) {
            const res = opts && opts.resolveLink ? opts.resolveLink(target.trim()) : { href: "#", exists: true };
            const shown = label || (res && res.label) || target;
            return keep("<a class='wiki" + (res && res.exists ? "" : " missing") + "' href='" + esc(res ? res.href : "#") + "' data-target='" + esc(target.trim()) + "'>" + shown + "</a>");
        });
        s = s.replace(/\[\^([\w-]+)\]/g, function (all, id) {
            const notes = opts && opts.notes;
            if (!notes || notes.defs[id] === undefined) { return all; }
            let at = notes.order.indexOf(id);
            if (at < 0) { at = notes.order.push(id) - 1; }
            return keep("<sup class='fn-ref'><a href='#" + notes.prefix + "fn-" + id + "' data-fn='" + notes.prefix + "fn-" + id + "'>" + (at + 1) + "</a></sup>");
        });
        s = s.replace(/\[([^\]]+)\]\(([^)\s]+)\)/g, function (all, label, url) {
            if (BAD_SCHEME_RE.test(url)) { return label; }
            const ext = /^[a-z]+:\/\//i.test(url);
            return keep("<a href='" + url + "'" + (ext ? " data-ext='1' rel='noopener noreferrer'" : "") + ">" + label + "</a>");
        });
        s = s.replace(/\*\*([^*]+)\*\*|__([^_]+)__/g, function (all, a, b) { return "<strong>" + (a || b) + "</strong>"; });
        s = s.replace(/(^|[^*\w])\*([^*\s][^*]*)\*(?!\*)/g, "$1<em>$2</em>");
        s = s.replace(/(^|[^\w])_([^_\s][^_]*)_(?!\w)/g, "$1<em>$2</em>");
        s = s.replace(/~~([^~]+)~~/g, "<del>$1</del>");
        s = s.replace(/(^|\s)#([A-Za-zÀ-ſ][\w-]*)/g, function (all, pre, tag) { return pre + "<span class='tag'>#" + tag + "</span>"; });
        return s.replace(/\u0002(\d+)\u0002/g, function (all, n) { return stash[Number(n)]; });
    }

    function isTableSep(line) { return /^\s*\|?\s*:?-{2,}:?\s*(\|\s*:?-{2,}:?\s*)*\|?\s*$/.test(line); }
    /* cells of a table row: a "|" escaped by "\" or inside a `code span` does not split */
    function cells(line) {
        const src = line.trim().replace(/^\|/, "").replace(/(^|[^\\])\|$/, "$1");
        const out = [""];
        let code = false;
        for (let i = 0; i < src.length; i += 1) {
            const c = src[i];
            if (c === "\\" && src[i + 1] === "|") { out[out.length - 1] += "|"; i += 1; continue; }
            if (c === "`") { code = !code; }
            if (c === "|" && !code) { out.push(""); } else { out[out.length - 1] += c; }
        }
        return out.map(function (c) { return c.trim(); });
    }
    function alignOf(sep) {
        const left = sep.charAt(0) === ":";
        const right = sep.charAt(sep.length - 1) === ":";
        return left && right ? "center" : right ? "right" : left ? "left" : "";
    }
    function tableCell(tag, text, align, opts) {
        /* the alignment is a class (md-left, md-center, md-right): an inline style attribute is refused by the CSP */
        const classes = (tag === "td" && /^`[^`]+`$/.test(text) ? ["mono"] : []).concat(align ? ["md-" + align] : []);
        const cls = classes.length ? " class='" + classes.join(" ") + "'" : "";
        return "<" + tag + (tag === "th" ? " scope='col'" : "") + cls + ">" + inline(text, opts) + "</" + tag + ">";
    }
    const LIST_RE = /^(\s*)([-*+]|\d+[.)])\s+(.*)$/;

    function renderList(lines, start, opts) {
        const first = LIST_RE.exec(lines[start]);
        const baseIndent = first[1].length;
        const ordered = /\d/.test(first[2]);
        let i = start;
        let html = ordered ? "<ol>" : "<ul>";
        while (i < lines.length) {
            const m = LIST_RE.exec(lines[i]);
            if (!m) {
                /* an indented line continues the item above it */
                const more = /^(\s+)(\S.*)$/.exec(lines[i]);
                if (!more || more[1].length <= baseIndent || /^(?:```|~~~|>|#|\|)/.test(more[2])) { break; }
                const rest = " " + inline(more[2], opts);
                html = html.replace(/<\/li>$/, function () { return rest + "</li>"; });
                i += 1;
                continue;
            }
            if (m[1].length < baseIndent) { break; }
            if (m[1].length > baseIndent) {
                const sub = renderList(lines, i, opts);
                html = html.replace(/<\/li>$/, function () { return sub.html + "</li>"; });
                i = sub.next;
                continue;
            }
            const task = /^\[([ xX])\]\s+(.*)$/.exec(m[3]);
            if (task) {
                html += "<li class='task'><input type='checkbox' disabled" + (task[1] !== " " ? " checked" : "") + " aria-label='" + esc(task[2]) + "'> " + inline(task[2], opts) + "</li>";
            } else {
                html += "<li>" + inline(m[3], opts) + "</li>";
            }
            i += 1;
        }
        return { html: html + (ordered ? "</ol>" : "</ul>"), next: i };
    }

    /* takes the "[^id]: text" definitions out of the source (never inside a fence); indented lines continue a note */
    function splitNotes(lines) {
        const body = [];
        const defs = {};
        let fence = false;
        let last = "";
        lines.forEach(function (line) {
            if (/^(?:```|~~~)/.test(line)) { fence = !fence; }
            const m = fence ? null : /^\[\^([\w-]+)\]:\s*(.*)$/.exec(line);
            if (m) { defs[m[1]] = m[2]; last = m[1]; return; }
            if (last && !fence && /^\s{2,}\S/.test(line)) { defs[last] += " " + line.trim(); return; }
            last = "";
            body.push(line);
        });
        return { body: body, defs: defs };
    }
    function footnotes(notes, opts) {
        if (!notes.order.length) { return ""; }
        let out = "<section class='footnotes'><ol>";
        for (let i = 0; i < notes.order.length; i += 1) {
            const id = notes.order[i];
            out += "<li id='" + notes.prefix + "fn-" + id + "' tabindex='-1'>" + inline(notes.defs[id], opts) + "</li>";
        }
        return out + "</ol></section>";
    }

    function render(src, opts) {
        opts = Object.assign({}, opts);
        const split = splitNotes(String(src).replace(/\r/g, "").split("\n"));
        opts.notes = { defs: split.defs, order: [], prefix: opts.idPrefix || "h-" };
        const out = renderBlocks(split.body, opts);
        return out + footnotes(opts.notes, opts);
    }

    function renderBlocks(lines, opts) {
        const prefix = opts.idPrefix || "h-";
        let out = "";
        let i = 0;
        while (i < lines.length) {
            const line = lines[i];
            let m;
            if (/^\s*$/.test(line)) { i += 1; continue; }
            if ((m = /^(?:```|~~~)\s*([\w+-]*)\s*$/.exec(line))) {
                const buf = [];
                i += 1;
                while (i < lines.length && !/^(?:```|~~~)\s*$/.test(lines[i])) { buf.push(lines[i]); i += 1; }
                i += 1;
                out += "<div class='md-code'>" + (m[1] ? "<span class='lang'>" + esc(m[1]) + "</span>" : "") + "<pre><code>" + XN.hl.highlight(buf.join("\n"), m[1]) + "</code></pre></div>";
                continue;
            }
            if ((m = /^(#{1,6})\s+(.*?)\s*#*$/.exec(line))) {
                const level = m[1].length;
                const id = prefix + XN.util.slug(m[2]);
                if (opts.headings) { opts.headings.push({ level: level, text: m[2].replace(/[*_`]/g, ""), id: id }); }
                out += "<h" + level + " id='" + id + "'>" + inline(m[2], opts) + "</h" + level + ">";
                i += 1;
                continue;
            }
            if (/^\s*([-*_])\s*\1\s*\1[\s\1]*$/.test(line)) { out += "<hr>"; i += 1; continue; }
            if (/^\s*>/.test(line)) {
                const buf = [];
                while (i < lines.length && /^\s*>/.test(lines[i])) { buf.push(lines[i].replace(/^\s*>\s?/, "")); i += 1; }
                const call = /^\[!(note|warn|ok)\]\s*(.*)$/i.exec(buf[0]);
                if (call) {
                    const kind = call[1].toLowerCase();
                    buf[0] = call[2];
                    out += "<div class='callout" + (kind === "note" ? "" : " " + kind) + "'>" + renderBlocks(buf.join("\n").split("\n"), opts) + "</div>";
                } else {
                    out += "<blockquote>" + renderBlocks(buf, opts) + "</blockquote>";
                }
                continue;
            }
            if (line.indexOf("|") >= 0 && i + 1 < lines.length && isTableSep(lines[i + 1])) {
                const head = cells(line);
                const align = cells(lines[i + 1]).map(alignOf);
                i += 2;
                let body = "";
                while (i < lines.length && lines[i].indexOf("|") >= 0 && !/^\s*$/.test(lines[i])) {
                    body += "<tr>" + cells(lines[i]).map(function (c, n) { return tableCell("td", c, align[n], opts); }).join("") + "</tr>";
                    i += 1;
                }
                out += "<div class='table-wrap'><table><thead><tr>" + head.map(function (c, n) { return tableCell("th", c, align[n], opts); }).join("") + "</tr></thead><tbody>" + body + "</tbody></table></div>";
                continue;
            }
            if (LIST_RE.test(line)) {
                const res = renderList(lines, i, opts);
                out += res.html;
                i = res.next;
                continue;
            }
            const para = [];
            while (i < lines.length && !/^\s*$/.test(lines[i]) && !/^(#{1,6}\s|```|~~~|\s*>|\s*[-*+]\s|\s*\d+[.)]\s)/.test(lines[i])) { para.push(lines[i]); i += 1; }
            if (!para.length) { para.push(lines[i]); i += 1; }
            out += "<p>" + inline(para.join("\n"), opts).replace(/ {2,}\n|\\\n/g, "<br>").replace(/\n/g, " ") + "</p>";
        }
        return out;
    }

    /* mount: render into `node`, hook external links, replace media placeholders by thumbnails.
       opts.media(id) -> media object (for the thumbnails), opts.onMedia(media) when a thumbnail is clicked */
    function mount(node, src, opts) {
        opts = opts || {};
        node.classList.add("md");
        node.innerHTML = render(src, opts);
        node.querySelectorAll("a[data-ext]").forEach(function (a) {
            a.addEventListener("click", function (ev) { ev.preventDefault(); XN.ui.toast(XN.t("ui.external_blocked", { url: a.getAttribute("href") })); });
        });
        wireNotes(node);
        node.querySelectorAll("figure.md-media").forEach(function (fig) {
            const media = opts.media ? opts.media(fig.getAttribute("data-media")) : null;
            if (!media) { return; }
            const thumb = XN.viewers.thumb(media);
            thumb.style.cursor = "pointer";
            thumb.addEventListener("click", function () { if (opts.onMedia) { opts.onMedia(media); } });
            fig.insertBefore(thumb, fig.firstChild);
        });
        return node;
    }

    /* the app routes on the hash: a footnote link scrolls to its note instead of changing it */
    function wireNotes(node) {
        node.querySelectorAll("a[data-fn]").forEach(function (a) {
            a.addEventListener("click", function (ev) {
                ev.preventDefault();
                const note = node.querySelector("[id='" + a.getAttribute("data-fn") + "']");
                if (!note) { return; }
                if (note.scrollIntoView) { note.scrollIntoView({ block: "center" }); }
                if (note.focus) { note.focus(); }
            });
        });
    }

    /* plain text of a markdown source (search index, previews) */
    function strip(src) {
        return String(src).replace(/(?:```|~~~)[\s\S]*?(?:```|~~~)/g, " ").replace(/!\[[^\]]*\]\([^)]*\)/g, " ")
            .replace(AUTOLINK_RE, "$1").replace(/\[\^[\w-]+\]:?/g, " ")
            .replace(/\[\[([^\]|]+)\|([^\]]+)\]\]/g, "$2").replace(/\[\[([^\]]+)\]\]/g, "$1")
            .replace(/\[([^\]]+)\]\([^)]*\)/g, "$1").replace(/[#>*_`~|-]+/g, " ").replace(/\s+/g, " ").trim();
    }
    /* [[targets]] found in a source */
    function links(src) {
        const out = [];
        String(src).replace(/\[\[([^\]|#]+)(?:#[^\]|]*)?(?:\|[^\]]+)?\]\]/g, function (all, t) { out.push(t.trim()); return all; });
        return out;
    }
    XN.md = { render: render, mount: mount, strip: strip, links: links, inline: inline, wireNotes: wireNotes };
})();
