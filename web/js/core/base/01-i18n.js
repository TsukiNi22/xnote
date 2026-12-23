/* xnote POC - i18n. Every visible string goes through XN.t(key, params). Strings are registered per file:
   XN.i18n.register({ en: { "key": "..." }, fr: { "key": "..." } }). Both languages must be complete
   (XN.i18n.check() lists the holes; tests/core/check.test.js runs it). */
(function () {
    "use strict";

    const XN = window.XN;
    const dict = { en: {}, fr: {} };
    const i18n = (XN.i18n = { lang: "en", langs: ["en", "fr"] });

    i18n.register = function (bundle) {
        Object.keys(bundle).forEach(function (lang) {
            if (!dict[lang]) { dict[lang] = {}; }
            Object.assign(dict[lang], bundle[lang]);
        });
    };

    /* t("key", {n: 3}) : "{n}" placeholders; falls back to English, then to the key (visible on purpose) */
    i18n.t = function (key, params) {
        let text = dict[i18n.lang][key];
        if (text === undefined) { text = dict.en[key]; }
        if (text === undefined) { return "⟦" + key + "⟧"; }
        if (params) {
            text = text.replace(/\{(\w+)\}/g, function (all, name) { return params[name] !== undefined ? params[name] : all; });
        }
        return text;
    };
    /* tn("key", n): picks key.one or key.other (French: 0 and 1 are singular) */
    i18n.tn = function (key, n, params) {
        const one = i18n.lang === "fr" ? n < 2 : n === 1;
        return i18n.t(key + (one ? ".one" : ".other"), Object.assign({ n: n }, params || {}));
    };
    /* pick: a data string may be a plain string or {en, fr} */
    i18n.pick = function (value) {
        if (value && typeof value === "object" && !Array.isArray(value)) { return value[i18n.lang] !== undefined ? value[i18n.lang] : value.en; }
        return value;
    };
    i18n.has = function (key) { return dict.en[key] !== undefined; };
    i18n.locale = function () { return i18n.lang === "fr" ? "fr-FR" : "en-GB"; };
    /* date formatting: style = "short" | "long" | "month" | "weekday" | "day" */
    i18n.date = function (iso, style) {
        if (!iso) { return ""; }
        const d = XN.util.parseISO(iso);
        const opts = {
            short: { day: "numeric", month: "short", year: "numeric" },
            long: { weekday: "long", day: "numeric", month: "long", year: "numeric" },
            month: { month: "long", year: "numeric" },
            weekday: { weekday: "short" },
            day: { day: "numeric", month: "short" },
        }[style || "short"];
        return new Intl.DateTimeFormat(i18n.locale(), opts).format(d);
    };
    i18n.check = function () {
        const out = { missingFr: [], missingEn: [] };
        Object.keys(dict.en).forEach(function (k) { if (dict.fr[k] === undefined) { out.missingFr.push(k); } });
        Object.keys(dict.fr).forEach(function (k) { if (dict.en[k] === undefined) { out.missingEn.push(k); } });
        return out;
    };
    i18n.set = function (lang) {
        if (!dict[lang]) { return; }
        i18n.lang = lang;
        document.documentElement.setAttribute("lang", lang);
    };

    XN.t = i18n.t;
    XN.tn = i18n.tn;
})();
