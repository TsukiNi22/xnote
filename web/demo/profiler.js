/* xnote POC - FAKE DATA of the Profiler demo base ("Case Blue Heron"). Everything is invented: a fictional investigation into
   a missing shipment at an imaginary harbour. Only reserved values are used (example domains, 192.0.2.0/24 and 198.51.100.0/24
   addresses, 555 / 01 99 00 phone numbers). Dates are relative to the demo day 2026-12-02. Documented in ARCHITECTURE.md.

   Shape: {base, entities[], relations[], timeline[], sources[]}
     entity   {id, type, name, aliases[], tags[], born?, summary:{en,fr}, attrs[{key, value, date, author, source}] }
              type: person | org | place | account | email | phone | domain | ip
              attrs are a HISTORY: several rows may share a key, the latest date is the current value.
     relation {id, from, to, type, since, until?, source, note?}            (direction: from -> to)
     timeline {id, date, time?, kind, title:{en,fr}, entities[], source}
     source   {id, title, kind, date, reliability: verified | probable | rumor, note:{en,fr}}
   Routes for the Profiler screens: #/profiler/entity/<id>, #/profiler/timeline, #/profiler/sources/<id>, ... */
(function () {
    "use strict";

    const XN = window.XN;
    const A = "Analyst A. Moreau"; // fictional authors of the attribute history
    const B = "Analyst J. Whitlock";

    function attr(key, value, date, author, source) { return { key: key, value: value, date: date, author: author, source: source }; }

    const entities = [
        /* ----- people ----- */
        { id: "elena-voss", type: "person", name: "Elena Voss", aliases: ["E. Voss", "Lena"], tags: ["suspect", "logistics"], born: "1981-06-14",
            summary: { en: "Operations director of Heron Logistics. Signs the customs forms of the missing shipment.", fr: "Directrice des opérations de Heron Logistics. Signe les formulaires de douane de l'envoi disparu." },
            attrs: [attr("job", "Dispatcher", "2019-03-01", A, "s02"), attr("job", "Operations director", "2023-09-01", A, "s02"), attr("residence", "Port-Alder", "2021-05-10", B, "s05"), attr("residence", "Marlowe Harbour", "2024-02-15", B, "s05"), attr("nationality", "Marlovian", "2019-03-01", A, "s02")] },
        { id: "marcus-lindqvist", type: "person", name: "Marcus Lindqvist", aliases: ["M. Lindqvist", "Marc L."], tags: ["owner", "finance"], born: "1975-11-02",
            summary: { en: "Founder of Northgate Holdings, majority owner of Heron Logistics.", fr: "Fondateur de Northgate Holdings, propriétaire majoritaire de Heron Logistics." },
            attrs: [attr("job", "Founder and CEO", "2012-01-01", A, "s01"), attr("residence", "Greywater", "2018-06-01", A, "s01"), attr("languages", "English, Swedish", "2018-06-01", B, "s03")] },
        { id: "yara-okonkwo", type: "person", name: "Yara Okonkwo", aliases: ["Y. Okonkwo"], tags: ["witness", "port"], born: "1990-02-27",
            summary: { en: "Crane operator at Marlowe port, saw a night loading at warehouse 12.", fr: "Grutière au port de Marlowe, a vu un chargement de nuit à l'entrepôt 12." },
            attrs: [attr("job", "Crane operator", "2016-04-01", A, "s04"), attr("shift", "Night shift", "2024-10-01", B, "s04"), attr("phone", "+1 555-0142", "2024-10-01", B, "s04")] },
        { id: "tomas-brandt", type: "person", name: "Tomas Brandt", aliases: ["T. Brandt", "Captain Brandt"], tags: ["captain", "suspect"], born: "1968-09-09",
            summary: { en: "Captain of the coaster Blue Heron II. Present at every suspect loading.", fr: "Capitaine du caboteur Blue Heron II. Présent à chaque chargement suspect." },
            attrs: [attr("job", "Ship captain", "2005-05-01", A, "s07"), attr("vessel", "Blue Heron II", "2020-01-01", A, "s07"), attr("residence", "Port-Alder", "2010-01-01", B, "s05")] },
        { id: "ines-carvalho", type: "person", name: "Inès Carvalho", aliases: ["Ines Carvalho", "I. Carvalho"], tags: ["insurance", "contact"], born: "1988-12-30",
            summary: { en: "Claims adjuster at Tidewater Insurance, handles the loss claim.", fr: "Experte sinistres chez Tidewater Insurance, instruit la déclaration de perte." },
            attrs: [attr("job", "Claims adjuster", "2020-08-01", A, "s08"), attr("email", "i.carvalho@tidewater-insurance.example", "2020-08-01", A, "s08")] },
        { id: "hugo-delmas", type: "person", name: "Hugo Delmas", aliases: ["H. Delmas", "Hugues Delmas"], tags: ["customs", "official"], born: "1979-04-18",
            summary: { en: "Customs inspector of the harbour. Stamped the forms of the shipment.", fr: "Inspecteur des douanes du port. A tamponné les formulaires de l'envoi." },
            attrs: [attr("job", "Customs inspector", "2011-02-01", A, "s06"), attr("badge", "MH-2291", "2011-02-01", A, "s06"), attr("job", "Senior customs inspector", "2022-01-01", B, "s06")] },
        { id: "nadia-rahal", type: "person", name: "Nadia Rahal", aliases: ["N. Rahal"], tags: ["journalist", "contact"], born: "1994-07-05",
            summary: { en: "Local journalist who first reported the missing cargo.", fr: "Journaliste locale qui a révélé la première la disparition de la cargaison." },
            attrs: [attr("job", "Reporter", "2020-09-01", A, "s09"), attr("outlet", "The Marlowe Courier", "2020-09-01", A, "s09")] },
        { id: "oliver-finch", type: "person", name: "Oliver Finch", aliases: ["Ollie Finch", "O. Finch"], tags: ["warehouse", "employee"], born: "1983-01-21",
            summary: { en: "Warehouse supervisor at Heron Logistics, keeps the keys of warehouse 12.", fr: "Chef d'entrepôt chez Heron Logistics, détient les clés de l'entrepôt 12." },
            attrs: [attr("job", "Warehouse supervisor", "2017-03-01", A, "s02"), attr("residence", "Marlowe Harbour", "2017-03-01", B, "s05")] },

        /* ----- organisations ----- */
        { id: "heron-logistics", type: "org", name: "Heron Logistics", aliases: ["Heron Logistics Ltd", "HL"], tags: ["company", "logistics"],
            summary: { en: "Freight and storage company operating warehouse 12. Subject of the investigation.", fr: "Société de fret et de stockage exploitant l'entrepôt 12. Objet de l'enquête." },
            attrs: [attr("registration", "MH-0048213", "2014-03-12", A, "s01"), attr("employees", "38", "2022-01-01", A, "s01"), attr("employees", "51", "2025-01-01", B, "s01"), attr("status", "Active", "2014-03-12", A, "s01")] },
        { id: "northgate-holdings", type: "org", name: "Northgate Holdings", aliases: ["Northgate", "NGH"], tags: ["company", "holding"],
            summary: { en: "Holding company of Marcus Lindqvist, owns 70% of Heron Logistics.", fr: "Société holding de Marcus Lindqvist, détient 70 % de Heron Logistics." },
            attrs: [attr("registration", "GW-0020917", "2012-01-10", A, "s01"), attr("seat", "Greywater", "2012-01-10", A, "s01")] },
        { id: "marlowe-port-authority", type: "org", name: "Marlowe Port Authority", aliases: ["MPA", "Port Authority"], tags: ["public", "port"],
            summary: { en: "Public body managing the harbour, the cranes and the customs office.", fr: "Organisme public gérant le port, les grues et le bureau des douanes." },
            attrs: [attr("type", "Public body", "1998-01-01", A, "s06")] },
        { id: "tidewater-insurance", type: "org", name: "Tidewater Insurance", aliases: ["Tidewater", "TWI"], tags: ["insurance", "company"],
            summary: { en: "Marine insurer of the shipment, holds the loss claim file.", fr: "Assureur maritime de l'envoi, détient le dossier de sinistre." },
            attrs: [attr("registration", "PA-0771034", "2001-05-20", A, "s08")] },

        /* ----- places ----- */
        { id: "marlowe-harbour", type: "place", name: "Marlowe Harbour", aliases: ["Port of Marlowe"], tags: ["port", "location"],
            summary: { en: "Small commercial harbour, the centre of the case.", fr: "Petit port de commerce, centre de l'affaire." },
            attrs: [attr("coordinates", "51.0000, -1.0000 (fictional)", "2024-01-01", A, "s04")] },
        { id: "warehouse-12", type: "place", name: "Warehouse 12", aliases: ["Entrepôt 12", "WH12"], tags: ["warehouse", "location"],
            summary: { en: "Bonded warehouse rented by Heron Logistics on the east quay.", fr: "Entrepôt sous douane loué par Heron Logistics sur le quai est." },
            attrs: [attr("address", "12 East Quay, Marlowe Harbour", "2018-01-01", A, "s01"), attr("cameras", "2", "2024-01-01", B, "s04"), attr("cameras", "1", "2024-09-20", B, "s04")] },
        { id: "port-alder", type: "place", name: "Port-Alder", aliases: ["Port Alder"], tags: ["city", "location"],
            summary: { en: "Neighbouring city where the captain and the director have a home.", fr: "Ville voisine où résident le capitaine et la directrice." },
            attrs: [attr("distance", "40 km from Marlowe Harbour", "2024-01-01", A, "s05")] },
        { id: "greywater-office", type: "place", name: "Greywater office", aliases: ["Northgate seat"], tags: ["office", "location"],
            summary: { en: "Registered office of Northgate Holdings, a rented floor.", fr: "Siège social de Northgate Holdings, un étage loué." },
            attrs: [attr("address", "3 Chapel Row, Greywater", "2012-01-10", A, "s01")] },

        /* ----- accounts, emails, phones, domains, IPs ----- */
        { id: "acct-bluejay", type: "account", name: "@bluejay_ops", aliases: ["bluejay_ops"], tags: ["social", "account"],
            summary: { en: "Social account used to arrange loadings; linked to Elena Voss by a shared photo.", fr: "Compte social utilisé pour organiser des chargements ; lié à Elena Voss par une photo commune." },
            attrs: [attr("platform", "Chirp (fictional)", "2023-01-01", A, "s10"), attr("followers", "212", "2024-06-01", A, "s10"), attr("followers", "340", "2025-10-01", B, "s10")] },
        { id: "acct-tide-runner", type: "account", name: "tide_runner", aliases: ["TideRunner"], tags: ["forum", "account"],
            summary: { en: "Forum handle of the captain, posts about night tides.", fr: "Pseudo de forum du capitaine, parle des marées de nuit." },
            attrs: [attr("platform", "Dockside forum", "2019-04-01", A, "s10"), attr("posts", "412", "2025-01-01", B, "s10")] },
        { id: "acct-heronwatch", type: "account", name: "heronwatch", aliases: ["HeronWatch"], tags: ["forum", "account", "anonymous"],
            summary: { en: "Anonymous account that leaked the loading schedule. Identity unknown.", fr: "Compte anonyme qui a fuité le planning de chargement. Identité inconnue." },
            attrs: [attr("platform", "Dockside forum", "2024-08-01", A, "s10"), attr("identity", "Unknown", "2024-08-01", A, "s10")] },
        { id: "acct-northgate-shop", type: "account", name: "northgate-trade", aliases: ["Northgate trade portal"], tags: ["business", "account"],
            summary: { en: "Customer account of Northgate on a ship-supply portal.", fr: "Compte client de Northgate sur un portail d'avitaillement." },
            attrs: [attr("platform", "Ship-supply portal", "2021-01-01", A, "s03")] },
        { id: "email-voss", type: "email", name: "elena.voss@heron-logistics.example", aliases: ["e.voss@heron-logistics.example"], tags: ["email", "work"],
            summary: { en: "Professional address of Elena Voss.", fr: "Adresse professionnelle d'Elena Voss." },
            attrs: [attr("provider", "Heron Logistics mail", "2019-03-01", A, "s11")] },
        { id: "email-lindqvist", type: "email", name: "m.lindqvist@northgate-holdings.example", aliases: [], tags: ["email", "work"],
            summary: { en: "Professional address of Marcus Lindqvist.", fr: "Adresse professionnelle de Marcus Lindqvist." },
            attrs: [attr("provider", "Northgate mail", "2012-01-10", A, "s11")] },
        { id: "email-contact-heron", type: "email", name: "contact@heron-logistics.example", aliases: ["info@heron-logistics.example"], tags: ["email", "generic"],
            summary: { en: "Public contact address of the company.", fr: "Adresse de contact publique de la société." },
            attrs: [attr("provider", "Heron Logistics mail", "2014-03-12", A, "s11")] },
        { id: "phone-voss", type: "phone", name: "+1 555-0117", aliases: ["555-0117"], tags: ["phone", "mobile"],
            summary: { en: "Mobile number of Elena Voss (reserved fiction range).", fr: "Mobile d'Elena Voss (plage réservée à la fiction)." },
            attrs: [attr("operator", "Fictional Mobile", "2022-01-01", A, "s12"), attr("operator", "Other Telecom", "2025-03-01", B, "s12")] },
        { id: "phone-warehouse", type: "phone", name: "+33 1 99 00 12 12", aliases: ["01 99 00 12 12"], tags: ["phone", "landline"],
            summary: { en: "Landline of warehouse 12 (fiction range).", fr: "Ligne fixe de l'entrepôt 12 (plage fiction)." },
            attrs: [attr("type", "Landline", "2018-01-01", A, "s12")] },
        { id: "domain-heron", type: "domain", name: "heron-logistics.example", aliases: ["heron-logistics.example"], tags: ["domain", "web"],
            summary: { en: "Company website and mail domain.", fr: "Site web et domaine de messagerie de la société." },
            attrs: [attr("registrar", "Example Registrar", "2014-03-10", A, "s13"), attr("nameserver", "ns1.example.net", "2014-03-10", A, "s13"), attr("nameserver", "ns1.hosting-demo.example", "2024-11-02", B, "s13")] },
        { id: "domain-northgate", type: "domain", name: "northgate-holdings.example", aliases: [], tags: ["domain", "web"],
            summary: { en: "Holding company domain, parked since 2025.", fr: "Domaine de la holding, en sommeil depuis 2025." },
            attrs: [attr("registrar", "Example Registrar", "2012-01-05", A, "s13"), attr("status", "Parked", "2025-02-01", B, "s13")] },
        { id: "ip-heron-web", type: "ip", name: "192.0.2.44", aliases: [], tags: ["ip", "hosting"],
            summary: { en: "Web server of heron-logistics.example (documentation range).", fr: "Serveur web de heron-logistics.example (plage de documentation)." },
            attrs: [attr("asn", "AS64500 (example)", "2024-11-02", B, "s13"), attr("country", "Marlovia (fictional)", "2024-11-02", B, "s13")] },
        { id: "ip-vpn", type: "ip", name: "198.51.100.7", aliases: [], tags: ["ip", "vpn"],
            summary: { en: "VPN exit used to post the leaked schedule (documentation range).", fr: "Sortie VPN utilisée pour poster le planning fuité (plage de documentation)." },
            attrs: [attr("service", "Commercial VPN", "2024-08-03", B, "s10")] },
    ];

    function rel(id, from, to, type, since, source, extra) { return Object.assign({ id: "r" + id, from: from, to: to, type: type, since: since, source: source }, extra || {}); }
    const relations = [
        rel(1, "elena-voss", "heron-logistics", "works_for", "2019-03-01", "s02", { note: "Operations director since 2023-09" }),
        rel(2, "oliver-finch", "heron-logistics", "works_for", "2017-03-01", "s02"),
        rel(3, "marcus-lindqvist", "northgate-holdings", "owns", "2012-01-10", "s01", { note: "100%" }),
        rel(4, "northgate-holdings", "heron-logistics", "owns", "2016-06-01", "s01", { note: "70%" }),
        rel(5, "marcus-lindqvist", "heron-logistics", "director_of", "2016-06-01", "s01"),
        rel(6, "tomas-brandt", "heron-logistics", "contractor_of", "2020-01-01", "s07"),
        rel(7, "hugo-delmas", "marlowe-port-authority", "works_for", "2011-02-01", "s06"),
        rel(8, "yara-okonkwo", "marlowe-port-authority", "works_for", "2016-04-01", "s04"),
        rel(9, "ines-carvalho", "tidewater-insurance", "works_for", "2020-08-01", "s08"),
        rel(10, "heron-logistics", "tidewater-insurance", "client_of", "2018-01-01", "s08", { note: "Cargo insurance policy" }),
        rel(11, "nadia-rahal", "elena-voss", "interviewed", "2025-11-12", "s09"),
        rel(12, "elena-voss", "marcus-lindqvist", "reports_to", "2019-03-01", "s02"),
        rel(13, "elena-voss", "tomas-brandt", "knows", "2020-01-01", "s05", { note: "Frequent calls" }),
        rel(14, "elena-voss", "hugo-delmas", "met_with", "2025-09-18", "s06", { note: "Seen together at the customs office" }),
        rel(15, "oliver-finch", "warehouse-12", "keyholder_of", "2017-03-01", "s02"),
        rel(16, "heron-logistics", "warehouse-12", "operates", "2018-01-01", "s01"),
        rel(17, "warehouse-12", "marlowe-harbour", "located_at", "2018-01-01", "s01"),
        rel(18, "marlowe-port-authority", "marlowe-harbour", "operates", "1998-01-01", "s06"),
        rel(19, "northgate-holdings", "greywater-office", "located_at", "2012-01-10", "s01"),
        rel(20, "elena-voss", "marlowe-harbour", "lives_in", "2024-02-15", "s05"),
        rel(21, "tomas-brandt", "port-alder", "lives_in", "2010-01-01", "s05"),
        rel(22, "elena-voss", "port-alder", "lived_in", "2021-05-10", "s05", { until: "2024-02-15" }),
        rel(23, "elena-voss", "email-voss", "uses", "2019-03-01", "s11"),
        rel(24, "marcus-lindqvist", "email-lindqvist", "uses", "2012-01-10", "s11"),
        rel(25, "heron-logistics", "email-contact-heron", "uses", "2014-03-12", "s11"),
        rel(26, "elena-voss", "phone-voss", "uses", "2022-01-01", "s12"),
        rel(27, "warehouse-12", "phone-warehouse", "uses", "2018-01-01", "s12"),
        rel(28, "elena-voss", "acct-bluejay", "uses", "2023-01-01", "s10", { note: "Shared profile photo" }),
        rel(29, "tomas-brandt", "acct-tide-runner", "uses", "2019-04-01", "s10"),
        rel(30, "northgate-holdings", "acct-northgate-shop", "uses", "2021-01-01", "s03"),
        rel(31, "heron-logistics", "domain-heron", "registered", "2014-03-10", "s13"),
        rel(32, "northgate-holdings", "domain-northgate", "registered", "2012-01-05", "s13"),
        rel(33, "domain-heron", "ip-heron-web", "resolves_to", "2024-11-02", "s13"),
        rel(34, "acct-heronwatch", "ip-vpn", "connected_from", "2024-08-03", "s10"),
        rel(35, "acct-heronwatch", "oliver-finch", "possibly", "2024-08-03", "s10", { note: "Style analysis only, unconfirmed" }),
        rel(36, "yara-okonkwo", "warehouse-12", "witnessed", "2024-10-17", "s04"),
        rel(37, "yara-okonkwo", "nadia-rahal", "gave_statement_to", "2025-11-05", "s09"),
        rel(38, "tomas-brandt", "marlowe-harbour", "moors_at", "2020-01-01", "s07"),
        rel(39, "ines-carvalho", "elena-voss", "requested_documents_from", "2025-11-20", "s08"),
        rel(40, "marcus-lindqvist", "tomas-brandt", "paid", "2025-06-30", "s03", { note: "Transfer of 18,500 (invoice copy)" }),
    ];

    function ev(id, date, time, kind, en, fr, ents, source) { return { id: "t" + id, date: date, time: time, kind: kind, title: { en: en, fr: fr }, entities: ents, source: source }; }
    const timeline = [
        ev(1, "2012-01-10", "", "legal", "Northgate Holdings is registered in Greywater", "Northgate Holdings est immatriculée à Greywater", ["northgate-holdings", "marcus-lindqvist"], "s01"),
        ev(2, "2014-03-12", "", "legal", "Heron Logistics is registered", "Heron Logistics est immatriculée", ["heron-logistics"], "s01"),
        ev(3, "2016-06-01", "", "legal", "Northgate takes 70% of Heron Logistics", "Northgate prend 70 % de Heron Logistics", ["northgate-holdings", "heron-logistics", "marcus-lindqvist"], "s01"),
        ev(4, "2018-01-01", "", "contact", "Heron Logistics rents warehouse 12", "Heron Logistics loue l'entrepôt 12", ["heron-logistics", "warehouse-12"], "s01"),
        ev(5, "2019-03-01", "", "contact", "Elena Voss joins Heron Logistics", "Elena Voss rejoint Heron Logistics", ["elena-voss", "heron-logistics"], "s02"),
        ev(6, "2020-01-01", "", "contact", "Captain Brandt starts a contract with Heron Logistics", "Le capitaine Brandt démarre un contrat avec Heron Logistics", ["tomas-brandt", "heron-logistics"], "s07"),
        ev(7, "2023-09-01", "", "contact", "Elena Voss becomes operations director", "Elena Voss devient directrice des opérations", ["elena-voss"], "s02"),
        ev(8, "2024-02-15", "", "travel", "Elena Voss moves to Marlowe Harbour", "Elena Voss s'installe à Marlowe Harbour", ["elena-voss", "marlowe-harbour"], "s05"),
        ev(9, "2024-08-03", "22:14", "publication", "The account heronwatch posts the loading schedule", "Le compte heronwatch poste le planning de chargement", ["acct-heronwatch", "ip-vpn"], "s10"),
        ev(10, "2024-09-20", "", "incident", "One camera of warehouse 12 stops working", "Une caméra de l'entrepôt 12 cesse de fonctionner", ["warehouse-12"], "s04"),
        ev(11, "2024-10-17", "01:40", "incident", "Night loading seen at warehouse 12 by Yara Okonkwo", "Chargement de nuit vu à l'entrepôt 12 par Yara Okonkwo", ["yara-okonkwo", "warehouse-12", "tomas-brandt"], "s04"),
        ev(12, "2024-10-18", "06:30", "travel", "The Blue Heron II leaves Marlowe Harbour", "Le Blue Heron II quitte Marlowe Harbour", ["tomas-brandt", "marlowe-harbour"], "s07"),
        ev(13, "2024-11-02", "", "publication", "heron-logistics.example moves to a new host", "heron-logistics.example change d'hébergeur", ["domain-heron", "ip-heron-web"], "s13"),
        ev(14, "2025-01-14", "", "transaction", "Heron Logistics declares a container of machine parts", "Heron Logistics déclare un conteneur de pièces mécaniques", ["heron-logistics", "elena-voss", "hugo-delmas"], "s06"),
        ev(15, "2025-02-01", "", "publication", "northgate-holdings.example is parked", "northgate-holdings.example est mis en sommeil", ["domain-northgate", "northgate-holdings"], "s13"),
        ev(16, "2025-03-01", "", "contact", "Elena Voss changes mobile operator", "Elena Voss change d'opérateur mobile", ["elena-voss", "phone-voss"], "s12"),
        ev(17, "2025-04-22", "", "transaction", "Customs inspection of a container stamped without opening", "Contrôle douanier d'un conteneur tamponné sans ouverture", ["hugo-delmas", "heron-logistics"], "s06"),
        ev(18, "2025-06-30", "", "transaction", "Transfer from Marcus Lindqvist to Tomas Brandt", "Virement de Marcus Lindqvist à Tomas Brandt", ["marcus-lindqvist", "tomas-brandt"], "s03"),
        ev(19, "2025-08-09", "", "contact", "Elena Voss and Tomas Brandt call 14 times in one week", "Elena Voss et Tomas Brandt s'appellent 14 fois en une semaine", ["elena-voss", "tomas-brandt", "phone-voss"], "s12"),
        ev(20, "2025-09-18", "10:05", "contact", "Elena Voss meets Hugo Delmas at the customs office", "Elena Voss rencontre Hugo Delmas au bureau des douanes", ["elena-voss", "hugo-delmas"], "s06"),
        ev(21, "2025-10-02", "", "incident", "A container of 40 crates is reported missing", "Un conteneur de 40 caisses est déclaré manquant", ["heron-logistics", "warehouse-12"], "s08"),
        ev(22, "2025-10-03", "", "legal", "Heron Logistics files a loss claim with Tidewater Insurance", "Heron Logistics dépose une déclaration de sinistre chez Tidewater Insurance", ["heron-logistics", "tidewater-insurance", "ines-carvalho"], "s08"),
        ev(23, "2025-10-10", "", "contact", "Oliver Finch is asked for the warehouse key log", "Oliver Finch doit fournir le registre des clés de l'entrepôt", ["oliver-finch", "warehouse-12"], "s02"),
        ev(24, "2025-10-28", "", "publication", "The Marlowe Courier publishes the first article", "The Marlowe Courier publie le premier article", ["nadia-rahal"], "s09"),
        ev(25, "2025-11-05", "", "contact", "Yara Okonkwo gives a statement to Nadia Rahal", "Yara Okonkwo témoigne auprès de Nadia Rahal", ["yara-okonkwo", "nadia-rahal"], "s09"),
        ev(26, "2025-11-12", "", "contact", "Nadia Rahal interviews Elena Voss", "Nadia Rahal interroge Elena Voss", ["nadia-rahal", "elena-voss"], "s09"),
        ev(27, "2025-11-20", "", "legal", "Inès Carvalho asks Heron Logistics for the customs forms", "Inès Carvalho demande à Heron Logistics les formulaires de douane", ["ines-carvalho", "elena-voss"], "s08"),
        ev(28, "2025-12-04", "", "publication", "The social account bluejay_ops goes private", "Le compte social bluejay_ops passe en privé", ["acct-bluejay", "elena-voss"], "s10"),
        ev(29, "2026-01-15", "", "legal", "Tidewater Insurance suspends payment of the claim", "Tidewater Insurance suspend le paiement du sinistre", ["tidewater-insurance", "heron-logistics"], "s08"),
        ev(30, "2026-02-09", "", "incident", "Hugo Delmas is moved to another office", "Hugo Delmas est muté dans un autre bureau", ["hugo-delmas", "marlowe-port-authority"], "s06"),
        ev(31, "2026-03-21", "", "contact", "A second night loading is reported by an anonymous call", "Un second chargement de nuit est signalé par un appel anonyme", ["warehouse-12"], "s14"),
        ev(32, "2026-04-30", "", "publication", "The ship tracking export shows the Blue Heron II turned off its transponder", "L'export de suivi AIS montre que le Blue Heron II a coupé son transpondeur", ["tomas-brandt"], "s07"),
        ev(33, "2026-06-12", "", "legal", "A court asks for the harbour camera recordings", "Un tribunal demande les enregistrements des caméras du port", ["marlowe-port-authority", "warehouse-12"], "s14"),
        ev(34, "2026-07-08", "", "transaction", "Northgate Holdings pays an unusual invoice to a ship-supply portal", "Northgate Holdings règle une facture inhabituelle à un portail d'avitaillement", ["northgate-holdings", "acct-northgate-shop"], "s03"),
        ev(35, "2026-09-03", "", "contact", "Elena Voss changes her residence record to Marlowe Harbour (new address)", "Elena Voss modifie sa résidence à Marlowe Harbour (nouvelle adresse)", ["elena-voss"], "s05"),
        ev(36, "2026-10-14", "", "incident", "Warehouse 12 key log shows an entry on the night of 17 October 2024", "Le registre des clés de l'entrepôt 12 montre une entrée la nuit du 17 octobre 2024", ["warehouse-12", "oliver-finch"], "s02"),
        ev(37, "2026-11-02", "", "travel", "Tomas Brandt is seen back at Marlowe Harbour", "Tomas Brandt est revu à Marlowe Harbour", ["tomas-brandt", "marlowe-harbour"], "s14"),
        ev(38, "2026-11-19", "", "legal", "Marcus Lindqvist is summoned as a witness", "Marcus Lindqvist est convoqué comme témoin", ["marcus-lindqvist"], "s14"),
        ev(39, "2026-11-27", "", "publication", "The Marlowe Courier publishes a follow-up article", "The Marlowe Courier publie un article de suivi", ["nadia-rahal", "heron-logistics"], "s09"),
        ev(40, "2026-12-01", "", "contact", "Oliver Finch asks to speak with the investigator", "Oliver Finch demande à parler à l'enquêteur", ["oliver-finch"], "s02"),
    ];

    function src(id, title, kind, date, reliability, en, fr) { return { id: id, title: title, kind: kind, date: date, reliability: reliability, note: { en: en, fr: fr } }; }
    const sources = [
        src("s01", "Company registry extract (Heron Logistics, Northgate Holdings)", "registry", "2025-10-20", "verified", "Official extract: owners, directors, addresses.", "Extrait officiel : propriétaires, dirigeants, adresses."),
        src("s02", "Heron Logistics staff list and key log", "document", "2026-10-14", "verified", "Provided by the company under a legal request.", "Fourni par la société sur demande légale."),
        src("s03", "Invoice and bank transfer copies", "document", "2025-07-02", "probable", "Copies without original letterhead, amounts coherent with the accounts.", "Copies sans en-tête original, montants cohérents avec les comptes."),
        src("s04", "Statement of Yara Okonkwo and camera log", "statement", "2024-10-25", "probable", "A first-hand witness; the camera log has a gap.", "Témoin direct ; le journal des caméras comporte un trou."),
        src("s05", "Municipal residence records", "registry", "2025-11-03", "verified", "Residence declarations of Port-Alder and Marlowe Harbour.", "Déclarations de résidence de Port-Alder et Marlowe Harbour."),
        src("s06", "Customs office register", "registry", "2025-04-30", "verified", "Stamped forms and inspector rota.", "Formulaires tamponnés et planning des inspecteurs."),
        src("s07", "Ship tracking export (AIS) of the Blue Heron II", "export", "2026-05-02", "verified", "Positions and transponder gaps.", "Positions et trous de transpondeur."),
        src("s08", "Tidewater Insurance claim file", "document", "2026-01-20", "verified", "Loss claim, correspondence and policy.", "Déclaration de sinistre, correspondance et police."),
        src("s09", "Articles of The Marlowe Courier", "press", "2026-11-27", "probable", "Published press; quotes not independently checked.", "Presse publiée ; citations non vérifiées indépendamment."),
        src("s10", "Social and forum posts (archived pages)", "web", "2025-12-05", "probable", "Archived copies; attribution of the accounts is partly inferred.", "Copies archivées ; l'attribution des comptes est en partie déduite."),
        src("s11", "Email headers of three messages", "export", "2025-10-12", "verified", "Headers authenticated with the mail server.", "En-têtes authentifiés avec le serveur de messagerie."),
        src("s12", "Telephone call detail records", "export", "2025-08-20", "verified", "Operator export for two numbers.", "Export opérateur pour deux numéros."),
        src("s13", "DNS and hosting history of the two domains", "export", "2025-02-10", "verified", "Passive DNS and registrar records.", "DNS passif et enregistrements du registraire."),
        src("s14", "Anonymous tips and street rumours", "rumor", "2026-11-02", "rumor", "Unverified: kept for leads only, never as proof.", "Non vérifié : conservé comme piste, jamais comme preuve."),
    ];

    XN.i18n.register({
        en: {
            "search.section.entities": "Entities", "search.section.timeline": "Timeline", "search.section.sources": "Sources", "search.section.relations": "Relations",
            "profiler.type.person": "Person", "profiler.type.org": "Organisation", "profiler.type.place": "Place", "profiler.type.account": "Account", "profiler.type.email": "Email",
            "profiler.type.phone": "Phone", "profiler.type.domain": "Domain", "profiler.type.ip": "IP address",
            "profiler.kind.contact": "Contact", "profiler.kind.transaction": "Transaction", "profiler.kind.travel": "Travel", "profiler.kind.publication": "Publication", "profiler.kind.incident": "Incident", "profiler.kind.legal": "Legal",
            "profiler.reliability.verified": "Verified", "profiler.reliability.probable": "Probable", "profiler.reliability.rumor": "Rumour",
            "profiler.source.kind.registry": "Registry", "profiler.source.kind.document": "Document", "profiler.source.kind.statement": "Statement", "profiler.source.kind.export": "Export",
            "profiler.source.kind.press": "Press", "profiler.source.kind.web": "Web", "profiler.source.kind.rumor": "Rumour",
            "profiler.rel.works_for": "works for", "profiler.rel.owns": "owns", "profiler.rel.director_of": "director of", "profiler.rel.contractor_of": "contractor of", "profiler.rel.client_of": "client of",
            "profiler.rel.interviewed": "interviewed", "profiler.rel.reports_to": "reports to", "profiler.rel.knows": "knows", "profiler.rel.met_with": "met with", "profiler.rel.keyholder_of": "keyholder of",
            "profiler.rel.operates": "operates", "profiler.rel.located_at": "located at", "profiler.rel.lives_in": "lives in", "profiler.rel.lived_in": "lived in", "profiler.rel.uses": "uses",
            "profiler.rel.registered": "registered", "profiler.rel.resolves_to": "resolves to", "profiler.rel.connected_from": "connected from", "profiler.rel.possibly": "possibly is", "profiler.rel.witnessed": "witnessed",
            "profiler.rel.gave_statement_to": "gave a statement to", "profiler.rel.moors_at": "moors at", "profiler.rel.requested_documents_from": "requested documents from", "profiler.rel.paid": "paid",
        },
        fr: {
            "search.section.entities": "Entités", "search.section.timeline": "Chronologie", "search.section.sources": "Sources", "search.section.relations": "Relations",
            "profiler.type.person": "Personne", "profiler.type.org": "Organisation", "profiler.type.place": "Lieu", "profiler.type.account": "Compte", "profiler.type.email": "E-mail",
            "profiler.type.phone": "Téléphone", "profiler.type.domain": "Domaine", "profiler.type.ip": "Adresse IP",
            "profiler.kind.contact": "Contact", "profiler.kind.transaction": "Transaction", "profiler.kind.travel": "Déplacement", "profiler.kind.publication": "Publication", "profiler.kind.incident": "Incident", "profiler.kind.legal": "Juridique",
            "profiler.reliability.verified": "Vérifiée", "profiler.reliability.probable": "Probable", "profiler.reliability.rumor": "Rumeur",
            "profiler.source.kind.registry": "Registre", "profiler.source.kind.document": "Document", "profiler.source.kind.statement": "Témoignage", "profiler.source.kind.export": "Export",
            "profiler.source.kind.press": "Presse", "profiler.source.kind.web": "Web", "profiler.source.kind.rumor": "Rumeur",
            "profiler.rel.works_for": "travaille pour", "profiler.rel.owns": "possède", "profiler.rel.director_of": "dirige", "profiler.rel.contractor_of": "prestataire de", "profiler.rel.client_of": "client de",
            "profiler.rel.interviewed": "a interrogé", "profiler.rel.reports_to": "rend compte à", "profiler.rel.knows": "connaît", "profiler.rel.met_with": "a rencontré", "profiler.rel.keyholder_of": "détient les clés de",
            "profiler.rel.operates": "exploite", "profiler.rel.located_at": "situé à", "profiler.rel.lives_in": "habite à", "profiler.rel.lived_in": "habitait à", "profiler.rel.uses": "utilise",
            "profiler.rel.registered": "a enregistré", "profiler.rel.resolves_to": "pointe vers", "profiler.rel.connected_from": "connecté depuis", "profiler.rel.possibly": "serait", "profiler.rel.witnessed": "a vu",
            "profiler.rel.gave_statement_to": "a témoigné auprès de", "profiler.rel.moors_at": "est amarré à", "profiler.rel.requested_documents_from": "a demandé des documents à", "profiler.rel.paid": "a payé",
        },
    });

    /* ---------- free-text values: bilingual {en, fr} (names, e-mails, phones, URLs, codes and numbers stay as they are) ---------- */
    const FR = {
        "Dispatcher": "Répartiteur", "Operations director": "Directrice des opérations", "Marlovian": "Marlovienne", "Founder and CEO": "Fondateur et PDG",
        "English, Swedish": "Anglais, suédois", "Crane operator": "Grutière", "Night shift": "Équipe de nuit", "Ship captain": "Capitaine de navire",
        "Claims adjuster": "Experte sinistres", "Customs inspector": "Inspecteur des douanes", "Senior customs inspector": "Inspecteur principal des douanes",
        "Reporter": "Journaliste", "Warehouse supervisor": "Chef d'entrepôt", "Active": "Actif", "Public body": "Organisme public",
        "51.0000, -1.0000 (fictional)": "51,0000, -1,0000 (fictif)", "12 East Quay, Marlowe Harbour": "12 quai Est, Marlowe Harbour",
        "40 km from Marlowe Harbour": "40 km de Marlowe Harbour", "Chirp (fictional)": "Chirp (fictif)", "Dockside forum": "Forum Dockside", "Unknown": "Inconnu",
        "Ship-supply portal": "Portail d'avitaillement", "Heron Logistics mail": "Messagerie Heron Logistics", "Northgate mail": "Messagerie Northgate",
        "Landline": "Ligne fixe", "Parked": "Parqué", "AS64500 (example)": "AS64500 (exemple)", "Marlovia (fictional)": "Marlovie (fictive)", "Commercial VPN": "VPN commercial",
        "Operations director since 2023-09": "Directrice des opérations depuis 2023-09", "100%": "100 %", "70%": "70 %", "Cargo insurance policy": "Police d'assurance cargaison",
        "Frequent calls": "Appels fréquents", "Seen together at the customs office": "Vus ensemble au bureau des douanes", "Shared profile photo": "Photo de profil partagée",
        "Style analysis only, unconfirmed": "Analyse de style uniquement, non confirmée", "Transfer of 18,500 (invoice copy)": "Virement de 18 500 (copie de facture)",
        "Company registry extract (Heron Logistics, Northgate Holdings)": "Extrait du registre des sociétés (Heron Logistics, Northgate Holdings)",
        "Heron Logistics staff list and key log": "Liste du personnel de Heron Logistics et registre des clés", "Invoice and bank transfer copies": "Copies de factures et de virements bancaires",
        "Statement of Yara Okonkwo and camera log": "Déclaration de Yara Okonkwo et journal des caméras", "Municipal residence records": "Registres municipaux de résidence",
        "Customs office register": "Registre du bureau des douanes", "Ship tracking export (AIS) of the Blue Heron II": "Export de suivi (AIS) du Blue Heron II",
        "Tidewater Insurance claim file": "Dossier de sinistre Tidewater Insurance", "Articles of The Marlowe Courier": "Articles de The Marlowe Courier",
        "Social and forum posts (archived pages)": "Messages de réseaux et de forums (pages archivées)", "Email headers of three messages": "En-têtes de trois e-mails",
        "Telephone call detail records": "Relevés détaillés d'appels téléphoniques", "DNS and hosting history of the two domains": "Historique DNS et hébergement des deux domaines",
        "Anonymous tips and street rumours": "Signalements anonymes et rumeurs de quartier",
    };
    function bi(value) { return typeof value === "string" && FR[value] ? { en: value, fr: FR[value] } : value; }
    entities.forEach(function (e) { e.attrs.forEach(function (a) { a.value = bi(a.value); }); });
    relations.forEach(function (r) { if (r.note) { r.note = bi(r.note); } });
    sources.forEach(function (x) { x.title = bi(x.title); });

    const TYPE_ICON = { person: "user", org: "building", place: "pin", account: "fingerprint", email: "inbox", phone: "phone", domain: "globe", ip: "database" };

    XN.data.register("profiler", {
        base: { name: "Case Blue Heron", owner: "Investigation desk", created: "2025-10-03" },
        entities: entities, relations: relations, timeline: timeline, sources: sources, typeIcon: TYPE_ICON,
    });

    /* Search provider: entities (with aliases + current attribute values), timeline events, sources. Nothing secret here. */
    XN.search.register("profiler", function (data) {
        const docs = [];
        const byId = XN.util.byId;
        data.entities.forEach(function (e) {
            docs.push({ id: "entity:" + e.id, section: "entities", title: e.name, tags: e.tags.concat([e.type]), route: XN.router.href("profiler.entity", e.id), icon: TYPE_ICON[e.type] || "user",
                meta: XN.t("profiler.type." + e.type), fields: { alias: e.aliases.join(" "), subtitle: XN.t("profiler.type." + e.type), body: XN.i18n.pick(e.summary) + " " + e.attrs.map(function (a) { return a.key + " " + XN.i18n.pick(a.value); }).join(" ") } });
        });
        data.timeline.forEach(function (t) {
            const names = t.entities.map(function (id) { const e = byId(data.entities, id); return e ? e.name : id; });
            docs.push({ id: "event:" + t.id, section: "timeline", title: XN.i18n.pick(t.title), tags: [t.kind], route: XN.router.href("profiler.timeline", t.id), icon: "clock", meta: t.date,
                fields: { alias: t.date, body: names.join(" ") } });
        });
        data.sources.forEach(function (s) {
            docs.push({ id: "source:" + s.id, section: "sources", title: XN.i18n.pick(s.title), tags: [s.kind, s.reliability], route: XN.router.href("profiler.sources", s.id), icon: "archive", meta: XN.t("profiler.reliability." + s.reliability),
                fields: { body: XN.i18n.pick(s.note) + " " + s.date } });
        });
        return docs;
    });
})();
