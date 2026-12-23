/* xnote - the home of the main application (view app.start) and the entry of a real window.
   The main app (no base next to the program) shows the wizard and the discovery of the bases: the usual places or a folder typed by the
   user (POST /bases/scan), the Open bases it can open, the others with their warning. Other roles go to the picker.
   On a real server "#/app" (03-launch.js) picks the screen of the role and "#/app/install" (05-install.js) is the real wizard. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const bases = XN.bases;
    const inst = XN.install;

    /* a real server (or the fake one asked with ?bases=1): the screens below replace the simulated ones of the POC */
    inst.real = function () { return !!(XN.guard && XN.guard.needsBoot && XN.guard.needsBoot()); };

    /* ---------- The folder to search ---------- */
    function chooseFolder(onPick) {
        const input = h("input", { type: "text", autocomplete: "off", spellcheck: "false", placeholder: "/home/user/xnote", "aria-label": XN.t("inst.find.folder_path"), style: { width: "100%" } });
        const field = XN.ui.field(XN.t("inst.find.folder_path"), input, { help: XN.t("inst.find.folder_help") });
        const modal = XN.ui.modal({ title: XN.t("inst.find.choose"), width: 520, body: h("div.stack-l", h("p.muted.small", XN.t("inst.find.choose_note")), field),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("inst.find.search"), primary: true, close: false, onClick: function () {
                const path = input.value.trim();
                if (!path || path.charAt(0) !== "/" && !/^[A-Za-z]:[\\/]/.test(path)) { field.setError(XN.t("inst.err.target")); return; }
                modal.close();
                onPick(path);
            } }] });
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); const go = modal.el.querySelector("button.primary"); if (go) { go.click(); } } });
        input.focus();
        return modal;
    }

    XN.views.register("app.start", {
        titleKey: "inst.start.nav", icon: "home", nav: false, layout: "full", wide: true,
        render: function (ctx) {
            const local = ctx.local;
            const holder = h("div.bases-holder", { "aria-busy": "true" }, h("p.muted", XN.t("bases.loading")));
            const infoBox = h("div");
            let busy = false;
            const handlers = {
                enter: function (base) { XN.guard.activate(base); },
                open: function (base, readOnly) {
                    bases.open(base, { readOnly: readOnly }).then(function (opened) { XN.guard.activate(opened); }, function (err) { XN.ui.toast(inst.message(err, base), "warn"); show(local.list || []); });
                },
                unlock: function (base) { XN.ui.toast(XN.t("bases.err.refused"), "warn"); },
            };
            function show(list) {
                XN.clear(holder);
                holder.removeAttribute("aria-busy");
                local.list = list;
                if (!list.length) {
                    holder.appendChild(XN.ui.state({ kind: "empty", icon: "search", title: XN.t("inst.find.none"), text: XN.t("inst.find.none_text"), action: { label: XN.t("inst.start.new"), icon: "plus", href: XN.router.href("app.setup") } }));
                    return;
                }
                const refused = list.filter(function (b) { return b.refused; }).length;
                holder.appendChild(h("div", refused ? h("div.callout.warn", { role: "note", style: { margin: "12px" } }, XN.icon("alert"), " ", h("b", XN.t("inst.find.refused_title")), h("p.small", XN.i18n.tn("inst.find.refused", refused))) : null,
                    h("ul.bases-list", { "aria-label": XN.t("bases.list") }, list.map(function (b) { return bases.row(b, handlers); }))));
            }
            function scan(path) {
                if (busy) { return; }
                busy = true;
                holder.setAttribute("aria-busy", "true");
                XN.clear(holder);
                holder.appendChild(XN.ui.state({ kind: "loading", title: path ? XN.t("inst.find.scanning_folder", { dir: path }) : XN.t("inst.find.scanning") }));
                inst.scan(path).then(function (list) { busy = false; show(list); }, function (err) {
                    busy = false;
                    XN.clear(holder);
                    holder.removeAttribute("aria-busy");
                    holder.appendChild(XN.ui.state({ kind: "error", title: XN.t("inst.find.failed"), text: inst.message(err), onRetry: function () { scan(path); } }));
                });
            }
            bases.list().then(show, function () { show([]); });
            inst.info().then(function (info) {
                XN.clear(infoBox);
                infoBox.appendChild(XN.ui.props([{ k: XN.t("inst.start.folder"), v: info.folder, mono: true, copy: true }, { k: XN.t("inst.start.bases"), v: String(info.bases) },
                    { k: XN.t("inst.start.portable"), v: XN.t(info.portable ? "app.yes" : "app.no") }]));
            }, function () { /* the facts are a plus: the page works without them */ });
            const modes = h("div.app-modes", ["notebook", "profiler", "vault"].map(function (m) {
                return h("a.app-mode", { href: XN.router.href("app.setup"), "data-mode": m },
                    h("span.app-mode-icon", XN.icon(XN.app.modeIcon(m))), h("span.app-mode-name", XN.t("bases.mode." + m)), h("span.app-mode-desc", XN.t("mode.desc." + m)),
                    h("span.app-mode-go", XN.t("inst.start.new"), XN.icon("right")));
            }));
            return XN.ui.page({ eyebrow: XN.t("inst.start.eyebrow"), title: XN.t("inst.start.title"), lead: XN.t("inst.start.lead"), wide: true,
                primary: { label: XN.t("inst.start.new"), icon: "plus", href: XN.router.href("app.setup") } },
                XN.ui.section(XN.t("inst.start.modes"), null, modes),
                h("div.app-two",
                    XN.ui.panel({ title: XN.t("inst.start.here"), icon: "folder" }, h("p.muted.small", XN.t("inst.start.here_text")), infoBox),
                    XN.ui.panel({ title: XN.t("inst.find.title"), icon: "search", actions: [
                        { label: XN.t("inst.find.usual"), icon: "search", onClick: function () { scan(null); } },
                        { label: XN.t("inst.find.choose"), icon: "folder", onClick: function () { chooseFolder(scan); } }] }, h("p.muted.small", XN.t("inst.find.text")))),
                XN.ui.panel({ title: XN.t("inst.find.results"), icon: "database", flush: true }, holder));
        },
    });
})();
