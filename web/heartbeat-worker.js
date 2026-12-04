/* xnote - heartbeat worker (docs/dev/ARCHITECTURE.md, section 6, "Heartbeat").
   While a sensitive base is unlocked the page proves it is alive: POST /api/v1/heartbeat every 5 s. A hidden or minimized page
   has its timers throttled, a dedicated Web Worker does not, so the beats come from here (CSP: a same-origin file, script-src 'self').
     page -> worker  {cmd: "start", url, interval?, maxFails?, timeout?} | {cmd: "stop"}
     worker -> page  {type: "beat", ok, fails} after each beat, {type: "lost"} after maxFails failed beats in a row (the worker stops)
   The same file is also loaded as a classic script by index.html: self.XNHeartbeat.create(deps) is the fallback of the page when no
   Worker can be made (file://), and what the node tests drive with fake deps. Nothing is stored, nothing secret is handled here. */
(function (scope) {
    "use strict";

    const INTERVAL = 5000; // ms between two beats
    const MAX_FAILS = 2; // failed beats in a row before the server is declared lost (10 s)
    const TIMEOUT = 4000; // ms before a beat without an answer counts as failed (under the interval)

    /* deps: {fetch, setInterval, clearInterval, setTimeout, clearTimeout, post(message), AbortController?} */
    function create(deps) {
        let timer = null;
        let fails = 0;
        let running = false;
        let opts = null;

        function failed() {
            fails += 1;
            deps.post({ type: "beat", ok: false, fails: fails });
            if (fails >= opts.maxFails && running) {
                stop();
                deps.post({ type: "lost" });
            }
        }
        function beat() {
            if (!running) { return Promise.resolve(); }
            const cancel = deps.AbortController ? new deps.AbortController() : null;
            const init = { method: "POST", credentials: "same-origin", cache: "no-store", headers: { Accept: "application/json" } };
            if (cancel) { init.signal = cancel.signal; }
            let cut = null;
            const limit = new Promise(function (resolve, reject) {
                cut = deps.setTimeout(function () { if (cancel) { cancel.abort(); } reject(new Error("timeout")); }, opts.timeout);
            });
            const sent = Promise.resolve().then(function () { return deps.fetch(opts.url, init); }).then(function (res) {
                if (!res || !res.ok) { throw new Error("status"); }
            });
            return Promise.race([sent, limit]).then(function () {
                deps.clearTimeout(cut);
                if (!running) { return; }
                fails = 0;
                deps.post({ type: "beat", ok: true, fails: 0 });
            }, function () {
                deps.clearTimeout(cut);
                if (running) { failed(); }
            });
        }
        function stop() {
            running = false;
            if (timer !== null) { deps.clearInterval(timer); timer = null; }
        }
        function start(o) {
            stop();
            opts = { url: o.url, interval: o.interval || INTERVAL, maxFails: o.maxFails || MAX_FAILS, timeout: o.timeout || TIMEOUT };
            fails = 0;
            running = true;
            timer = deps.setInterval(beat, opts.interval);
            return beat();
        }
        return { start: start, stop: stop, beat: beat, running: function () { return running; }, fails: function () { return fails; } };
    }

    scope.XNHeartbeat = { create: create, INTERVAL: INTERVAL, MAX_FAILS: MAX_FAILS, TIMEOUT: TIMEOUT };

    /* inside a worker: listen to the page */
    if (typeof scope.WorkerGlobalScope === "function") { // only a worker scope has this constructor, a page does not
        const beater = create({
            fetch: scope.fetch.bind(scope), setInterval: scope.setInterval.bind(scope), clearInterval: scope.clearInterval.bind(scope),
            setTimeout: scope.setTimeout.bind(scope), clearTimeout: scope.clearTimeout.bind(scope), AbortController: scope.AbortController,
            post: function (message) { scope.postMessage(message); },
        });
        scope.onmessage = function (ev) {
            const msg = ev && ev.data ? ev.data : {};
            if (msg.cmd === "start" && typeof msg.url === "string") { beater.start(msg); } else if (msg.cmd === "stop") { beater.stop(); }
        };
    }
})(typeof self !== "undefined" ? self : this);
