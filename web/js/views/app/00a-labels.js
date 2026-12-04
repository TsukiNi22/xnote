/* xnote POC - application screens: which labels are stored in clear text. SPEC: the generated alias ("Otter") is not
   a name anyone chose and says nothing; only a custom display name typed by the user ("Shopping lists") is flagged
   "clear text", because it can hold something sensitive. Pure rule, testable under node. */
(function () {
    "use strict";

    const app = typeof module !== "undefined" && module.exports ? require("./00-model.js") : window.XN.app;

    /* true when the base is listed under a display name chosen by the user */
    app.hasClearLabel = function (base) {
        return !!(base && typeof base.display === "string" && base.display.trim());
    };
})();
