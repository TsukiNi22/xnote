/* xnote POC - Vault pure logic: password strength, reuse, generators, fake TOTP, audit, key art, import helpers, search docs.
   No DOM, no XN dependency: it loads in the browser (window.XN.vaultLogic) and in node (tests/vault/vault.test.js).
   Nothing here is real crypto: the TOTP is a deterministic fake built from the seed and the time step, the "QR" is a
   QR-like drawing, the strength is a small zxcvbn-like heuristic. */
(function () {
    "use strict";

    const L = {};

    /* ---------- Small helpers ---------- */
    L.toBytes = function (value) {
        if (value instanceof Uint8Array) { return value; }
        if (typeof TextEncoder !== "undefined") { return new TextEncoder().encode(String(value)); }
        const out = new Uint8Array(String(value).length);
        for (let i = 0; i < out.length; i += 1) { out[i] = String(value).charCodeAt(i) & 255; }
        return out;
    };
    /* FNV-1a 32 bit over bytes (or a string) */
    L.hash = function (value, seed) {
        const bytes = L.toBytes(value);
        let h = (seed === undefined ? 2166136261 : seed) >>> 0;
        for (let i = 0; i < bytes.length; i += 1) { h ^= bytes[i]; h = Math.imul(h, 16777619); }
        return h >>> 0;
    };
    /* mulberry32 deterministic generator, returns floats in [0, 1) */
    L.rng = function (seed) {
        let a = (typeof seed === "string" ? L.hash(seed) : seed) >>> 0;
        return function () {
            a = (a + 0x6D2B79F5) >>> 0;
            let t = a;
            t = Math.imul(t ^ (t >>> 15), t | 1);
            t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
            return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
        };
    };
    L.pad = function (n, width) { let s = String(n); while (s.length < width) { s = "0" + s; } return s; };
    L.clamp = function (v, lo, hi) { return Math.max(lo, Math.min(hi, v)); };
    /* unbiased random integer in [0, n) from the browser CSPRNG (a generator test injects its own function) */
    L.secureInt = function (n) {
        const c = typeof crypto !== "undefined" ? crypto : null;
        if (!c || !c.getRandomValues) { return Math.floor(Math.random() * n); }
        const limit = Math.floor(4294967296 / n) * n;
        const buf = new Uint32Array(1);
        do { c.getRandomValues(buf); } while (buf[0] >= limit);
        return buf[0] % n;
    };

    /* ---------- Dates (ISO yyyy-mm-dd, local midnight) ---------- */
    function parseISO(iso) {
        const p = String(iso).split("-").map(Number);
        return Date.UTC(p[0], (p[1] || 1) - 1, p[2] || 1);
    }
    L.daysBetween = function (fromIso, toIso) { return Math.round((parseISO(toIso) - parseISO(fromIso)) / 86400000); };
    L.addDays = function (iso, n) {
        const d = new Date(parseISO(iso) + n * 86400000);
        return d.getUTCFullYear() + "-" + L.pad(d.getUTCMonth() + 1, 2) + "-" + L.pad(d.getUTCDate(), 2);
    };
    L.SOON_DAYS = 60;
    L.OLD_DAYS = 365;
    /* "none" | "expired" | "soon" | "ok" plus the days left (negative once expired) */
    L.expiryState = function (expires, today, soonDays) {
        if (!expires) { return { state: "none", days: null }; }
        const days = L.daysBetween(today, expires);
        if (days < 0) { return { state: "expired", days: days }; }
        return { state: days <= (soonDays === undefined ? L.SOON_DAYS : soonDays) ? "soon" : "ok", days: days };
    };
    /* rotation reminder of an API key: last change + rotateEvery days */
    L.rotation = function (updated, rotateEvery, today) {
        if (!rotateEvery) { return { state: "none", due: null, days: null }; }
        const due = L.addDays(updated, rotateEvery);
        const days = L.daysBetween(today, due);
        return { state: days < 0 ? "overdue" : (days <= 30 ? "soon" : "ok"), due: due, days: days };
    };

    /* ---------- Password strength (zxcvbn-lite, entropy in bits) ---------- */
    const COMMON = ["password", "passw0rd", "admin", "administrator", "root", "123456", "12345678", "123456789", "qwerty", "azerty", "letmein", "welcome", "abc123",
        "iloveyou", "dragon", "monkey", "master", "login", "secret", "changeme", "default", "guest", "0000", "1234", "111111", "football", "sunshine", "princess"];
    L.COMMON = COMMON;
    const SEQ = ["abcdefghijklmnopqrstuvwxyz", "0123456789", "qwertyuiop", "asdfghjkl", "zxcvbnm", "azertyuiop", "qsdfghjklm"];

    function poolSize(text) {
        let pool = 0;
        if (/[a-z]/.test(text)) { pool += 26; }
        if (/[A-Z]/.test(text)) { pool += 26; }
        if (/[0-9]/.test(text)) { pool += 10; }
        if (/[ -/:-@[-`{-~]/.test(text)) { pool += 33; }
        if (/[^\x00-\x7f]/.test(text)) { pool += 32; }
        return pool || 1;
    }
    /* a "word": letters only, 3 to 9 long, with vowels (so "4v8Lp" or "Tz" are not words) */
    function isWord(token) {
        if (!/^[A-Za-z]{3,9}$/.test(token)) { return false; }
        const vowels = (token.match(/[aeiouyAEIOUY]/g) || []).length;
        return vowels / token.length >= 0.2 && !/[bcdfghjklmnpqrstvwxz]{4}/i.test(token);
    }
    function sequenceLoss(text) {
        const low = text.toLowerCase();
        let lost = 0;
        for (let i = 0; i + 2 < low.length; i += 1) {
            const tri = low.substr(i, 3);
            const rev = tri.split("").reverse().join("");
            if (SEQ.some(function (s) { return s.indexOf(tri) >= 0 || s.indexOf(rev) >= 0; })) { lost += 1; }
        }
        return lost;
    }
    L.entropyOf = function (password) {
        const text = String(password);
        if (!text) { return 0; }
        const tokens = text.split(/[-_ .]+/).filter(Boolean);
        let bits = 0;
        if (tokens.length > 1) {
            tokens.forEach(function (tok) { bits += isWord(tok) ? 12 : tok.length * Math.log2(poolSize(tok)); });
            bits += (tokens.length - 1) * 2;
        } else {
            bits = isWord(text) ? 12 + Math.max(0, text.length - 5) : text.length * Math.log2(poolSize(text));
        }
        const unique = new Set(text.split("")).size;
        if (unique / text.length < 0.5) { bits *= 0.6; }
        bits -= sequenceLoss(text) * 5;
        return Math.max(0, bits);
    };
    L.strength = function (password) {
        const text = String(password);
        const issues = [];
        let bits = L.entropyOf(text);
        const stripped = text.toLowerCase().replace(/[^a-z0-9]+$/g, "").replace(/\d+$/g, "");
        if (COMMON.indexOf(text.toLowerCase()) >= 0 || COMMON.indexOf(stripped) >= 0) { issues.push("common"); bits = Math.min(bits, 10); }
        if (text.length < 8) { issues.push("short"); }
        if (new Set(text.split("")).size / Math.max(1, text.length) < 0.5) { issues.push("repeats"); }
        if (sequenceLoss(text) > 0) { issues.push("sequence"); }
        if (text && !/[0-9]/.test(text) && !/[^A-Za-z]/.test(text)) { issues.push("letters_only"); }
        const score = bits < 28 ? 0 : bits < 40 ? 1 : bits < 60 ? 2 : bits < 80 ? 3 : 4;
        return { bits: Math.round(bits * 10) / 10, score: score, label: ["very_weak", "weak", "fair", "strong", "excellent"][score], issues: issues };
    };
    /* time to find the secret at `rate` guesses per second (offline attack): {unit, n} */
    L.crackTime = function (bits, rate) {
        const seconds = Math.pow(2, Math.max(0, bits - 1)) / (rate || 1e10);
        const steps = [["instant", 1], ["seconds", 60], ["minutes", 3600], ["hours", 86400], ["days", 86400 * 30], ["months", 86400 * 365], ["years", 86400 * 365 * 100], ["centuries", 86400 * 365 * 1e6]];
        if (seconds < 1) { return { unit: "instant", n: 0 }; }
        let prev = 1;
        for (let i = 1; i < steps.length; i += 1) {
            if (seconds < steps[i][1]) { return { unit: steps[i][0], n: Math.max(1, Math.round(seconds / prev)) }; }
            prev = steps[i][1];
        }
        return { unit: "forever", n: 0 };
    };

    /* ---------- Generators ---------- */
    L.SETS = { lower: "abcdefghijklmnopqrstuvwxyz", upper: "ABCDEFGHIJKLMNOPQRSTUVWXYZ", digits: "0123456789", symbols: "!@#$%^&*-_=+?.,:;~" };
    L.AMBIGUOUS = "O0oIl1|";
    L.CLASSES = ["lower", "upper", "digits", "symbols", "custom"];
    L.normalizePasswordOptions = function (opts) {
        const o = Object.assign({ length: 20, lower: true, upper: true, digits: true, symbols: true, custom: false, customSet: "", exclude: "", avoidAmbiguous: false, noRepeat: false }, opts || {});
        o.length = L.clamp(Math.round(Number(o.length) || 20), 4, 128);
        o.customSet = String(o.customSet || "");
        o.exclude = String(o.exclude || "");
        const min = {};
        L.CLASSES.forEach(function (k) {
            const n = o.min && o.min[k] !== undefined ? Number(o.min[k]) : 1;
            min[k] = L.clamp(Math.round(n) || 0, 0, 32);
        });
        o.min = min;
        if (!o.lower && !o.upper && !o.digits && !o.symbols && !(o.custom && o.customSet)) { o.lower = true; }
        return o;
    };
    /* the enabled classes [{key, chars, min}]: excluded (and ambiguous) characters removed, a character belongs to one class only */
    L.charClasses = function (opts) {
        const o = L.normalizePasswordOptions(opts);
        const banned = o.exclude + (o.avoidAmbiguous ? L.AMBIGUOUS : "");
        const seen = new Set();
        return L.CLASSES.filter(function (k) { return o[k]; }).map(function (k) {
            const source = k === "custom" ? Array.from(o.customSet).filter(function (c) { return c.trim() !== "" && c.length === 1; }) : L.SETS[k].split("");
            const chars = source.filter(function (c) {
                if (banned.indexOf(c) >= 0 || seen.has(c)) { return false; }
                seen.add(c);
                return true;
            }).join("");
            return { key: k, chars: chars, min: o.min[k] };
        }).filter(function (c) { return c.chars.length; });
    };
    /* the character sets of the options, as strings */
    L.charsets = function (opts) { return L.charClasses(opts).map(function (c) { return c.chars; }); };
    /* what will really be generated: {classes, pool, length, warnings: ["empty" | "min_raised" | "repeat_capped"]} */
    L.passwordPlan = function (opts) {
        const o = L.normalizePasswordOptions(opts);
        const warnings = [];
        const classes = L.charClasses(o).map(function (c) { return { key: c.key, chars: c.chars, min: o.noRepeat ? Math.min(c.min, c.chars.length) : c.min }; });
        const pool = classes.map(function (c) { return c.chars; }).join("");
        if (!pool) { return { classes: classes, pool: pool, length: 0, warnings: ["empty"] }; }
        let total = classes.reduce(function (n, c) { return n + c.min; }, 0);
        for (let i = 0; total > 128; i = (i + 1) % classes.length) {
            if (classes[i].min > 0) { classes[i].min -= 1; total -= 1; }
        }
        let length = o.length;
        if (total > length) { length = total; warnings.push("min_raised"); }
        if (o.noRepeat && length > pool.length) { length = pool.length; warnings.push("repeat_capped"); }
        return { classes: classes, pool: pool, length: length, warnings: warnings };
    };
    /* bits from the settings (the minimum counts are neglected) */
    L.passwordEntropy = function (opts) {
        const o = L.normalizePasswordOptions(opts);
        const plan = L.passwordPlan(o);
        let bits = 0;
        for (let i = 0; i < plan.length; i += 1) { bits += Math.log2(o.noRepeat ? plan.pool.length - i : plan.pool.length); }
        return Math.round(bits * 10) / 10;
    };
    function shuffle(list, rand) {
        for (let i = list.length - 1; i > 0; i -= 1) {
            const j = rand(i + 1);
            const t = list[i];
            list[i] = list[j];
            list[j] = t;
        }
        return list;
    }
    /* the minimum of every class first, the rest from the whole pool, then shuffled; "" when no character is left */
    L.generatePassword = function (opts, randInt) {
        const o = L.normalizePasswordOptions(opts);
        const rand = randInt || L.secureInt;
        const plan = L.passwordPlan(o);
        const out = [];
        const used = new Set();
        function take(chars) {
            const left = o.noRepeat ? Array.from(chars).filter(function (c) { return !used.has(c); }) : chars;
            const c = left[rand(left.length)];
            used.add(c);
            out.push(c);
        }
        plan.classes.forEach(function (cls) { for (let i = 0; i < cls.min && out.length < plan.length; i += 1) { take(cls.chars); } });
        while (out.length < plan.length) { take(plan.pool); }
        return shuffle(out, rand).join("");
    };

    L.WORDS = ("acid acre aged also arch area atom aunt avid away axle bake bald band bark barn base bath bead beam bean bear beef bell belt bend bike bird blow blue boat body " +
        "bold bolt bone book boot born bowl brew buck bulb bulk bump burn bush busy cabin cake calm camp cane cape card care cart cash cast cave cell chef chin chip city clam " +
        "clay clip clock cloud club coal coat code coil coin cold comb cook cool cope copy cord core corn cost cove crab crew crop crow cube cuff curl dale damp dare dark dash " +
        "data dawn deal dear deck deep deer desk dial dice diet dish dive dock dome door dose dove down draw drip drum duck dune dusk dust duty each earn east easy echo edge " +
        "epic even ever exam face fact fade fair fall farm fast fawn feed feel fern file film find fine fire firm fish five flag flat flax flew flip flow foam fold folk font " +
        "food foot fork form fort four fowl frog fuel full fund gale game gate gaze gear gift gild girl glad glow glue goat gold golf good gown grab gram gray grid grin grip " +
        "grow gulf gust hair half hall hand hare harp hawk hazy heal heap heat helm herb hero hide high hill hint hive hold hole home hood hook hope horn hose host huge hull " +
        "hunt hush idea inch iron isle jade jazz jolt jump jury just keen kelp kept kind king kite knit knot lake lamp land lane lark lava lawn lazy leaf lean lens lift lily " +
        "lime link lion list lock loft long loom lost loud love luck lump lure lynx").split(" ");
    L.SEPARATORS = ["-", ".", "_", " ", ""];
    L.normalizePassphraseOptions = function (opts) {
        const o = Object.assign({ words: 5, separator: "-", capitalize: false, number: false }, opts || {});
        o.words = L.clamp(Math.round(Number(o.words) || 5), 3, 12);
        if (L.SEPARATORS.indexOf(o.separator) < 0) { o.separator = "-"; }
        return o;
    };
    L.passphraseEntropy = function (opts) {
        const o = L.normalizePassphraseOptions(opts);
        return Math.round((o.words * Math.log2(L.WORDS.length) + (o.number ? Math.log2(100) : 0)) * 10) / 10;
    };
    L.generatePassphrase = function (opts, randInt) {
        const o = L.normalizePassphraseOptions(opts);
        const rand = randInt || L.secureInt;
        const words = [];
        for (let i = 0; i < o.words; i += 1) {
            const w = L.WORDS[rand(L.WORDS.length)];
            words.push(o.capitalize ? w.charAt(0).toUpperCase() + w.slice(1) : w);
        }
        let out = words.join(o.separator);
        if (o.number) { out += (o.separator === " " ? " " : o.separator) + rand(100); }
        return out;
    };

    /* ---------- PIN and pronounceable ---------- */
    L.normalizePinOptions = function (opts) {
        const o = Object.assign({ length: 6, noRepeat: false, noTrivial: true }, opts || {});
        o.length = L.clamp(Math.round(Number(o.length) || 6), 4, o.noRepeat ? 10 : 32);
        return o;
    };
    /* a run of three: 111, 123, 321 */
    L.isTrivialPin = function (pin) {
        for (let i = 0; i + 2 < pin.length; i += 1) {
            const a = Number(pin[i + 1]) - Number(pin[i]);
            if (a === Number(pin[i + 2]) - Number(pin[i + 1]) && Math.abs(a) <= 1) { return true; }
        }
        return false;
    };
    L.generatePin = function (opts, randInt) {
        const o = L.normalizePinOptions(opts);
        const rand = randInt || L.secureInt;
        let pin = "";
        for (let tries = 0; tries < 200; tries += 1) {
            const digits = "0123456789".split("");
            pin = "";
            for (let i = 0; i < o.length; i += 1) {
                const at = rand(digits.length);
                pin += digits[at];
                if (o.noRepeat) { digits.splice(at, 1); }
            }
            if (!o.noTrivial || !L.isTrivialPin(pin)) { break; }
        }
        return pin;
    };
    L.pinEntropy = function (opts) {
        const o = L.normalizePinOptions(opts);
        let bits = 0;
        for (let i = 0; i < o.length; i += 1) { bits += Math.log2(o.noRepeat ? 10 - i : 10); }
        return Math.round(bits * 10) / 10;
    };
    L.CONSONANTS = "bdfghjklmnprstvz";
    L.VOWELS = "aeiou";
    L.normalizePronounceableOptions = function (opts) {
        const o = Object.assign({ length: 14, capitalize: true, digits: 2 }, opts || {});
        o.length = L.clamp(Math.round(Number(o.length) || 14), 4, 128);
        o.digits = L.clamp(Math.round(Number(o.digits) || 0), 0, Math.min(8, o.length - 4));
        return o;
    };
    /* consonant / vowel in turn, then the digits */
    L.generatePronounceable = function (opts, randInt) {
        const o = L.normalizePronounceableOptions(opts);
        const rand = randInt || L.secureInt;
        let out = "";
        for (let i = 0; i < o.length - o.digits; i += 1) {
            const set = i % 2 === 0 ? L.CONSONANTS : L.VOWELS;
            out += set[rand(set.length)];
        }
        if (o.capitalize) { out = out.charAt(0).toUpperCase() + out.slice(1); }
        for (let i = 0; i < o.digits; i += 1) { out += String(rand(10)); }
        return out;
    };
    L.pronounceableEntropy = function (opts) {
        const o = L.normalizePronounceableOptions(opts);
        const letters = o.length - o.digits;
        return Math.round((Math.ceil(letters / 2) * Math.log2(L.CONSONANTS.length) + Math.floor(letters / 2) * Math.log2(L.VOWELS.length) + o.digits * Math.log2(10)) * 10) / 10;
    };

    /* ---------- One entry point for the four modes ---------- */
    L.GEN_MODES = ["password", "passphrase", "pronounceable", "pin"];
    L.generate = function (mode, opts, randInt) {
        const fn = { password: L.generatePassword, passphrase: L.generatePassphrase, pronounceable: L.generatePronounceable, pin: L.generatePin }[mode] || L.generatePassword;
        return fn(opts, randInt);
    };
    L.generatorEntropy = function (mode, opts) {
        const fn = { password: L.passwordEntropy, passphrase: L.passphraseEntropy, pronounceable: L.pronounceableEntropy, pin: L.pinEntropy }[mode] || L.passwordEntropy;
        return fn(opts);
    };
    /* guesses per second of the three attack scenarios */
    L.CRACK_RATES = [{ id: "online", rate: 100 }, { id: "slow", rate: 1e4 }, { id: "fast", rate: 1e10 }];
    /* "options" holds only what differs from the defaults */
    L.PRESETS = [
        { id: "default", mode: "password", options: {} },
        { id: "strong", mode: "password", options: { length: 32, avoidAmbiguous: true, min: { lower: 2, upper: 2, digits: 2, symbols: 2 } } },
        { id: "max", mode: "password", options: { length: 64 } },
        { id: "typable", mode: "password", options: { length: 24, symbols: false, avoidAmbiguous: true } },
        { id: "legacy", mode: "password", options: { length: 12, symbols: false } },
        { id: "phrase", mode: "passphrase", options: { words: 6, capitalize: true, number: true } },
        { id: "speak", mode: "pronounceable", options: { length: 16 } },
        { id: "pin", mode: "pin", options: { length: 6 } },
    ];

    /* ---------- Fake TOTP: deterministic from the seed and the time step (NOT RFC 6238) ---------- */
    function mix(seedBytes, step, salt) {
        let x = (L.hash(seedBytes, 2166136261 ^ salt) ^ Math.imul(step >>> 0, 0x9E3779B1)) >>> 0;
        x ^= x >>> 16; x = Math.imul(x, 0x85ebca6b) >>> 0;
        x ^= x >>> 13; x = Math.imul(x, 0xc2b2ae35) >>> 0;
        x ^= x >>> 16;
        return x >>> 0;
    }
    /* totp(seed, timeMs, {digits, period}) -> {code, step, remaining (s), fraction (0..1 elapsed)} */
    L.totp = function (seed, timeMs, opts) {
        const o = Object.assign({ digits: 6, period: 30 }, opts || {});
        const bytes = L.toBytes(seed);
        const sec = Math.floor(timeMs / 1000);
        const step = Math.floor(sec / o.period);
        const a = mix(bytes, step, 1);
        const b = mix(bytes, step, 2);
        const code = o.digits >= 8 ? L.pad(a % 10000, 4) + L.pad(b % 10000, 4) : L.pad(a % 1000000, 6);
        const into = (timeMs / 1000) - step * o.period;
        return { code: code, step: step, remaining: Math.max(0, Math.ceil(o.period - into)), fraction: L.clamp(into / o.period, 0, 1) };
    };
    L.groupCode = function (code) { const half = Math.ceil(code.length / 2); return code.slice(0, half) + " " + code.slice(half); };

    /* ---------- Cards ---------- */
    L.luhn = function (number) {
        const digits = String(number).replace(/\D/g, "");
        if (digits.length < 12) { return false; }
        let sum = 0;
        for (let i = 0; i < digits.length; i += 1) {
            let d = Number(digits[digits.length - 1 - i]);
            if (i % 2 === 1) { d *= 2; if (d > 9) { d -= 9; } }
            sum += d;
        }
        return sum % 10 === 0;
    };
    L.cardBrand = function (number) {
        const d = String(number).replace(/\D/g, "");
        if (/^4/.test(d)) { return "Visa"; }
        if (/^(5[1-5]|2[2-7])/.test(d)) { return "Mastercard"; }
        if (/^3[47]/.test(d)) { return "Amex"; }
        return "Card";
    };
    L.groupCard = function (number) {
        const d = String(number).replace(/\D/g, "");
        return /^3[47]/.test(d) ? [d.slice(0, 4), d.slice(4, 10), d.slice(10)].join(" ").trim() : (d.match(/.{1,4}/g) || []).join(" ");
    };

    /* ---------- Key art: SSH "randomart" (drunken bishop) and a QR-like matrix ---------- */
    L.randomart = function (seed, width, height) {
        const W = width || 17;
        const H = height || 9;
        const rnd = L.rng(String(seed));
        const bytes = [];
        for (let i = 0; i < 16; i += 1) { bytes.push(Math.floor(rnd() * 256)); }
        const field = [];
        for (let y = 0; y < H; y += 1) { field.push(new Array(W).fill(0)); }
        let x = Math.floor(W / 2);
        let y = Math.floor(H / 2);
        const sx = x;
        const sy = y;
        bytes.forEach(function (byte) {
            for (let k = 0; k < 4; k += 1) {
                const bits = (byte >> (k * 2)) & 3;
                x = L.clamp(x + ((bits & 1) ? 1 : -1), 0, W - 1);
                y = L.clamp(y + ((bits & 2) ? 1 : -1), 0, H - 1);
                field[y][x] += 1;
            }
        });
        const chars = " .o+=*BOX@%&#/^";
        const rows = field.map(function (row, ry) {
            return row.map(function (n, rx) {
                if (rx === x && ry === y) { return "E"; }
                if (rx === sx && ry === sy) { return "S"; }
                return chars[Math.min(n, chars.length - 1)];
            }).join("");
        });
        return rows;
    };
    /* QR-like matrix (NOT a decodable QR code): 3 finder squares, a timing line, then pseudo-random modules from the data */
    L.qrLike = function (data, size) {
        const n = size || 25;
        const rnd = L.rng(L.hash(data));
        const m = [];
        for (let r = 0; r < n; r += 1) { m.push(new Array(n).fill(false)); }
        const reserved = function (r, c) { return (r < 8 && c < 8) || (r < 8 && c >= n - 8) || (r >= n - 8 && c < 8); };
        for (let r = 0; r < n; r += 1) { for (let c = 0; c < n; c += 1) { if (!reserved(r, c)) { m[r][c] = rnd() < 0.5; } } }
        [[0, 0], [0, n - 7], [n - 7, 0]].forEach(function (o) {
            for (let r = 0; r < 7; r += 1) {
                for (let c = 0; c < 7; c += 1) {
                    const ring = Math.max(Math.abs(r - 3), Math.abs(c - 3));
                    m[o[0] + r][o[1] + c] = ring !== 2;
                }
            }
        });
        for (let i = 8; i < n - 8; i += 1) { m[6][i] = i % 2 === 0; m[i][6] = i % 2 === 0; }
        return m;
    };

    /* ---------- Reuse and audit ---------- */
    /* items: [{id, sig}] ; returns groups of 2+ different entries sharing the same signature */
    L.findReuse = function (items) {
        const bySig = {};
        items.forEach(function (it) { if (it.sig) { (bySig[it.sig] = bySig[it.sig] || []).push(it.id); } });
        return Object.keys(bySig).filter(function (k) { return bySig[k].length > 1; }).map(function (k) { return { sig: k, ids: bySig[k] }; });
    };
    /* items: [{id, type, title, updated, expires, rotateEvery, pw: {score, bits, sig} | null}] */
    L.audit = function (items, today) {
        const out = { weak: [], reused: [], old: [], expired: [], soon: [], rotation: [], groups: [], score: 100, checked: 0, atRisk: 0 };
        out.groups = L.findReuse(items.filter(function (it) { return it.pw; }).map(function (it) { return { id: it.id, sig: it.pw.sig }; }));
        const reusedIds = {};
        out.groups.forEach(function (g) { g.ids.forEach(function (id) { reusedIds[id] = g.sig; }); });
        items.forEach(function (it) {
            if (it.pw) {
                out.checked += 1;
                if (it.pw.score <= 1) { out.weak.push({ id: it.id, bits: it.pw.bits, score: it.pw.score }); }
                if (reusedIds[it.id]) { out.reused.push({ id: it.id, sig: reusedIds[it.id] }); }
                const age = L.daysBetween(it.updated, today);
                if (age > L.OLD_DAYS) { out.old.push({ id: it.id, days: age }); }
            }
            const ex = L.expiryState(it.expires, today);
            if (ex.state === "expired") { out.expired.push({ id: it.id, days: ex.days }); }
            if (ex.state === "soon") { out.soon.push({ id: it.id, days: ex.days }); }
            const rot = L.rotation(it.updated, it.rotateEvery, today);
            if (rot.state === "overdue") { out.rotation.push({ id: it.id, due: rot.due, days: rot.days }); }
        });
        const risky = {};
        out.weak.concat(out.reused, out.old).forEach(function (it) { risky[it.id] = true; });
        out.atRisk = Object.keys(risky).length; // distinct password entries with at least one issue (always <= checked)
        const penalty = out.weak.length * 8 + out.reused.length * 6 + out.old.length * 3 + out.expired.length * 10 + out.soon.length * 3 + out.rotation.length * 5;
        out.score = L.clamp(100 - penalty, 0, 100);
        return out;
    };

    /* ---------- Import helpers ---------- */
    const CSV_ALIASES = {
        title: ["name", "title", "account", "entry", "label"],
        url: ["url", "uri", "site", "website", "login_uri", "web site", "web"],
        login: ["username", "user", "login", "login_username", "email", "user name"],
        password: ["password", "pass", "login_password", "pwd", "passphrase"],
        notes: ["notes", "note", "comments", "comment", "extra"],
        folder: ["folder", "group", "grouping", "path", "category"],
        tags: ["tags", "tag", "labels"],
        totp: ["totp", "otp", "login_totp", "authenticator", "2fa"],
        type: ["type", "kind"],
    };
    L.CSV_TARGETS = ["title", "url", "login", "password", "notes", "folder", "tags", "totp", "type", "ignore"];
    /* guess the target of every CSV header; a target is used once (the first column wins) */
    L.csvGuess = function (headers) {
        const used = {};
        return headers.map(function (head) {
            const key = String(head).trim().toLowerCase();
            const hit = Object.keys(CSV_ALIASES).filter(function (t) { return CSV_ALIASES[t].indexOf(key) >= 0 && !used[t]; })[0];
            if (hit) { used[hit] = true; return hit; }
            return "ignore";
        });
    };
    L.hostOf = function (url) {
        return String(url || "").toLowerCase().replace(/^[a-z]+:\/\//, "").replace(/^www\./, "").split(/[/?#]/)[0];
    };
    function norm(text) { return String(text || "").toLowerCase().replace(/[^a-z0-9]+/g, " ").trim(); }
    /* incoming: [{title, login, url}] against existing: [{id, title, user, url}] -> [{dupOf: id | null, reason}] */
    L.findDuplicates = function (incoming, existing) {
        return incoming.map(function (inc) {
            const host = L.hostOf(inc.url);
            const login = norm(inc.login);
            const hit = existing.filter(function (ex) {
                return (host && L.hostOf(ex.url) === host && norm(ex.user) === login) || (norm(ex.title) === norm(inc.title) && norm(ex.user) === login);
            })[0];
            if (!hit) { return { dupOf: null, reason: null }; }
            return { dupOf: hit.id, reason: host && L.hostOf(hit.url) === host ? "site_login" : "title" };
        });
    };

    /* ---------- Export formats and policy ---------- */
    /* clear = readable by whoever opens the file; real = the POC writes it for real (text, with placeholders instead of secrets).
       1PUX is a zip of clear JSON: it has no encryption of its own */
    L.EXPORT_FORMATS = [
        { id: "kdbx", ext: "kdbx", clear: false, real: false }, { id: "bitwarden-enc", ext: "json", clear: false, real: false },
        { id: "bitwarden-json", ext: "json", clear: true, real: true }, { id: "1pux", ext: "1pux", clear: true, real: false },
        { id: "proton", ext: "json", clear: true, real: true }, { id: "csv", ext: "csv", clear: true, real: true },
        { id: "xnote", ext: "xnote", clear: false, real: false },
    ];
    /* a clear-text export is a danger (two confirmations); on a sensitive base it only leaves inside a password-protected export
       (decrypted data never goes to disk) */
    L.exportPolicy = function (formatId, flags) {
        const f = L.EXPORT_FORMATS.filter(function (x) { return x.id === formatId; })[0];
        if (!f) { return { allowed: false, clear: false, confirmations: 0, password: false }; }
        if (!f.clear) { return { allowed: true, clear: false, confirmations: 1, password: false }; }
        const sensitive = !!(flags && flags.sensitive);
        return { allowed: true, clear: true, confirmations: sensitive ? 0 : 2, password: sensitive };
    };

    /* ---------- The text of the readable formats ---------- */
    /* the real shape of each file, NEVER a secret value: this placeholder stands for every password */
    L.NO_SECRET = "(secret not exported by the POC)";
    L.csvLine = function (cells) { return cells.map(function (c) { return "\"" + String(c === undefined || c === null ? "" : c).replace(/"/g, "\"\"") + "\""; }).join(",") + "\n"; };
    /* rows = [{title, type, folder, url, user, note, favorite}] -> the file text, null for a format the POC does not write */
    L.exportText = function (formatId, rows) {
        const isLogin = function (r) { return !!(r.url || r.user); };
        const json = function (value) { return JSON.stringify(value, null, 2) + "\n"; };
        if (formatId === "csv") {
            return [["folder", "type", "title", "url", "username", "password", "notes"]].concat(rows.map(function (r) {
                return [r.folder, r.type, r.title, r.url, r.user, L.NO_SECRET, r.note];
            })).map(L.csvLine).join("");
        }
        if (formatId === "bitwarden-json") {
            const folders = [];
            rows.forEach(function (r) { if (r.folder && folders.indexOf(r.folder) < 0) { folders.push(r.folder); } });
            return json({ encrypted: false, folders: folders.map(function (name, i) { return { id: "folder-" + (i + 1), name: name }; }), items: rows.map(function (r, i) {
                const item = { id: "item-" + (i + 1), folderId: r.folder ? "folder-" + (folders.indexOf(r.folder) + 1) : null, type: isLogin(r) ? 1 : 2, name: r.title, notes: r.note || null, favorite: !!r.favorite };
                if (isLogin(r)) { item.login = { uris: r.url ? [{ uri: r.url }] : [], username: r.user || null, password: L.NO_SECRET }; } else { item.secureNote = { type: 0 }; }
                return item;
            }) });
        }
        if (formatId === "proton") {
            return json({ version: "poc-demo", encrypted: false, vaults: { "vault-1": { name: "Personal", items: rows.map(function (r, i) {
                return { itemId: "item-" + (i + 1), data: { type: isLogin(r) ? "login" : "note", metadata: { name: r.title, note: r.note || "" },
                    content: isLogin(r) ? { itemUsername: r.user || "", password: L.NO_SECRET, urls: r.url ? [r.url] : [] } : {} } };
            }) } } });
        }
        return null;
    };

    /* ---------- Search documents: titles, sites, logins and tags only, NEVER a secret value ---------- */
    L.searchDocs = function (entries, folders, helpers) {
        return entries.map(function (e) {
            const folder = folders.filter(function (x) { return x.id === e.folder; })[0];
            const host = L.hostOf(e.url);
            return {
                id: "entry:" + e.id, section: "entries", title: e.title, tags: e.tags.concat([e.type]), route: helpers.href(e.id), icon: helpers.icon(e.type),
                meta: helpers.typeLabel(e.type) + (folder ? " · " + helpers.pick(folder.name) : ""),
                fields: { alias: (e.user || "") + " " + host, subtitle: helpers.typeLabel(e.type) },
            };
        });
    };

    if (typeof window !== "undefined" && window.XN) { window.XN.vaultLogic = L; }
    if (typeof module !== "undefined" && module.exports) { module.exports = L; }
})();
