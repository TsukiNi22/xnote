/* xnote POC - Profiler: extra FAKE data added on top of js/data/profiler.js (kept apart so the base dataset stays untouched).
   Adds, in memory and idempotently: where each source lives (url or file, size, fake sha256, optional archived copy with
   the text of its cleaned reader view), the source of each birth date, a few rumour-level values (source s14), one anonymous
   phone entity with its relation, and the media of the case (placeholders drawn by XN.viewers from a seed).
   Only reserved values: example.org / example.net domains, 555 numbers. The sha256 values are NOT real digests. */
(function () {
    "use strict";

    const XN = window.XN;
    const lib = XN.profiler.lib;
    const d = XN.data.get("profiler");
    if (!d || d.extended) { return; }
    d.extended = true;

    const B = "Analyst J. Whitlock";
    const A = "Analyst A. Moreau";

    /* ---------- birth dates: where each one comes from ---------- */
    const BORN = {
        "elena-voss": "s05", "marcus-lindqvist": "s01", "yara-okonkwo": "s04", "tomas-brandt": "s05", "ines-carvalho": "s08",
        "hugo-delmas": "s06", "nadia-rahal": "s09", "oliver-finch": "s02",
    };
    d.entities.forEach(function (e) { if (BORN[e.id]) { e.bornSource = BORN[e.id]; } });

    /* ---------- rumour-level values and an anonymous phone ---------- */
    function row(id, key, value, date, author, source) {
        const e = lib.byId(d.entities, id);
        e.attrs.push({ key: key, value: value, date: date, author: author, source: source });
    }
    row("tomas-brandt", "sighting", { en: "Seen unloading crates at night (anonymous tip)", fr: "Vu en train de décharger des caisses de nuit (signalement anonyme)" }, "2026-11-02", B, "s14");
    row("hugo-delmas", "transfer", { en: "Moved after an internal complaint (hearsay)", fr: "Muté après une plainte interne (ouï-dire)" }, "2026-02-09", B, "s14");
    row("oliver-finch", "alleged-role", { en: "Possibly the author of the leaked schedule (unconfirmed)", fr: "Auteur possible du planning divulgué (non confirmé)" }, "2026-03-21", B, "s14");
    row("marcus-lindqvist", "alleged-asset", { en: "Offshore account (unconfirmed)", fr: "Compte offshore (non confirmé)" }, "2026-11-02", A, "s14");
    d.entities.push({
        id: "phone-tip", type: "phone", name: "+1 555-0199", aliases: ["555-0199"], tags: ["phone", "anonymous"],
        summary: { en: "Number of the anonymous caller who reported a second night loading.", fr: "Numéro de l'appelant anonyme qui a signalé un second chargement de nuit." },
        attrs: [{ key: "type", value: { en: "Prepaid mobile (claimed)", fr: "Mobile prépayé (déclaré)" }, date: "2026-03-21", author: B, source: "s14" }, { key: "operator", value: { en: "Unknown", fr: "Inconnu" }, date: "2026-03-21", author: B, source: "s14" }],
    });
    d.relations.push({ id: "r41", from: "phone-tip", to: "warehouse-12", type: "reported", since: "2026-03-21", source: "s14", note: { en: "Anonymous call, not verified", fr: "Appel anonyme, non vérifié" } });

    /* ---------- sources: location, fingerprint, archive ---------- */
    const WHERE = {
        s01: { file: "registry-extract-2025-10-20.pdf", size: 184320 },
        s02: { file: "heron-staff-list-keylog.xlsx", size: 96768 },
        s03: { file: "invoice-bank-copies.pdf", size: 412160 },
        s04: { file: "okonkwo-statement-camera-log.pdf", size: 220416 },
        s05: { file: "residence-records-extract.pdf", size: 130048 },
        s06: { file: "customs-register-2025.csv", size: 58368 },
        s07: { file: "ais-blue-heron-ii.csv", size: 902144 },
        s08: { file: "tidewater-claim-file.pdf", size: 674816 },
        s09: { url: "https://courier.example.org/articles/missing-cargo-harbour", archive: { date: "2026-11-27", blocked: 14 }, site: "courier.example.org" },
        s10: { url: "https://forum.example.net/dockside/threads/night-tides", archive: { date: "2025-12-05", blocked: 9 }, site: "forum.example.net" },
        s11: { file: "mail-headers.eml", size: 21504 },
        s12: { file: "cdr-two-numbers.csv", size: 77824 },
        s13: { url: "https://dns-history.example.org/heron-logistics.example", site: "dns-history.example.org", blocked: 3 },
        s14: { file: "tips-log.txt", size: 4096 },
    };
    const READER = {
        s09: {
            en: ["A container of forty crates declared by Heron Logistics has disappeared from the east quay of Marlowe Harbour, according to documents seen by The Marlowe Courier.",
                "The company says the cargo left the bonded warehouse on the night of 17 October 2024. A crane operator interviewed by the newspaper describes a loading that was not on the schedule.",
                "Customs and the insurer have not commented. The harbour authority confirms that one camera of the warehouse was out of order for several weeks."],
            fr: ["Un conteneur de quarante caisses déclaré par Heron Logistics a disparu du quai est de Marlowe Harbour, selon des documents consultés par The Marlowe Courier.",
                "La société affirme que la cargaison a quitté l'entrepôt sous douane la nuit du 17 octobre 2024. Une grutière interrogée par le journal décrit un chargement qui ne figurait pas au planning.",
                "Les douanes et l'assureur n'ont pas souhaité commenter. L'autorité portuaire confirme qu'une caméra de l'entrepôt était hors service depuis plusieurs semaines."],
        },
        s10: {
            en: ["tide_runner: Anyone knows the tides for the east quay after midnight? Asking for a friend with a coaster.",
                "heronwatch: The loading list for next week is attached. Do not ask where it comes from.",
                "tide_runner: That list is wrong, the Blue Heron II does not sail on Thursday."],
            fr: ["tide_runner : Quelqu'un connaît les marées du quai est après minuit ? C'est pour un ami qui a un caboteur.",
                "heronwatch : La liste de chargement de la semaine prochaine est en pièce jointe. Ne demandez pas d'où elle vient.",
                "tide_runner : Cette liste est fausse, le Blue Heron II n'appareille pas jeudi."],
        },
        s13: {
            en: ["heron-logistics.example - registered 2014-03-10 at Example Registrar. Name servers: ns1.example.net until 2024-11-02, then ns1.hosting-demo.example.",
                "A record: 192.0.2.44 since 2024-11-02 (documentation range). No other change recorded."],
            fr: ["heron-logistics.example - enregistré le 2014-03-10 chez Example Registrar. Serveurs de noms : ns1.example.net jusqu'au 2024-11-02, puis ns1.hosting-demo.example.",
                "Enregistrement A : 192.0.2.44 depuis le 2024-11-02 (plage de documentation). Aucun autre changement."],
        },
    };
    d.sources.forEach(function (s) {
        const w = WHERE[s.id] || {};
        s.url = w.url || "";
        s.file = w.file || "";
        s.size = w.size || 0;
        s.site = w.site || "";
        s.sha256 = lib.fingerprint("source:" + s.id + ":" + (s.url || s.file));
        s.reader = READER[s.id] || null;
        s.archive = w.archive ? { date: w.archive.date, blocked: w.archive.blocked, sha256: lib.fingerprint("archive:" + s.id + ":" + w.archive.date) } : null;
        s.blocked = w.blocked || (w.archive ? w.archive.blocked : 0);
    });

    /* ---------- media (fake, drawn by XN.viewers) ---------- */
    function media(id, type, title, ext, size, entities, source, extra) {
        return Object.assign({ id: id, type: type, title: title, ext: ext, size: size, seed: "pr-" + id, entities: entities, source: source, caption: "", tags: [] }, extra || {});
    }
    d.media = [
        media("m01", "image", "Shared profile photo of @bluejay_ops", "jpg", 184000, ["acct-bluejay", "elena-voss"], "s10", { caption: "Photo shared by the account and by Elena Voss", tags: ["photo", "account"] }),
        media("m02", "pdf", "Customs form of 2025-01-14", "pdf", 312000, ["heron-logistics", "elena-voss", "hugo-delmas"], "s06", { pages: 3, caption: "Stamped without opening", tags: ["customs", "form"] }),
        media("m03", "video", "Warehouse 12 camera clip, night of 17 October 2024", "mp4", 8400000, ["warehouse-12", "yara-okonkwo"], "s04", { duration: 42, caption: "Gap of 11 minutes in the recording", tags: ["camera", "night"] }),
        media("m04", "audio", "Statement recording of Yara Okonkwo", "mp3", 1520000, ["yara-okonkwo"], "s04", { duration: 95, caption: "First-hand witness", tags: ["statement"] }),
        media("m05", "3d", "Blue Heron II hull model", "glb", 960000, ["tomas-brandt"], "s07", { shape: "pyramid", caption: "Simplified model from the AIS export", tags: ["vessel"] }),
        media("m06", "gif", "AIS track replay, 18 October 2024", "gif", 540000, ["tomas-brandt", "marlowe-harbour"], "s07", { caption: "Transponder gap after leaving the harbour", tags: ["ais", "track"] }),
        media("m07", "pdf", "Tidewater claim letter", "pdf", 540000, ["tidewater-insurance", "ines-carvalho", "heron-logistics"], "s08", { pages: 5, caption: "Loss claim and policy references", tags: ["claim"] }),
        media("m08", "image", "East quay and warehouse 12", "jpg", 256000, ["warehouse-12", "marlowe-harbour"], "s04", { caption: "Photo taken from the crane cabin", tags: ["place"] }),
        media("m09", "image", "Portrait of Elena Voss (fictional)", "jpg", 98000, ["elena-voss"], "s05", { caption: "Residence record photo", tags: ["portrait"] }),
        media("m10", "pdf", "Key log extract of warehouse 12", "pdf", 120000, ["oliver-finch", "warehouse-12"], "s02", { pages: 2, caption: "Entry on the night of 17 October 2024", tags: ["keys"] }),
        media("m11", "image", "Screenshot of the forum post of heronwatch", "png", 144000, ["acct-heronwatch", "ip-vpn"], "s10", { caption: "Loading schedule posted at 22:14", tags: ["screenshot"] }),
        media("m12", "audio", "Anonymous tip call", "mp3", 610000, ["phone-tip", "warehouse-12"], "s14", { duration: 38, caption: "Voice altered, content not verified", tags: ["tip", "rumor"] }),
        media("m13", "pdf", "Registry extract of Northgate Holdings", "pdf", 280000, ["northgate-holdings", "marcus-lindqvist"], "s01", { pages: 4, caption: "Owners, directors, seat", tags: ["registry"] }),
        media("m14", "video", "Press interview clip", "mp4", 15200000, ["nadia-rahal", "elena-voss"], "s09", { duration: 120, caption: "Interview of 12 November 2025", tags: ["press"] }),
        media("m15", "image", "Invoice copy of 2025-06-30", "jpg", 210000, ["marcus-lindqvist", "tomas-brandt"], "s03", { caption: "Copy without original letterhead", tags: ["invoice"] }),
    ];

    /* title and caption in both languages: the viewers read plain strings, so they are served by getters that follow the interface language */
    const MEDIA_FR = {
        m01: ["Photo de profil partagée de @bluejay_ops", "Photo partagée par le compte et par Elena Voss"],
        m02: ["Formulaire de douane du 2025-01-14", "Tamponné sans ouverture"],
        m03: ["Extrait de caméra de l'entrepôt 12, nuit du 17 octobre 2024", "Coupure de 11 minutes dans l'enregistrement"],
        m04: ["Enregistrement de la déclaration de Yara Okonkwo", "Témoin direct"],
        m05: ["Modèle de coque du Blue Heron II", "Modèle simplifié issu de l'export AIS"],
        m06: ["Rejeu de la trace AIS, 18 octobre 2024", "Coupure du transpondeur après la sortie du port"],
        m07: ["Courrier de sinistre Tidewater", "Déclaration de perte et références de la police"],
        m08: ["Quai est et entrepôt 12", "Photo prise depuis la cabine de la grue"],
        m09: ["Portrait d'Elena Voss (fictif)", "Photo du registre de résidence"],
        m10: ["Extrait du registre des clés de l'entrepôt 12", "Entrée de la nuit du 17 octobre 2024"],
        m11: ["Capture du message de heronwatch sur le forum", "Planning de chargement publié à 22:14"],
        m12: ["Appel de signalement anonyme", "Voix modifiée, contenu non vérifié"],
        m13: ["Extrait du registre de Northgate Holdings", "Propriétaires, dirigeants, siège"],
        m14: ["Extrait d'interview presse", "Interview du 12 novembre 2025"],
        m15: ["Copie de la facture du 2025-06-30", "Copie sans en-tête d'origine"],
    };
    d.media.forEach(function (m) {
        const fr = MEDIA_FR[m.id];
        if (!fr) { return; }
        const en = [m.title, m.caption];
        Object.defineProperty(m, "title", { enumerable: true, configurable: true, get: function () { return XN.i18n.lang === "fr" ? fr[0] : en[0]; } });
        Object.defineProperty(m, "caption", { enumerable: true, configurable: true, get: function () { return XN.i18n.lang === "fr" ? fr[1] : en[1]; } });
    });
})();
