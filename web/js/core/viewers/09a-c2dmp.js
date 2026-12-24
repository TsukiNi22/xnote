/* xnote POC - JS port of the core of c2dmp-hsm (github.com/TsukiNi22/c2dmp-hsm, by TsukiNi, CC BY-NC-SA 4.0): "Compute Distance
   using Differences, Misplaced characters and Prefix depth - Heuristic String Matching".
   Ported from include/c2dmp-hsm/algorithm/optimized.hpp (full = false, the default c2dmp<>) and fsimplified.hpp (full = true).
   No DOM, no XN dependency: it loads in the browser (window.XN.c2dmp) and in node. No eval. It is the fuzzy tier of XN.search
   (10a-match.js) and the near-match engine of the Vault leak check; js/views/vault/lib/00-c2dmp.js is the alias of the old path.

   distance(a, b, opts) -> float, the LOWER the nearer (starts at 0, below 0 = a good match). a = source (s1), b = target (s2).
     - differences: +1 for two normalized characters that differ at the same index, -0.5 when two equal characters are also
       different from their normalized form (A -> a, e-acute -> e); the length difference is added at once;
     - misplaced characters: a character that differs at its index but exists elsewhere in b counts -coef (1.01 .. 1.25 with the
       length difference);
     - prefix depth: the biggest prefix of b found in a (tried from the first prefixDepthSearch start positions of a) gives
       -(prefixSize * coef), coef = upperLimit(depth) * prefixSize / len(a), upperLimit = 2 * prod(1 - i / prefixDepthSearch).
   Case sensitive, order dependent. Results are rounded to a 32 bit float (Math.fround) like the C++ `float`.

   Where this port is an approximation of the C++ code:
     - the C++ works on bytes (UTF-8) with a Latin-1 normalization table; the port works on UTF-16 code units, so the same
       table applies to Latin-1 letters (e.g. e-acute, a-grave) and every other character normalizes to itself;
     - the C++ counters are `uint_fast8_t` with a fallback on `size_t` when a string is longer than 255: here every counter
       is a plain number (no wrap-around, the same result as the C++ fallback);
     - prefixDepthSearch is limited to 1..5 like the C++ static_assert. */
(function () {
    "use strict";

    const C = {};
    const f32 = Math.fround;

    /* the normalization table of the C++ (case folding + Latin-1 accents), built the same way */
    const TABLE = (function () {
        const t = [];
        for (let i = 0; i < 256; i += 1) { t[i] = i; }
        for (let x = 65; x <= 90; x += 1) { t[x] = x + 32; }
        const groups = {
            a: [0xE2, 0xE4, 0xE3, 0xE5, 0xC0, 0xC1, 0xC2, 0xC4, 0xC3, 0xC5],
            c: [0xE7, 0xC7],
            e: [0xE9, 0xE8, 0xEA, 0xEB, 0xC9, 0xC8, 0xCA, 0xCB],
            i: [0xEE, 0xEF, 0xED, 0xEC, 0xCE, 0xCF, 0xCD, 0xCC],
            n: [0xF1, 0xD1],
            o: [0xF4, 0xF6, 0xF2, 0xF3, 0xF5, 0xD4, 0xD6, 0xD2, 0xD3, 0xD5],
            u: [0xF9, 0xFA, 0xFB, 0xFC, 0xD9, 0xDA, 0xDB, 0xDC],
            y: [0xFD, 0xFF, 0xDD],
        };
        Object.keys(groups).forEach(function (letter) { groups[letter].forEach(function (code) { t[code] = letter.charCodeAt(0); }); });
        return t;
    })();
    C.normalizeCode = function (code) { return code < 256 ? TABLE[code] : code; };
    C.normalize = function (text) {
        let out = "";
        for (let i = 0; i < text.length; i += 1) { out += String.fromCharCode(C.normalizeCode(text.charCodeAt(i))); }
        return out;
    };

    /* upperLimit(depth) = 2 * prod(i = 1..depth) (1 - i / prefixDepthSearch), as float32 steps like the C++ (optimized.hpp has it precomputed) */
    function upperLimit(depth, search) {
        let limit = 2;
        for (let i = 1; i <= depth; i += 1) { limit = f32(limit * f32(1 - f32(i / search))); }
        return limit;
    }

    /* distance(a, b, {depth: 1..5 (default 3), full: false}) */
    C.distance = function (a, b, opts) {
        opts = opts || {};
        const search = Math.min(5, Math.max(1, opts.depth || 3));
        const full = !!opts.full;
        a = String(a);
        b = String(b);
        const as = a.length;
        const bs = b.length;
        if (as === 0) { return bs; } // empty source: only the length difference remains
        const min = Math.min(as, bs);
        const max = Math.max(as, bs);
        const cc = {}; // normalized char -> count in b
        let misplaced = 0;
        const prefixSizes = [];
        const prefixes = [];
        for (let j = 0; j < search; j += 1) { prefixSizes.push(0); prefixes.push(0); }
        let prefixSize = 0;
        let prefixDepth = 0;
        let dist = max - min;
        for (let i = 0; i < bs; i += 1) { const k = C.normalizeCode(b.charCodeAt(i)); cc[k] = (cc[k] || 0) + 1; }
        for (let i = 0; i < min; i += 1) {
            const ra = a.charCodeAt(i);
            const rb = b.charCodeAt(i);
            const ca = C.normalizeCode(ra);
            const cb = C.normalizeCode(rb);
            const same = ca === cb;
            if (!same) { dist += 1; } else if (ra === rb && ra !== ca) { dist = f32(dist - 0.5); }
            if (!same && (cc[ca] || 0) > 0) { misplaced += 1; cc[ca] -= 1; } else if (same && (cc[cb] || 0) === 0) { misplaced -= 1; } else if (same && cc[cb] > 0) { cc[cb] -= 1; }
            for (let j = 0; j < search; j += 1) {
                if (i === j) { prefixes[j] = 1; }
                if (prefixes[j] && ca !== C.normalizeCode(b.charCodeAt(prefixSizes[j]))) { prefixes[j] = 0; }
                prefixSizes[j] += prefixes[j];
                if (prefixSize < prefixSizes[j]) { prefixDepth = i - (prefixSizes[j] - 1); prefixSize = prefixSizes[j]; }
            }
        }
        if (full) { // the remaining characters of a are counted too (c2dmp_foptimized)
            for (let i = min; i < as; i += 1) {
                const ca = C.normalizeCode(a.charCodeAt(i));
                if ((cc[ca] || 0) > 0) { misplaced += 1; cc[ca] -= 1; }
            }
        }
        let coef = f32(1.01 + f32(f32((max - min) / 10) * 0.25));
        coef = Math.min(1.25, Math.max(1.01, coef));
        dist = f32(dist - f32(misplaced * f32(coef)));
        coef = f32(upperLimit(prefixDepth, search) * f32(prefixSize / as));
        return f32(dist - f32(prefixSize * coef));
    };

    /* nearness 0..1 from a distance: 1 for an identical string (distance -2 per character of a, more with accents / capitals), 0 from distance 0 up */
    C.similarity = function (dist, a) {
        const len = String(a).length;
        if (!len) { return 0; }
        return Math.max(0, Math.min(1, -dist / (2 * len)));
    };

    if (typeof window !== "undefined" && window.XN) { window.XN.c2dmp = C; }
    if (typeof module !== "undefined" && module.exports) { module.exports = C; }
})();
