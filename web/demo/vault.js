/* xnote POC - FAKE DATA of the Vault demo base ("Personal Vault"). Everything is invented and every secret is an obvious
   placeholder: example domains, test card numbers, the public "abandon ... about" test mnemonic, TOTP seeds that open nothing.
   Documented in ARCHITECTURE.md ("Fake data"). The Vault search provider (js/views/vault/lib/02-model.js) indexes titles, sites, logins and tags only, never a secret.

   Shape: {base, entries[], folders[], typeIcon}
     entry {id, type, title, folder, tags[], favorite?, created, updated, expires?, strength?, user?, url?,
            fields:[{key, label:{en,fr}, value, secret?}], totp?:{secret, digits, period, algo, issuer}, notes?:{en,fr}, noteHidden?,
            attachments?:[{name, size}]}
     type: account | totp | apikey | document | ssh | gpg | seed | card | wifi | note
     apikey extras: service, rotateEvery (days), lastUse (iso date)
   Routes for the Vault screens: #/vault/entry/<id>, #/vault/generator, #/vault/audit, ... */
(function () {
    "use strict";

    const XN = window.XN;
    const L = function (en, fr) { return { en: en, fr: fr }; };
    function f(key, en, fr, value, secret) { return { key: key, label: L(en, fr), value: value, secret: !!secret }; }
    const PW = L("Password", "Mot de passe");

    const folders = [
        { id: "accounts", name: L("Accounts", "Comptes") }, { id: "dev", name: L("Development", "Développement") }, { id: "finance", name: L("Finance", "Finances") },
        { id: "identity", name: L("Identity and documents", "Identité et documents") }, { id: "home", name: L("Home and devices", "Maison et appareils") }, { id: "crypto", name: L("Crypto", "Crypto") },
    ];

    const entries = [
        /* ----- accounts ----- */
        { id: "acc-mail", attachments: [{ name: "recovery-codes.pdf", size: 48213 }, { name: "security-questions.txt", size: 1180 }], type: "account", title: "Mailbox (main)", folder: "accounts", tags: ["mail", "important"], favorite: true, created: "2019-02-11", updated: "2026-09-14", strength: 4, user: "alex.demo@example.org", url: "https://mail.example.org",
            fields: [f("password", "Password", "Mot de passe", "Demo-Only-9f3K!x2Qm7", true), f("recovery", "Recovery email", "E-mail de secours", "recovery.demo@example.net"), f("recovery_codes", "Recovery codes", "Codes de secours", "mail-1111 mail-2222 mail-3333 mail-4444 mail-5555 mail-6666", true)], totp: { secret: "JBSWY3DPEHPK3PXP", digits: 6, period: 30, algo: "SHA1", issuer: "Example Mail" },
            notes: L("Main mailbox. The recovery address is checked every quarter.", "Boîte principale. L'adresse de secours est vérifiée chaque trimestre.") },
        { id: "acc-bank", type: "account", title: "Online bank", folder: "finance", tags: ["bank", "important"], favorite: true, created: "2018-05-02", updated: "2026-10-01", strength: 5, user: "client-4471-demo", url: "https://bank.example.com",
            fields: [f("password", "Password", "Mot de passe", "Fake-Bank-Pass-7731#Zq", true), f("pin", "Phone PIN", "Code téléphone", "0000", true), f("recovery_codes", "Recovery codes", "Codes de secours", "bank-7001 bank-7002 bank-7003 bank-7004", true)], totp: { secret: "GEZDGNBVGY3TQOJQ", digits: 6, period: 30, algo: "SHA1", issuer: "Example Bank" },
            notes: L("Never open from a link in a message.", "Ne jamais ouvrir depuis un lien reçu par message.") },
        { id: "acc-social", type: "account", title: "Social network", folder: "accounts", tags: ["social"], created: "2020-03-19", updated: "2025-12-12", strength: 2, user: "alexdemo", url: "https://social.example.com",
            fields: [f("password", "Password", "Mot de passe", "password123", true)],
            notes: L("Weak and reused password: change it.", "Mot de passe faible et réutilisé : à changer.") },
        { id: "acc-shop", type: "account", title: "Online shop", folder: "accounts", tags: ["shopping"], created: "2021-11-05", updated: "2026-02-08", strength: 3, user: "alex.demo@example.org", url: "https://shop.example.com",
            fields: [f("password", "Password", "Mot de passe", "Demo-Only-9f3K!x2Qm7", true)],
            notes: L("Same password as the main mailbox: reused.", "Même mot de passe que la boîte principale : réutilisé.") },
        { id: "acc-cloud", type: "account", title: "Cloud storage", folder: "accounts", tags: ["cloud", "backup"], created: "2020-01-08", updated: "2026-08-30", strength: 4, user: "alex.demo@example.org", url: "https://cloud.example.net",
            fields: [f("password", "Password", "Mot de passe", "Cloud-Demo_4v8Lp!Tz1x", true)], totp: { secret: "MFRGGZDFMZTWQ2LK", digits: 6, period: 30, algo: "SHA1", issuer: "Example Cloud" } },
        { id: "acc-streaming", type: "account", title: "Streaming service", folder: "accounts", tags: ["media", "family"], created: "2022-06-14", updated: "2026-05-20", strength: 3, user: "famille.demo@example.org", url: "https://watch.example.com",
            fields: [f("password", "Password", "Mot de passe", "Stream-Demo-8812", true), f("profile_pin", "Kids profile PIN", "Code profil enfants", "1234", true)] },
        { id: "acc-forum", type: "account", title: "Maker forum", folder: "accounts", tags: ["hobby"], created: "2019-09-01", updated: "2024-04-03", strength: 3, user: "tinkerer_demo", url: "https://forum.example.org",
            fields: [f("password", "Password", "Mot de passe", "password123", true)], expires: "2026-12-20",
            notes: L("The account must be renewed before the expiry date. Same weak password as the social network.", "Le compte doit être renouvelé avant la date d'expiration. Même mot de passe faible que le réseau social.") },
        { id: "acc-travel", type: "account", title: "Travel booking", folder: "accounts", tags: ["travel"], created: "2022-03-02", updated: "2026-07-14", strength: 3, user: "alex.demo@example.org", url: "https://travel.example.com",
            fields: [f("password", "Password", "Mot de passe", "Summer2024!", true)],
            notes: L("Looks fine to a strength meter but the password is in the leaked lists.", "Semble correct pour un indicateur de force, mais le mot de passe figure dans les listes de fuites.") },
        { id: "acc-news", type: "account", title: "News reader", folder: "accounts", tags: ["news"], created: "2023-01-20", updated: "2026-09-02", strength: 3, user: "alexdemo", url: "https://news.example.org",
            fields: [f("password", "Password", "Mot de passe", "Passw0rd2025", true)],
            notes: L("A common word with leet speak and a year: not leaked as it is, but one step away from the lists.", "Un mot courant en leet speak avec une année : pas dans les fuites tel quel, mais à un pas des listes.") },
        { id: "acc-music", type: "account", title: "Music player", folder: "accounts", tags: ["media"], created: "2021-08-09", updated: "2026-10-11", strength: 3, user: "alexdemo", url: "https://music.example.net",
            fields: [f("password", "Password", "Mot de passe", "Dragonfly1987", true)],
            notes: L("A list word inside a longer password.", "Un mot de liste au milieu d'un mot de passe plus long.") },

        /* ----- TOTP only ----- */
        { id: "totp-registrar", type: "totp", title: "Domain registrar (2FA)", folder: "accounts", tags: ["2fa", "domains"], created: "2021-04-10", updated: "2026-01-11", user: "alex.demo", url: "https://registrar.example.com",
            fields: [], totp: { secret: "NBSWY3DPFQQHO33S", digits: 6, period: 30, algo: "SHA1", issuer: "Example Registrar" } },
        { id: "totp-vpn", type: "totp", title: "VPN provider (2FA)", folder: "home", tags: ["2fa", "network"], created: "2022-01-20", updated: "2026-03-02", user: "alex.demo", url: "https://vpn.example.net",
            fields: [], totp: { secret: "ORUGS4ZANFZSAYJA", digits: 8, period: 30, algo: "SHA1", issuer: "Example VPN" } },
        { id: "totp-git", type: "totp", title: "Code host (2FA)", folder: "dev", tags: ["2fa", "dev"], created: "2020-08-15", updated: "2026-07-07", user: "alexdemo", url: "https://code.example.dev",
            fields: [f("recovery_codes", "Recovery codes", "Codes de secours", "abcd-1234 efgh-5678 ijkl-9012 mnop-3456", true)], totp: { secret: "KRSXG5CTMVRXEZLU", digits: 6, period: 30, algo: "SHA1", issuer: "Example Code" } },

        /* ----- API keys, SSH, GPG ----- */
        { id: "api-maps", type: "apikey", title: "Maps API (production)", folder: "dev", tags: ["api", "prod"], created: "2024-02-12", updated: "2026-06-18", strength: 5, url: "https://api.example.dev/maps", expires: "2027-02-12", service: "Example Maps", rotateEvery: 365, lastUse: "2026-12-01",
            fields: [f("key", "API key", "Clé d'API", "pk_demo_51Hq0000EXAMPLEKEY0000maps", true), f("scope", "Scope", "Portée", "read:tiles read:geocode")],
            notes: L("Quota 100k requests / month. Rotate every 12 months.", "Quota de 100 k requêtes par mois. À renouveler tous les 12 mois.") },
        { id: "api-payments", type: "apikey", title: "Payments API (test mode)", folder: "dev", tags: ["api", "test"], created: "2025-05-01", updated: "2026-05-01", strength: 5, url: "https://api.example.com/payments", service: "Example Payments", rotateEvery: 90, lastUse: "2026-11-28",
            fields: [f("key", "API key", "Clé d'API", "sk_test_EXAMPLE0000000000000000", true), f("webhook", "Webhook secret", "Secret du webhook", "whsec_EXAMPLE00000000", true)] },
        { id: "api-mail", type: "apikey", title: "Transactional mail API", folder: "dev", tags: ["api", "mail"], created: "2023-10-10", updated: "2025-01-30", strength: 4, expires: "2026-11-10", service: "Example Mail API", rotateEvery: 180, lastUse: "2026-11-09",
            fields: [f("key", "API key", "Clé d'API", "mk_demo_EXAMPLE00000000mail", true)],
            notes: L("Expired: create a new key before the next newsletter.", "Expirée : créer une nouvelle clé avant la prochaine lettre d'information.") },
        { id: "ssh-main", type: "ssh", title: "SSH key (laptop)", folder: "dev", tags: ["ssh", "key"], favorite: true, created: "2023-01-04", updated: "2026-01-04", strength: 5,
            fields: [f("type", "Type", "Type", "ed25519"), f("fingerprint", "Fingerprint", "Empreinte", "SHA256:EXAMPLEfingerprint0000000000000000000000"), f("private", "Private key", "Clé privée", "-----BEGIN OPENSSH PRIVATE KEY----- (placeholder) -----END OPENSSH PRIVATE KEY-----", true), f("passphrase", "Passphrase", "Phrase secrète", "demo passphrase for the demo key", true)],
            notes: L("Authorised on the code host and the two build servers.", "Autorisée sur l'hébergeur de code et les deux serveurs de build.") },
        { id: "ssh-server", type: "ssh", title: "SSH key (build server)", folder: "dev", tags: ["ssh", "server"], created: "2021-09-09", updated: "2024-09-09", strength: 3,
            fields: [f("type", "Type", "Type", "rsa-2048"), f("fingerprint", "Fingerprint", "Empreinte", "SHA256:EXAMPLEoldrsa00000000000000000000000000"), f("private", "Private key", "Clé privée", "-----BEGIN RSA PRIVATE KEY----- (placeholder) -----END RSA PRIVATE KEY-----", true)],
            notes: L("RSA 2048 is old: replace with ed25519.", "Le RSA 2048 est ancien : à remplacer par de l'ed25519.") },
        { id: "gpg-sign", type: "gpg", title: "GPG signing key", folder: "dev", tags: ["gpg", "signature"], created: "2022-03-03", updated: "2026-03-03", strength: 5, expires: "2028-03-03",
            fields: [f("keyid", "Key ID", "Identifiant", "0xDEMO0000EXAMPLE"), f("uid", "User ID", "Identité", "Alex Demo <alex.demo@example.org>"), f("private", "Private key", "Clé privée", "-----BEGIN PGP PRIVATE KEY BLOCK----- (placeholder) -----END PGP PRIVATE KEY BLOCK-----", true), f("revocation", "Revocation certificate", "Certificat de révocation", "-----BEGIN PGP PUBLIC KEY BLOCK----- (placeholder) -----END PGP PUBLIC KEY BLOCK-----", true)] },

        /* ----- documents, cards, wifi, seed, notes ----- */
        { id: "doc-passport", attachments: [{ name: "passport-demo.pdf", size: 1258291 }], type: "document", title: "Passport (scan)", folder: "identity", tags: ["identity", "travel"], created: "2022-07-01", updated: "2022-07-01", expires: "2032-07-01",
            fields: [f("number", "Number", "Numéro", "DEMO-P-0000000", true), f("file", "File", "Fichier", "passport-demo.pdf (3 pages, 1.2 MB)")],
            notes: L("Fictional document: nothing here is real.", "Document fictif : rien ici n'est réel.") },
        { id: "doc-lease", attachments: [{ name: "lease-demo.pdf", size: 3565158 }, { name: "inventory-demo.jpg", size: 842113 }], type: "document", title: "Flat lease (PDF)", folder: "home", tags: ["housing", "contract"], created: "2023-09-01", updated: "2023-09-01",
            fields: [f("file", "File", "Fichier", "lease-demo.pdf (12 pages, 3.4 MB)"), f("landlord", "Landlord", "Propriétaire", "Demo Estates Ltd")] },
        { id: "doc-tax", attachments: [{ name: "tax-2025-demo.pdf", size: 629145 }], type: "document", title: "Tax notice 2025", folder: "finance", tags: ["tax", "important"], created: "2026-08-10", updated: "2026-08-10",
            fields: [f("file", "File", "Fichier", "tax-2025-demo.pdf (2 pages, 0.6 MB)"), f("reference", "Reference", "Référence", "TX-2025-DEMO-0042", true)] },
        { id: "card-visa", type: "card", title: "Visa card (test)", folder: "finance", tags: ["card", "payment"], created: "2024-01-15", updated: "2026-01-15", expires: "2028-01-31",
            fields: [f("holder", "Holder", "Titulaire", "ALEX DEMO"), f("number", "Number", "Numéro", "4111 1111 1111 1111", true), f("cvv", "Security code", "Cryptogramme", "123", true), f("expiry", "Expiry", "Expiration", "01/28")],
            notes: L("Well-known test number: cannot pay anything.", "Numéro de test connu : ne peut rien payer.") },
        { id: "wifi-home", type: "wifi", title: "Home Wi-Fi", folder: "home", tags: ["wifi", "home"], created: "2023-05-05", updated: "2026-04-04", strength: 4,
            fields: [f("ssid", "Network", "Réseau", "DemoNet-5G"), f("password", "Password", "Mot de passe", "wifi-Demo-Only-2201", true), f("security", "Security", "Sécurité", "WPA3")] },
        { id: "wifi-guest", type: "wifi", title: "Guest Wi-Fi", folder: "home", tags: ["wifi", "guest"], created: "2023-05-05", updated: "2025-12-24", strength: 3,
            fields: [f("ssid", "Network", "Réseau", "DemoNet-Guest"), f("password", "Password", "Mot de passe", "welcome-guest-demo", true), f("security", "Security", "Sécurité", "WPA2")] },
        { id: "seed-test", type: "seed", title: "Crypto wallet (test mnemonic)", folder: "crypto", tags: ["crypto", "wallet"], created: "2022-11-11", updated: "2022-11-11", strength: 5,
            fields: [f("words", "Recovery phrase (12 words)", "Phrase de récupération (12 mots)", "abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about", true), f("path", "Derivation path", "Chemin de dérivation", "m/44'/60'/0'/0")],
            notes: L("The public test phrase: it holds nothing. Kept to demonstrate masking.", "La phrase de test publique : elle ne protège rien. Gardée pour montrer le masquage.") },
        { id: "note-recovery", noteHidden: true, type: "note", title: "Recovery plan", folder: "identity", tags: ["plan", "important"], favorite: true, created: "2024-03-01", updated: "2026-09-30",
            fields: [f("contact", "Trusted contact", "Contact de confiance", "A. Example (sister)"), f("safe", "Paper copy", "Copie papier", "Home safe, second shelf")],
            notes: L("1. Open the paper copy. 2. Call the trusted contact. 3. Recover the mailbox first, then the bank.", "1. Ouvrir la copie papier. 2. Appeler le contact de confiance. 3. Récupérer d'abord la boîte mail, puis la banque.") },
        { id: "note-licence", type: "note", title: "Software licences", folder: "dev", tags: ["licence", "software"], created: "2023-06-06", updated: "2026-06-06", expires: "2027-01-05",
            fields: [f("editor", "Editor licence", "Licence de l'éditeur", "DEMO-LIC-0000-1111-2222", true), f("renewal", "Renewal", "Renouvellement", "5 January 2027")] },
        { id: "note-router", attachments: [{ name: "router-config-demo.bin", size: 16384 }], type: "note", title: "Router admin", folder: "home", tags: ["network", "home"], created: "2023-05-05", updated: "2026-04-04", strength: 2, url: "http://192.168.1.1",
            fields: [f("user", "User", "Utilisateur", "admin"), f("password", "Password", "Mot de passe", "admin", true)],
            notes: L("Default credentials: to change.", "Identifiants par défaut : à changer.") },
    ];

    const TYPE_ICON = { account: "user", totp: "clock", apikey: "key", document: "pdf", ssh: "terminal", gpg: "fingerprint", seed: "shield", card: "database", wifi: "globe", note: "text" };

    XN.i18n.register({
        en: {
            "search.section.entries": "Entries", "search.section.secrets": "Secrets",
            "vault.type.account": "Account", "vault.type.totp": "TOTP code", "vault.type.apikey": "API key", "vault.type.document": "Document", "vault.type.ssh": "SSH key",
            "vault.type.gpg": "GPG key", "vault.type.seed": "Recovery phrase", "vault.type.card": "Payment card", "vault.type.wifi": "Wi-Fi", "vault.type.note": "Secure note",
        },
        fr: {
            "search.section.entries": "Entrées", "search.section.secrets": "Secrets",
            "vault.type.account": "Compte", "vault.type.totp": "Code TOTP", "vault.type.apikey": "Clé d'API", "vault.type.document": "Document", "vault.type.ssh": "Clé SSH",
            "vault.type.gpg": "Clé GPG", "vault.type.seed": "Phrase de récupération", "vault.type.card": "Carte bancaire", "vault.type.wifi": "Wi-Fi", "vault.type.note": "Note sécurisée",
        },
    });

    XN.data.register("vault", { base: { name: "Personal Vault", owner: "Demo user", created: "2018-05-02" }, entries: entries, folders: folders, typeIcon: TYPE_ICON });
})();
