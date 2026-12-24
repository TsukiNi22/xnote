/* xnote - Profiler on a real server: the shape of the records and what a data set holds besides them. The server stamps the
   date and the author of each new attribute value; the media and the profiles of the demo case are not records, so they stay
   in memory. Nothing here runs with the demo server (XN.store.live is not called). */
(function () {
    "use strict";

    const XN = window.XN;
    const TYPE_ICON = { person: "user", org: "building", place: "pin", account: "fingerprint", email: "inbox", phone: "phone", domain: "globe", ip: "database" };

    XN.store.shapes.profiler = {
        from: function (rec) { return rec; },
        to: function (rec) {
            const out = Object.assign({}, rec);
            delete out.id;
            return out;
        },
        prepare: function (set) {
            set.typeIcon = TYPE_ICON;
            set.media = [];
            set.profiles = {};
        },
    };
})();
