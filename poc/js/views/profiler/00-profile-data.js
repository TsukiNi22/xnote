/* xnote POC - Profiler: FAKE profile data of the people of the case (everything invented). Passwords and API keys are obvious
   placeholders, addresses use the example domains, phones the 555-01xx range. Added in memory on top of js/data/profiler.js. */
(function () {
    "use strict";

    const XN = window.XN;
    const prof = XN.profiler.profile;
    const d = XN.data.get("profiler");
    if (!d || d.profiles) { return; }

    const A = "Analyst A. Moreau";
    const B = "Analyst J. Whitlock";
    function bi(en, fr) { return { en: en, fr: fr }; }
    function life(id, date, kind, en, fr, where, source, who) { return { id: id, date: date, kind: kind, title: bi(en, fr), where: where, whereId: "", who: who || [], source: source, author: A, changed: "2026-01-15" }; }
    function photo(id, title, date, source, main) { return { id: id, title: title, seed: id + title, date: date, source: source, main: !!main, author: A, changed: date }; }
    function account(id, platform, handle, url, status) { return { id: id, platform: platform, handle: handle, url: url, status: status, author: B, changed: "2026-03-02" }; }
    function secret(id, service, login, value, date, source, hidden) { return { id: id, service: service, login: login, secret: value, date: date, source: source, hidden: !!hidden, author: B, changed: date }; }
    function apiKey(id, service, value, scope, created, expires) { return { id: id, service: service, key: value, scope: scope, created: created, expires: expires, author: B, changed: created }; }
    function link(id, label, url, note) { return { id: id, label: label, url: url, note: note, author: A, changed: "2026-02-11" }; }
    function custom(id, label, value) { return { id: id, label: label, value: value, author: A, changed: "2026-04-08" }; }
    function fill(personId, values) { Object.assign(prof.of(d, personId), values); }

    d.profiles = {};

    fill("elena-voss", {
        life: [
            life("l1", "1981-06-14", "birth", "Born in Port-Alder", "Naissance à Port-Alder", "Port-Alder", "s05"),
            life("l2", "1987-09-01", "school", "Primary school of the East Quay", "École primaire du quai Est", "Port-Alder", "s05"),
            life("l3", "1999-07-02", "diploma", "Baccalaureate, economics", "Baccalauréat, économie", "Port-Alder", "s05"),
            life("l4", "2003-06-30", "diploma", "Degree in transport logistics", "Diplôme en logistique des transports", "Greywater", "s02"),
            life("l5", "2003-10-01", "job", "First job: freight clerk", "Premier emploi : agente de fret", "Greywater", "s02"),
            life("l6", "2009-05-16", "family", "Marriage (divorced in 2017)", "Mariage (divorcée en 2017)", "Port-Alder", "s05"),
            life("l7", "2014-04-01", "move", "Moves back to Port-Alder", "Revient à Port-Alder", "Port-Alder", "s05"),
        ],
        photos: [photo("p1", "Company staff photo", "2023-09-04", "s02", true), photo("p2", "Port open day", "2024-06-22", "s09"), photo("p3", "Profile picture of @bluejay_ops", "2025-11-30", "s10")],
        links: [link("k1", "Company page", "https://heron-logistics.example/team/e-voss", bi("Listed as operations director", "Présentée comme directrice des opérations")),
            link("k2", "Forum profile", "https://forum.example.net/dockside/users/lena", { en: "Attribution not confirmed" })],
        accounts: [account("a1", "Chirp (fictional)", "@bluejay_ops", "https://chirp.example.org/bluejay_ops", "private"), account("a2", "Dockside forum", "lena", "https://forum.example.net/dockside/users/lena", "closed"),
            account("a3", "Mail", "elena.voss@heron-logistics.example", "", "active")],
        passwords: [secret("w1", "Dockside forum", "lena", "demo-Tide!1981-not-real", "2025-10-12", "s14"), secret("w2", "Old webmail", "e.voss@example.org", "demo-heron2019-not-real", "2025-10-12", "s14", true)],
        apiKeys: [apiKey("y1", "Ship-supply portal", "demo-key-0000-ELENA-7f3a", "orders:read", "2024-03-01", "2026-03-01"), apiKey("y2", "Weather service", "demo-key-0000-TIDES-19bd", "forecast", "2025-08-20", "")],
        speech: { tone: "formal", formality: 4, vocabulary: ["consignment", "paperwork", "schedule", "kindly"], expressions: ["As discussed,", "Please advise.", "For the record,"], sentence: "short",
            languages: ["en", "fr"], emoji: "none", emojiList: [], typos: [{ from: "receive", to: "recieve" }, { from: "its", to: "it's" }], greeting: "Hello,", signature: "Regards,\nE. Voss",
            description: bi("Short and formal messages, closes with a request.", "Messages courts et soutenus, terminés par une demande.") },
        custom: [custom("c1", "Vehicle", bi("Grey estate car, plate partly seen", "Break gris, plaque en partie vue")), custom("c2", "Usual hours", { en: "Early mornings" })],
    });
    fill("tomas-brandt", {
        life: [life("l1", "1968-09-09", "birth", "Born on the coast", "Naissance sur la côte", "Port-Alder", "s05"), life("l2", "1988-06-01", "diploma", "Merchant navy certificate", "", "Greywater", "s07"),
            life("l3", "2005-05-01", "job", "Becomes a captain", "Devient capitaine", "Marlowe Harbour", "s07"), life("l4", "2010-01-01", "move", "Settles in Port-Alder", "S'installe à Port-Alder", "Port-Alder", "s05")],
        photos: [photo("p1", "Seaman book photo", "2020-01-10", "s07", true)],
        accounts: [account("a1", "Dockside forum", "tide_runner", "https://forum.example.net/dockside/users/tide_runner", "active")],
        speech: { tone: "casual", formality: 2, vocabulary: ["tide", "quay", "load", "aye"], expressions: ["No worries.", "Weather permitting."], sentence: "short", languages: ["en"], emoji: "often", emojiList: ["⚓", "🌊"],
            typos: [{ from: "tonight", to: "tonite" }, { from: "you", to: "u" }], greeting: "Hey", signature: "- TB", description: { en: "Writes as spoken: short, sea words, emoji." } },
        custom: [custom("c1", "Vessel", "Blue Heron II")],
    });
    fill("marcus-lindqvist", {
        life: [life("l1", "1975-11-02", "birth", "Born in Greywater", "Naissance à Greywater", "Greywater", "s01"), life("l2", "1998-06-30", "diploma", "Business school", "École de commerce", "Greywater", "s01"),
            life("l3", "2012-01-10", "job", "Founds Northgate Holdings", "Fonde Northgate Holdings", "Greywater", "s01", ["northgate-holdings"])],
        photos: [photo("p1", "Annual report portrait", "2024-02-01", "s01", true)],
        links: [link("k1", "Holding site", "https://northgate-holdings.example", { en: "Parked since 2025" })],
        speech: { tone: "formal", formality: 5, vocabulary: ["shareholders", "forthwith", "accordingly"], expressions: ["I trust this is clear.", "With respect,"], sentence: "long", languages: ["en", "sv"], emoji: "none", emojiList: [], typos: [], greeting: "Dear all,", signature: "Yours faithfully,\nM. Lindqvist" },
    });
    fill("yara-okonkwo", {
        life: [life("l1", "1990-02-27", "birth", "Born in Marlowe Harbour", "Naissance à Marlowe Harbour", "Marlowe Harbour", "s04"), life("l2", "2016-04-01", "job", "Joins the port as a crane operator", "Entre au port comme grutière", "Marlowe Harbour", "s04")],
        photos: [photo("p1", "Port badge photo", "2022-05-12", "s04", true)],
        speech: { tone: "neutral", formality: 3, vocabulary: ["shift", "crane"], expressions: ["To be honest,"], sentence: "medium", languages: ["en"], emoji: "rare", emojiList: ["🙂"], typos: [{ from: "definitely", to: "definately" }], greeting: "Hi,", signature: "Yara" },
    });
    fill("ines-carvalho", {
        life: [life("l1", "1988-12-30", "birth", "Born abroad", "Naissance à l'étranger", "", "s08"), life("l2", "2020-08-01", "job", "Joins Tidewater Insurance", "Entre chez Tidewater Insurance", "Port-Alder", "s08", ["tidewater-insurance"])],
        photos: [photo("p1", "Company directory photo", "2024-01-15", "s08", true)],
    });
    fill("oliver-finch", {
        life: [life("l1", "1983-01-21", "birth", "Born in Marlowe Harbour", "Naissance à Marlowe Harbour", "Marlowe Harbour", "s02"), life("l2", "2017-03-01", "job", "Warehouse supervisor", "Chef d'entrepôt", "Marlowe Harbour", "s02", ["heron-logistics"])],
    });
})();
