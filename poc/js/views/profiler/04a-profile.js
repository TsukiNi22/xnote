/* xnote POC - Profiler: the profile of a person (a tab of the entity sheet): life events (they feed the timeline), photos with a
   main one, links, accounts, passwords and API keys (masked like in the Vault: held to be shown, copied, or kept hidden), way of
   speaking, custom fields. Every item is editable and keeps its author; each person chooses the sections shown, their order and
   the density. XN.profiler.profilePane(entity, refresh) -> node. Edits are kept in memory. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const prof = pr.profile;
    const ICONS = { life: "clock", photos: "image", links: "link", accounts: "user", passwords: "key", apikeys: "key", speech: "text", custom: "list" };
    const SECRET_SECTIONS = { passwords: true, apikeys: true };

    function opts(prefix, values) { return values.map(function (v) { return { value: v, label: XN.t(prefix + v) }; }); }
    function sourceOptions() {
        return [{ value: "", label: XN.t("pr.pf.no_source") }].concat(pr.data().sources.map(function (s) { return { value: s.id, label: s.id + " - " + pr.pick(s.title) }; }));
    }
    function placeName(ev) { const e = ev.whereId ? pr.entity(ev.whereId) : null; return e ? e.name : ev.where; }
    function maskKey(value) { return value.length > 8 ? value.slice(0, 4) + "••••" + value.slice(-4) : "••••"; }
    function link(url) {
        if (!url) { return h("span.muted", "-"); }
        if (ui.link) { return ui.link(url); }
        return h("span.pr-url", h("span.mono", url), ui.copyButton(url, XN.t("pr.pf.url")));
    }
    function changed() { pr.touch(); }

    /* ---------- the edit forms, one per section ---------- */
    function fieldsOf(section, item) {
        if (section === "life") {
            return [{ key: "date", label: XN.t("pr.pf.date"), type: "date", required: true }, { key: "kind", label: XN.t("pr.pf.kind"), type: "select", options: opts("pr.pf.life.", prof.LIFE_KINDS) },
                { key: "title", label: XN.t("pr.pf.what"), type: "ml", required: true }, { key: "where", label: XN.t("pr.pf.where") }, { key: "source", label: XN.t("pr.pf.source"), type: "select", options: sourceOptions() }];
        }
        if (section === "photos") { return [{ key: "title", label: XN.t("pr.pf.title"), required: true }, { key: "date", label: XN.t("pr.pf.date"), type: "date" }, { key: "source", label: XN.t("pr.pf.source"), type: "select", options: sourceOptions() }]; }
        if (section === "links") { return [{ key: "label", label: XN.t("pr.pf.label"), required: true }, { key: "url", label: XN.t("pr.pf.url"), type: "url", required: true }, { key: "note", label: XN.t("pr.pf.note"), type: "ml" }]; }
        if (section === "accounts") {
            return [{ key: "platform", label: XN.t("pr.pf.platform"), required: true }, { key: "handle", label: XN.t("pr.pf.handle"), required: true }, { key: "url", label: XN.t("pr.pf.url"), type: "url" },
                { key: "status", label: XN.t("pr.pf.status"), type: "select", options: opts("pr.pf.status.", prof.ACCOUNT_STATUS) }];
        }
        if (section === "passwords") {
            return [{ key: "service", label: XN.t("pr.pf.service"), required: true }, { key: "login", label: XN.t("pr.pf.login") },
                { key: "secret", label: XN.t("pr.pf.secret"), type: "password", required: !item, help: item ? XN.t("pr.pf.secret_keep") : "" },
                { key: "date", label: XN.t("pr.pf.date"), type: "date" }, { key: "source", label: XN.t("pr.pf.source"), type: "select", options: sourceOptions() }, { key: "hidden", label: XN.t("pr.pf.hide"), type: "check" }];
        }
        if (section === "apikeys") {
            return [{ key: "service", label: XN.t("pr.pf.service"), required: true }, { key: "key", label: XN.t("pr.pf.key"), type: "password", required: !item, help: item ? XN.t("pr.pf.secret_keep") : "" },
                { key: "scope", label: XN.t("pr.pf.scope") }, { key: "created", label: XN.t("pr.pf.created"), type: "date" }, { key: "expires", label: XN.t("pr.pf.expires"), type: "date" }];
        }
        return [{ key: "label", label: XN.t("pr.pf.label"), required: true }, { key: "value", label: XN.t("pr.pf.value"), type: "ml", multiline: true, required: true }];
    }
    function edit(entity, section, item, refresh) {
        const p = prof.of(pr.data(), entity.id);
        const values = item ? Object.assign({}, item) : { kind: "other", status: "unknown" };
        if (item && section === "life") { values.where = placeName(item); }
        if (section === "passwords") { values.secret = ""; }
        if (section === "apikeys") { values.key = ""; }
        pr.formDrawer({
            title: (item ? XN.t("pr.pf.edit") : XN.t("pr.pf.add")) + " - " + XN.t("pr.pf.sec." + section), fields: fieldsOf(section, item), values: values,
            check: function (out) { return out.url && !/^https?:\/\//i.test(out.url) ? { url: XN.t("pr.pf.url_bad") } : null; },
            onSave: function (out, stamp) {
                const next = Object.assign({}, item || {}, out);
                if (section === "passwords" && item && !out.secret) { next.secret = item.secret; }
                if (section === "apikeys" && item && !out.key) { next.key = item.key; }
                if (section === "life") {
                    next.whereId = item && out.where === placeName(item) ? item.whereId : "";
                    next.who = (item && item.who) || [];
                }
                if (section === "photos" && !next.seed) { next.seed = entity.id + out.title + p.photos.length; }
                prof.save(p, section, next, stamp);
                changed();
                refresh();
            },
        });
    }
    function removeItem(entity, section, item, name, refresh) {
        ui.confirmDanger(XN.t("pr.pf.remove_title", { name: name }), XN.t("pr.pf.remove_text", { person: entity.name }), function () {
            prof.remove(prof.of(pr.data(), entity.id), section, item.id);
            changed();
            refresh();
        }, XN.t("pr.pf.remove"));
    }
    function rowActions(entity, section, nameOf, refresh) {
        return function (item) {
            return [{ icon: "edit", title: XN.t("pr.pf.edit") + " " + nameOf(item), onClick: function () { edit(entity, section, item, refresh); } },
                { icon: "trash", title: XN.t("pr.pf.remove") + " " + nameOf(item), onClick: function () { removeItem(entity, section, item, nameOf(item), refresh); } }];
        };
    }
    function table(entity, section, rows, cols, nameOf, refresh) {
        return ui.table({ caption: XN.t("pr.pf.sec." + section), rows: rows, cols: cols, rowId: function (r) { return r.id; }, actionsVisible: "always", actions: rowActions(entity, section, nameOf, refresh),
            empty: ui.state({ kind: "empty", icon: ICONS[section], title: XN.t("pr.pf.empty") }) });
    }
    function col(key, labelKey, render) { return { key: key, label: XN.t(labelKey), render: render }; }

    /* ---------- the sections ---------- */
    const BODY = {
        life: function (entity, p, refresh) {
            const rows = p.life.slice().sort(function (a, b) { return a.date < b.date ? -1 : 1; });
            return table(entity, "life", rows, [
                col("date", "pr.pf.date", function (r) { return h("span.nowrap", pr.date(r.date)); }),
                col("kind", "pr.pf.kind", function (r) { return ui.tag(XN.t("pr.pf.life." + r.kind)); }),
                col("title", "pr.pf.what", function (r) { return h("span", h("a", { href: XN.router.href("profiler.timeline", "life." + entity.id + "." + r.id) }, pr.pick(r.title)), pr.langTag(r.title)); }),
                col("where", "pr.pf.where", function (r) { return placeName(r); }),
                col("who", "pr.pf.with", function (r) { return h("span.pr-tl-ents", (r.who || []).map(function (id) { const e = pr.entity(id); return e ? pr.entityLink(e) : null; })); }),
                col("source", "pr.pf.source", function (r) { return r.source ? pr.sourceChip(r.source) : "-"; }),
            ], function (r) { return pr.pick(r.title); }, refresh);
        },
        photos: function (entity, p, refresh) {
            if (!p.photos.length) { return ui.state({ kind: "empty", icon: "image", title: XN.t("pr.pf.empty") }); }
            return h("div.pr-pad", h("ul.pr-photos", p.photos.map(function (x) {
                const main = !!x.main;
                return h("li.pr-photo" + (main ? ".main" : ""),
                    h("button.pr-photo-btn", { type: "button", "aria-label": XN.t("pr.pf.open_photo", { title: x.title }), onclick: function () {
                        ui.modal({ title: x.title, width: 460, body: h("div.stack-l", h("div.pr-photo-big", pr.portrait(x.seed)), h("p.small.muted", XN.t("pr.pf.photo_sim"))) });
                    } }, pr.portrait(x.seed)),
                    h("div.small.pr-photo-title", x.title), h("div.xs.muted", pr.date(x.date)),
                    h("div.pr-photo-act", ui.action({ icon: "star", title: XN.t(main ? "pr.pf.main" : "pr.pf.set_main"), sm: true, ghost: true, pressed: main, onClick: function () { prof.setMainPhoto(p, x.id); changed(); refresh(); } }),
                        rowActions(entity, "photos", function (r) { return r.title; }, refresh)(x).map(function (a) { return ui.action(Object.assign({ sm: true, ghost: true }, a)); }),
                        x.source ? pr.sourceChip(x.source) : null));
            })));
        },
        links: function (entity, p, refresh) {
            return table(entity, "links", p.links, [col("label", "pr.pf.label", function (r) { return h("b", r.label); }), col("url", "pr.pf.url", function (r) { return link(r.url); }),
                col("note", "pr.pf.note", function (r) { return h("span", pr.text(r.note) || "-"); }), col("author", "pr.form.author", function (r) { return h("span.xs.muted", r.author); })], function (r) { return r.label; }, refresh);
        },
        accounts: function (entity, p, refresh) {
            const kind = { active: "ok", private: "accent", closed: "", unknown: "warn" };
            return table(entity, "accounts", p.accounts, [col("platform", "pr.pf.platform"), col("handle", "pr.pf.handle", function (r) { return h("span.cluster", h("b.mono", r.handle), ui.copyButton(r.handle, XN.t("pr.pf.handle"))); }),
                col("url", "pr.pf.url", function (r) { return link(r.url); }), col("status", "pr.pf.status", function (r) { return ui.tag(XN.t("pr.pf.status." + r.status), kind[r.status]); })],
            function (r) { return r.platform + " " + r.handle; }, refresh);
        },
        passwords: function (entity, p, refresh) {
            return secretList(entity, "passwords", p.passwords, function (r) { return r.service + (r.login ? " · " + r.login : ""); }, function (r) { return r.secret; },
                function (r) { return [r.date ? h("span.xs.muted", pr.date(r.date)) : null, r.source ? pr.sourceChip(r.source) : null]; }, refresh);
        },
        apikeys: function (entity, p, refresh) {
            return secretList(entity, "apikeys", p.apiKeys, function (r) { return r.service; }, function (r) { return r.key; }, function (r) {
                const expired = r.expires && r.expires < pr.today();
                return [h("span.xs.mono.muted", maskKey(r.key)), r.scope ? ui.tag(r.scope) : null, r.created ? h("span.xs.muted", XN.t("pr.pf.created") + " " + pr.date(r.created)) : null,
                    expired ? ui.tag(XN.t("pr.pf.expired"), "warn") : h("span.xs.muted", r.expires ? XN.t("pr.pf.expires") + " " + pr.date(r.expires) : XN.t("pr.pf.no_expiry"))];
            }, refresh);
        },
        speech: function (entity, p) {
            const sp = p.speech;
            const list = function (v) { return v.length ? h("span.pr-chips", v.map(function (x) { return ui.tag(x); })) : "-"; };
            return h("div.pr-pad", ui.props([
                { k: XN.t("pr.pf.description"), v: h("span.pr-pre-line", pr.text(sp.description) || "-") },
                { k: XN.t("pr.pf.tone"), v: XN.t("pr.pf.tone." + sp.tone) + " · " + sp.formality + "/5" },
                { k: XN.t("pr.pf.sentence"), v: XN.t("pr.pf.sentence." + sp.sentence) },
                { k: XN.t("pr.pf.languages"), v: list(sp.languages) },
                { k: XN.t("pr.pf.vocabulary"), v: list(sp.vocabulary) },
                { k: XN.t("pr.pf.expressions"), v: list(sp.expressions) },
                { k: XN.t("pr.pf.emoji"), v: XN.t("pr.pf.emoji." + sp.emoji) + (sp.emojiList.length ? " " + sp.emojiList.join(" ") : "") },
                { k: XN.t("pr.pf.typos"), v: list(sp.typos.map(function (x) { return x.from + " → " + x.to; })) },
                { k: XN.t("pr.pf.greeting"), v: sp.greeting || "-" },
                { k: XN.t("pr.pf.signature"), v: h("span.pr-pre-line", sp.signature || "-") },
            ]));
        },
        custom: function (entity, p, refresh) {
            return table(entity, "custom", p.custom, [col("label", "pr.pf.label", function (r) { return h("b", r.label); }), col("value", "pr.pf.value", function (r) { return h("span.pr-pre-line", pr.text(r.value)); }),
                col("author", "pr.form.author", function (r) { return h("span.xs.muted", XN.t("pr.pf.by", { author: r.author, date: pr.date(r.changed) })); })], function (r) { return r.label; }, refresh);
        },
    };
    /* passwords and keys: one secret row each (held to be shown, copied), or only "Hidden" when the item says so */
    function secretList(entity, section, items, nameOf, valueOf, extra, refresh) {
        if (!items.length) { return ui.state({ kind: "empty", icon: "key", title: XN.t("pr.pf.empty") }); }
        const p = prof.of(pr.data(), entity.id);
        return h("dl.props.pr-secrets", items.map(function (item) {
            const row = item.hidden
                ? ui.propRow({ k: nameOf(item), v: h("span.cluster", ui.tag(XN.t("pr.pf.hidden_value")), ui.action({ label: XN.t("pr.pf.unhide"), icon: "eye", sm: true, ghost: true, onClick: function () { prof.save(p, section, { id: item.id, hidden: false }, pr.stamp()); changed(); refresh(); } })) })
                : ui.propRow({ k: nameOf(item), secret: true, reveal: function () { return valueOf(item); }, copy: true });
            row.appendChild(h("dd.pr-secret-meta", extra(item), h("span.pr-secret-act", rowActions(entity, section, nameOf, refresh)(item).map(function (a) { return ui.action(Object.assign({ sm: true, ghost: true }, a)); }))));
            return row;
        }));
    }
    function editSpeech(entity, refresh) {
        const sp = prof.of(pr.data(), entity.id).speech;
        pr.formDrawer({
            title: XN.t("pr.pf.edit") + " - " + XN.t("pr.pf.sec.speech"),
            values: Object.assign({}, sp, { languages: sp.languages, emojiList: sp.emojiList.join(" "), typos: sp.typos.map(function (x) { return x.from + " = " + x.to; }) }),
            fields: [
                { key: "description", label: XN.t("pr.pf.description"), type: "ml", multiline: true },
                { key: "tone", label: XN.t("pr.pf.tone"), type: "select", options: opts("pr.pf.tone.", ["formal", "neutral", "casual"]) },
                { key: "formality", label: XN.t("pr.pf.formality"), type: "number" },
                { key: "sentence", label: XN.t("pr.pf.sentence"), type: "select", options: opts("pr.pf.sentence.", ["short", "medium", "long"]) },
                { key: "languages", label: XN.t("pr.pf.languages"), type: "lines", help: XN.t("pr.pf.one_per_line") },
                { key: "vocabulary", label: XN.t("pr.pf.vocabulary"), type: "lines", help: XN.t("pr.pf.one_per_line") },
                { key: "expressions", label: XN.t("pr.pf.expressions"), type: "lines", help: XN.t("pr.pf.one_per_line") },
                { key: "emoji", label: XN.t("pr.pf.emoji"), type: "select", options: opts("pr.pf.emoji.", ["none", "rare", "often"]) },
                { key: "emojiList", label: XN.t("pr.pf.emoji_list") },
                { key: "typos", label: XN.t("pr.pf.typos"), type: "lines", help: XN.t("pr.pf.typos_help") },
                { key: "greeting", label: XN.t("pr.pf.greeting") },
                { key: "signature", label: XN.t("pr.pf.signature"), type: "textarea" },
            ],
            onSave: function (out, stamp) {
                Object.assign(sp, out, {
                    formality: Math.max(1, Math.min(5, out.formality || 3)), emojiList: out.emojiList.split(/\s+/).filter(Boolean),
                    typos: out.typos.map(function (line) { const at = line.indexOf("="); return at > 0 ? { from: line.slice(0, at).trim(), to: line.slice(at + 1).trim() } : null; }).filter(function (x) { return x && x.from && x.to; }),
                    author: stamp.author, changed: stamp.date,
                });
                changed();
                refresh();
            },
        });
    }

    /* ---------- display options ---------- */
    function displayDrawer(entity, refresh) {
        const p = prof.of(pr.data(), entity.id);
        const box = h("div.stack-l");
        function draw(focus) {
            XN.clear(box);
            box.appendChild(h("ul.pr-order", prof.order(p).map(function (s, i, all) {
                function move(delta, key) { prof.move(p, s, delta); draw(s + ":" + key); }
                return h("li", h("label.pr-check", h("input", { type: "checkbox", "data-key": s + ":show", checked: !p.display.hidden[s], onchange: function () { prof.toggle(p, s); draw(s + ":show"); } }), h("span", XN.t("pr.pf.sec." + s))),
                    h("button.icon-btn.sq", { type: "button", "data-key": s + ":up", disabled: i === 0, "aria-label": XN.t("pr.pf.up") + " " + XN.t("pr.pf.sec." + s), onclick: function () { move(-1, "up"); } }, XN.icon("up")),
                    h("button.icon-btn.sq", { type: "button", "data-key": s + ":down", disabled: i === all.length - 1, "aria-label": XN.t("pr.pf.down") + " " + XN.t("pr.pf.sec." + s), onclick: function () { move(1, "down"); } }, XN.icon("down")));
            })));
            box.appendChild(h("div.cluster", h("span.small", XN.t("pr.pf.density")), ui.seg(opts("pr.pf.density.", ["comfortable", "compact"]), p.display.density, function (v) { p.display.density = v; draw("density"); }, XN.t("pr.pf.density"))));
            if (!focus) { return; }
            const target = focus === "density" ? box.querySelector(".seg button.on") : box.querySelector("[data-key='" + focus + "']");
            const usable = target && !target.disabled ? target : box.querySelector("[data-key='" + focus.split(":")[0] + ":show']");
            if (usable && usable.focus) { usable.focus(); }
        }
        draw("");
        ui.drawer({ title: XN.t("pr.pf.display_title"), body: box, onClose: refresh });
    }

    pr.profilePane = function (entity, refresh) {
        const p = prof.of(pr.data(), entity.id);
        const visible = prof.visible(p);
        const head = h("div.pr-pf-bar",
            h("nav.pr-chips", { "aria-label": XN.t("pr.pf.tab") }, visible.map(function (s) {
                return h("button.chip", { type: "button", onclick: function () { const el = document.getElementById("pf-" + s); if (el) { el.scrollIntoView({ block: "start" }); const b = el.querySelector("button"); if (b) { b.focus({ preventScroll: true }); } } } },
                    XN.icon(ICONS[s]), XN.t("pr.pf.sec." + s) + (s === "speech" ? "" : " " + prof.count(p, s)));
            })),
            h("span.grow"), ui.action({ label: XN.t("pr.pf.display"), icon: "settings", onClick: function () { displayDrawer(entity, refresh); } }));
        const panels = visible.map(function (s) {
            const actions = s === "speech"
                ? [{ label: XN.t("pr.pf.edit"), icon: "edit", sm: true, ghost: true, onClick: function () { editSpeech(entity, refresh); } },
                    XN.views.get("profiler.text") ? { label: XN.t("pr.pf.text_tool"), icon: "wand", sm: true, ghost: true, href: XN.router.href("profiler.text") } : null].filter(Boolean)
                : [{ label: XN.t("pr.pf.add"), icon: "plus", sm: true, ghost: true, onClick: function () { edit(entity, s, null, refresh); } }];
            return ui.panel({ id: "pf-" + s, flush: true, title: XN.t("pr.pf.sec." + s), icon: ICONS[s], count: s === "speech" ? null : prof.count(p, s), actions: actions },
                SECRET_SECTIONS[s] && pr.flags().sensitive ? h("div.pr-pad", pr.sensMark(), " ", h("span.xs.muted", XN.t("pr.sens.mark"))) : null,
                BODY[s](entity, p, refresh));
        });
        return h("div.pr-profile" + (p.display.density === "compact" ? ".compact" : ""), head,
            panels.length ? panels : ui.state({ kind: "empty", icon: "eyeoff", title: XN.t("pr.pf.hidden_all"), action: { label: XN.t("pr.pf.display"), icon: "settings", onClick: function () { displayDrawer(entity, refresh); } } }));
    };
    pr.maskKey = maskKey;
    pr.eventPlace = function (ev) { const e = ev.whereId ? pr.entity(ev.whereId) : null; return e ? e.name : ev.where; };
})();
