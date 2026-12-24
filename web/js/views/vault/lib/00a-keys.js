/* xnote POC - Vault key material: encoders, random tokens, entropy mixing, hashes (and chains of hashes) and SSH key pairs.
   DOM-free, loads in the browser (window.XN.vaultKeys) and in node (tests/vault/keys.test.js). Every function takes the WebCrypto
   object as its last argument (default: the global one).
   REAL when crypto.subtle has the algorithm: SHA-256/384/512, HKDF-SHA-512, Ed25519, RSA, ECDSA P-256, the OpenSSH formats.
   SIMULATED (flagged {simulated: true}): SHA3, BLAKE2b, BLAKE3, and anything the browser cannot do. */
(function () {
    "use strict";

    const K = {};
    const HKDF_CHUNK = 64 * 200; // under the 255 blocks of HKDF-SHA-512
    const RANDOM_CHUNK = 65536;  // limit of one getRandomValues call

    function webcrypto(c) { return c !== undefined ? c : (typeof crypto !== "undefined" ? crypto : null); }
    function utf8(text) { return new TextEncoder().encode(String(text)); }

    /* ---------- Bytes and encoders ---------- */
    K.concat = function (parts) {
        const out = new Uint8Array(parts.reduce(function (n, p) { return n + p.length; }, 0));
        let at = 0;
        parts.forEach(function (p) { out.set(p, at); at += p.length; });
        return out;
    };
    K.wipe = function (bytes) { if (bytes && bytes.fill) { bytes.fill(0); } };
    K.hex = function (bytes) { return Array.prototype.map.call(bytes, function (b) { return (b < 16 ? "0" : "") + b.toString(16); }).join(""); };
    /* RFC 4648 base32 / base64 / base64url */
    function baseN(bytes, alphabet, width, group, padded) {
        let out = "";
        let acc = 0;
        let bits = 0;
        for (let i = 0; i < bytes.length; i += 1) {
            acc = ((acc << 8) | bytes[i]) & 0xffffff;
            bits += 8;
            while (bits >= width) { bits -= width; out += alphabet[(acc >> bits) & ((1 << width) - 1)]; }
        }
        if (bits) { out += alphabet[(acc << (width - bits)) & ((1 << width) - 1)]; }
        while (padded && out.length % group) { out += "="; }
        return out;
    }
    const B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    K.base64 = function (bytes, unpadded) { return baseN(bytes, B64, 6, 4, !unpadded); };
    K.base32 = function (bytes) { return baseN(bytes, "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567", 5, 8, true); };
    K.fromBase64 = function (text) {
        const clean = String(text).replace(/-/g, "+").replace(/_/g, "/").replace(/[^A-Za-z0-9+/]/g, "");
        const out = new Uint8Array(Math.floor(clean.length * 6 / 8));
        let acc = 0;
        let bits = 0;
        let at = 0;
        for (let i = 0; i < clean.length; i += 1) {
            acc = ((acc << 6) | B64.indexOf(clean[i])) & 0xffffff;
            bits += 6;
            if (bits >= 8) { bits -= 8; out[at] = (acc >> bits) & 255; at += 1; }
        }
        return out;
    };
    K.FORMATS = ["hex", "base64", "base32"];
    K.encode = function (bytes, format) { return format === "base64" ? K.base64(bytes) : (format === "base32" ? K.base32(bytes) : K.hex(bytes)); };

    /* ---------- Random: the OS CSPRNG, optionally mixed with extra sources (never replaced by them) ---------- */
    K.random = function (n, c) {
        const api = webcrypto(c);
        const out = new Uint8Array(n);
        for (let at = 0; at < n; at += RANDOM_CHUNK) { api.getRandomValues(out.subarray(at, Math.min(n, at + RANDOM_CHUNK))); }
        return out;
    };
    /* out = CSPRNG(n) XOR HKDF-SHA-512(ikm = CSPRNG(64) || SHA-512(extra), salt = CSPRNG(64)): even a hostile `extra` cannot
       make the result weaker than the first CSPRNG draw. Without crypto.subtle: the plain CSPRNG, {mixed: false}. */
    K.mix = function (n, extra, c) {
        const api = webcrypto(c);
        const out = K.random(n, api);
        if (!api.subtle) { return Promise.resolve({ bytes: out, mixed: false }); }
        const salt = K.random(64, api);
        return api.subtle.digest("SHA-512", extra).then(function (summary) {
            const ikm = K.concat([K.random(64, api), new Uint8Array(summary)]);
            return api.subtle.importKey("raw", ikm, "HKDF", false, ["deriveBits"]).then(function (key) {
                K.wipe(ikm);
                const chunks = [];
                for (let at = 0; at < n; at += HKDF_CHUNK) {
                    chunks.push(api.subtle.deriveBits({ name: "HKDF", hash: "SHA-512", salt: salt, info: utf8("xnote entropy mix v1 " + at) }, key, Math.min(HKDF_CHUNK, n - at) * 8));
                }
                return Promise.all(chunks);
            });
        }).then(function (chunks) {
            const stream = K.concat(chunks.map(function (b) { return new Uint8Array(b); }));
            for (let i = 0; i < n; i += 1) { out[i] ^= stream[i]; }
            K.wipe(stream);
            return { bytes: out, mixed: true };
        });
    };
    /* an unbiased integer source over a prepared byte pool; `fallback(n)` once the pool is used up */
    K.poolInt = function (pool, fallback) {
        let at = 0;
        return function (n) {
            const limit = Math.floor(4294967296 / n) * n;
            while (at + 4 <= pool.length) {
                const v = pool[at] * 16777216 + pool[at + 1] * 65536 + pool[at + 2] * 256 + pool[at + 3];
                at += 4;
                if (v < limit) { return v % n; }
            }
            return fallback(n);
        };
    };

    /* ---------- Hashes ---------- */
    K.HASHES = [
        { id: "sha256", name: "SHA-256", size: 32, subtle: "SHA-256" },
        { id: "sha384", name: "SHA-384", size: 48, subtle: "SHA-384" },
        { id: "sha512", name: "SHA-512", size: 64, subtle: "SHA-512" },
        { id: "sha3-256", name: "SHA3-256", size: 32 },
        { id: "sha3-512", name: "SHA3-512", size: 64 },
        { id: "blake2b", name: "BLAKE2b-512", size: 64 },
        { id: "blake3", name: "BLAKE3", size: 32 },
    ];
    K.hashInfo = function (id) { return K.HASHES.filter(function (x) { return x.id === id; })[0] || K.HASHES[0]; };
    K.isReal = function (id, c) { const api = webcrypto(c); return !!(K.hashInfo(id).subtle && api && api.subtle); };
    /* a deterministic stand-in of the right size: NOT the algorithm it is named after */
    function fakeBytes(label, data, size) {
        const out = new Uint8Array(size);
        let x = 2166136261;
        const feed = function (b) { x = Math.imul(x ^ b, 16777619) >>> 0; };
        utf8(label).forEach(feed);
        data.forEach(feed);
        for (let i = 0; i < size; i += 1) { feed(i & 255); out[i] = (x ^ (x >>> 11)) & 255; }
        return out;
    }
    K.digest = function (id, data, c) {
        const api = webcrypto(c);
        const info = K.hashInfo(id);
        if (K.isReal(id, api)) {
            return api.subtle.digest(info.subtle, data).then(function (buf) { return { bytes: new Uint8Array(buf), simulated: false }; });
        }
        if (!api || !api.subtle) { return Promise.resolve({ bytes: fakeBytes(info.id, data, info.size), simulated: true }); }
        return api.subtle.digest("SHA-512", K.concat([utf8("xnote-simulated:" + info.id + ":"), data])).then(function (buf) {
            return { bytes: new Uint8Array(buf).slice(0, info.size), simulated: true };
        });
    };
    /* each step hashes the raw digest of the previous one; simulated as soon as one step is */
    K.chain = function (ids, data, c) {
        const steps = [];
        return ids.reduce(function (previous, id) {
            return previous.then(function (input) {
                return K.digest(id, input, c).then(function (r) { steps.push({ id: id, simulated: r.simulated }); return r.bytes; });
            });
        }, Promise.resolve(data)).then(function (bytes) {
            return { bytes: bytes, steps: steps, simulated: steps.some(function (s) { return s.simulated; }) };
        });
    };

    /* ---------- SSH key pairs ---------- */
    K.SSH = [
        { id: "ed25519", name: "Ed25519", wire: "ssh-ed25519", entryType: "ed25519", bits: 128, gen: { name: "Ed25519" } },
        { id: "rsa3072", name: "RSA 3072", wire: "ssh-rsa", entryType: "rsa-3072", bits: 128, modulus: 3072 },
        { id: "rsa4096", name: "RSA 4096", wire: "ssh-rsa", entryType: "rsa-4096", bits: 152, modulus: 4096 },
        { id: "ecdsa256", name: "ECDSA P-256", wire: "ecdsa-sha2-nistp256", entryType: "ecdsa-p256", bits: 128, gen: { name: "ECDSA", namedCurve: "P-256" } },
    ];
    K.sshInfo = function (id) { return K.SSH.filter(function (x) { return x.id === id; })[0] || K.SSH[0]; };

    function u32(n) { return new Uint8Array([(n >>> 24) & 255, (n >>> 16) & 255, (n >>> 8) & 255, n & 255]); }
    function str(value) {
        const bytes = typeof value === "string" ? utf8(value) : value;
        return K.concat([u32(bytes.length), bytes]);
    }
    /* a positive big integer: no leading zero, except the one that keeps the sign bit clear */
    function mpint(bytes) {
        let from = 0;
        while (from < bytes.length - 1 && bytes[from] === 0) { from += 1; }
        const body = bytes.subarray(from);
        return str(body[0] & 128 ? K.concat([new Uint8Array(1), body]) : body);
    }
    /* {pub: public key blob, priv: the algorithm part of the OpenSSH private section} from a JWK */
    function wire(info, jwk) {
        const b = function (key) { return K.fromBase64(jwk[key]); };
        if (info.wire === "ssh-ed25519") {
            const pub = b("x");
            return { pub: K.concat([str(info.wire), str(pub)]), priv: K.concat([str(info.wire), str(pub), str(K.concat([b("d"), pub]))]) };
        }
        if (info.wire === "ssh-rsa") {
            return {
                pub: K.concat([str(info.wire), mpint(b("e")), mpint(b("n"))]),
                priv: K.concat([str(info.wire), mpint(b("n")), mpint(b("e")), mpint(b("d")), mpint(b("qi")), mpint(b("p")), mpint(b("q"))]),
            };
        }
        const point = K.concat([new Uint8Array([4]), b("x"), b("y")]);
        return {
            pub: K.concat([str(info.wire), str("nistp256"), str(point)]),
            priv: K.concat([str(info.wire), str("nistp256"), str(point), mpint(b("d"))]),
        };
    }
    function simulatedPair(info, api) {
        const part = function (n) { return K.random(n, api); };
        const jwk = {};
        const put = function (key, n) { jwk[key] = K.base64(part(n), true); };
        if (info.modulus) { ["n", "d"].forEach(function (k) { put(k, info.modulus / 8); }); ["p", "q", "qi"].forEach(function (k) { put(k, info.modulus / 16); }); jwk.e = "AQAB"; }
        else { ["x", "y", "d"].forEach(function (k) { put(k, 32); }); }
        const w = wire(info, jwk);
        return { alg: info.id, simulated: true, pub: w.pub, priv: null, check: part(4) };
    }
    /* a new key pair; the caller wipes it with K.sshWipe */
    K.sshGenerate = function (id, c) {
        const api = webcrypto(c);
        const info = K.sshInfo(id);
        if (!api.subtle || !api.subtle.generateKey) { return Promise.resolve(simulatedPair(info, api)); }
        const params = info.modulus ? { name: "RSASSA-PKCS1-v1_5", modulusLength: info.modulus, publicExponent: new Uint8Array([1, 0, 1]), hash: "SHA-256" } : info.gen;
        return Promise.resolve().then(function () { return api.subtle.generateKey(params, true, ["sign", "verify"]); })
            .then(function (pair) { return api.subtle.exportKey("jwk", pair.privateKey); })
            .then(function (jwk) {
                const w = wire(info, jwk);
                return { alg: info.id, simulated: false, pub: w.pub, priv: w.priv, check: K.random(4, api) };
            }, function () { return simulatedPair(info, api); });
    };
    K.sshWipe = function (m) { if (m) { K.wipe(m.pub); K.wipe(m.priv); K.wipe(m.check); } };
    K.sshComment = function (text) { return String(text || "").replace(/[\u0000-\u001f\u007f]+/g, " ").trim().slice(0, 64); };
    K.sshPublicLine = function (m, comment) {
        if (m.server) { return m.publicLine; } // made by the server, comment included
        const tail = K.sshComment(comment);
        return K.sshInfo(m.alg).wire + " " + K.base64(m.pub) + (tail ? " " + tail : "");
    };
    function armor(body) { return "-----BEGIN OPENSSH PRIVATE KEY-----\n" + body + "\n-----END OPENSSH PRIVATE KEY-----\n"; }
    /* the openssh-key-v1 file, without passphrase */
    K.sshPrivateText = function (m, comment) {
        if (m.server) { return m.privateText; } // encrypted with the passphrase
        if (!m.priv) { return armor("(simulated placeholder: this browser cannot generate this key type)"); }
        const head = K.concat([m.check, m.check, m.priv, str(K.sshComment(comment))]);
        const padding = new Uint8Array((8 - head.length % 8) % 8).map(function (x, i) { return i + 1; });
        const section = K.concat([head, padding]);
        const file = K.concat([utf8("openssh-key-v1\0"), str("none"), str("none"), str(""), u32(1), str(m.pub), str(section)]);
        const text = armor(K.base64(file).replace(/(.{70})(?=.)/g, "$1\n"));
        [head, section, file].forEach(K.wipe);
        return text;
    };
    /* "SHA256:..." as printed by ssh-keygen -l */
    K.sshFingerprint = function (m, c) {
        return K.digest("sha256", m.pub, c).then(function (r) { return "SHA256:" + K.base64(r.bytes, true); });
    };

    if (typeof window !== "undefined" && window.XN) { window.XN.vaultKeys = K; }
    if (typeof module !== "undefined" && module.exports) { module.exports = K; }
})();
