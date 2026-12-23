/* xnote POC - alias of the c2dmp-hsm port, moved to js/core/viewers/09a-c2dmp.js (it is the fuzzy tier of XN.search). The browser already has
   window.XN.c2dmp from the core script; node requires of this old path get the same object. */
(function () {
    "use strict";

    if (typeof module !== "undefined" && module.exports) { module.exports = require("../../../core/viewers/09a-c2dmp.js"); }
})();
