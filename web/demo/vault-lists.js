/* xnote POC - FAKE DATA of the Vault password audit: the leaked / common password lists the audit compares against, locally.
   Everything is simulated: the "cached" lists below are tiny demo subsets (the declared sizes are those of the real lists), the
   words are generic and public (they are what a leak list is made of), nothing is downloaded and nothing leaves the device.
   No DOM, no XN dependency: it loads in the browser (window.XN.vaultLists) and in node (tests/vault/vault.test.js).

   list {id, kind, leak?, common?, netId?, host, license, declared, updated, words[], name {en, fr}, text {en, fr}}
     kind: "range"    Pwned Passwords range API (k-anonymity): the SHA-1 prefix leaves, the suffixes are compared here (HIBP)
           "words"    a word list cached on the device
           "patterns" keyboard walks, sequences, first names and dates generated here (no download)
           "custom"   the user's own words
     leak: a hit means the password is known from a breach; common: a hit means it is a very common password. */
(function () {
    "use strict";

    const S = {};

    /* ordered by popularity (rank 1 first) */
    const SECLISTS = ["password", "123456", "12345678", "123456789", "qwerty", "abc123", "password1", "111111", "1234567", "iloveyou", "adobe123", "123123", "admin", "welcome",
        "login", "letmein", "monkey", "dragon", "sunshine", "master", "football", "baseball", "shadow", "superman", "trustno1", "passw0rd", "hello", "freedom", "whatever",
        "princess", "michael", "jordan", "ashley", "charlie", "starwars", "summer", "winter", "qwertyuiop", "mustang", "access", "flower", "hunter", "secret", "cheese",
        "computer", "cookie", "banana", "killer", "soccer", "harley", "ranger", "thomas", "tigger", "pepper", "joshua", "matrix", "internet", "service", "batman", "pass",
        "test", "guest", "changeme", "default", "azerty", "motdepasse", "bonjour", "soleil", "marseille", "doudou", "chocolat", "liverpool", "arsenal", "mercedes"];

    const ROCKYOU = ["123456", "12345", "123456789", "password", "iloveyou", "princess", "1234567", "rockyou", "12345678", "abc123", "nicole", "daniel", "babygirl", "monkey",
        "lovely", "jessica", "654321", "michael", "ashley", "qwerty", "111111", "iloveu", "000000", "michelle", "tigger", "sunshine", "chocolate", "password1", "password123", "soccer",
        "anthony", "friends", "butterfly", "purple", "angel", "jordan", "liverpool", "justin", "loveme", "123123", "football", "secret", "andrea", "carlos", "jennifer",
        "joshua", "bubbles", "1234567890", "superman", "hannah", "amanda", "loveyou", "pretty", "basketball", "andrew", "angels", "tweety", "flower", "hello", "elizabeth",
        "tinkerbell", "charlie", "samantha", "barbie", "chelsea", "lovers", "teamo", "jasmine", "brandon", "666666", "shadow", "melissa", "matthew", "robert", "danielle",
        "forever", "family", "jonathan", "987654321", "computer", "whatever", "dragon", "vanessa", "cookie", "naruto", "summer", "sweety", "joseph", "junior", "softball",
        "taylor", "yellow", "lauren", "mickey", "alexis", "jesus", "william", "thomas", "beautiful", "mylove", "patrick", "iloveme", "destiny", "christian", "121212",
        "america", "dancer", "monica", "richard", "112233", "princess1", "555555", "diamond", "steven", "rangers", "orange", "789456", "999999", "nathan", "snoopy",
        "gabriel", "hunter", "cherry", "killer", "buster", "george", "rachel", "159753", "arsenal", "dolphin", "heather", "david", "ginger", "peanut", "sweetie", "222222",
        "victoria", "honey", "pokemon", "maggie", "chicken", "pepper", "rainbow", "kisses", "heaven", "baseball", "martin", "december", "garfield", "tiffany", "nicholas"];

    /* the hashed passwords of the simulated range API (the real service holds hundreds of millions): case matters here */
    const HIBP = ["password", "123456", "qwerty", "letmein", "P@ssw0rd", "Password1", "Passw0rd!", "Welcome1", "Summer2024!", "Winter2025", "Spring2023!", "iloveyou1",
        "Admin123", "Test1234", "Monkey123", "Dragon2024", "Football1", "Princess1", "Qwerty123", "Changeme1", "Sunshine1!", "Master123", "Hello123", "Trustno1!",
        "LetMeIn!", "Pa$$w0rd", "password123", "Passw0rd", "P@55w0rd", "Abc12345", "Welcome123!", "Azerty123", "Soleil2024", "Bonjour123", "1q2w3e4r", "zaq12wsx"];

    const WALKS = ["qwerty", "qwertz", "azerty", "asdfgh", "asdfghjkl", "zxcvbn", "zxcvbnm", "qazwsx", "qazwsxedc", "1qaz2wsx", "1q2w3e4r", "1q2w3e4r5t", "qweasd", "qweasdzxc",
        "poiuyt", "lkjhgf", "mnbvcx", "123qwe", "qwe123", "q1w2e3r4", "zaq12wsx", "789456123", "147258369", "159753", "azertyuiop", "qsdfgh", "wxcvbn"];
    const SEQUENCES = ["abcdef", "abcdefgh", "abcdefghi", "abc123", "123abc", "aaaaaa", "a1b2c3", "000000", "111111", "121212", "654321", "987654321", "123456789", "12345", "1234"];
    const NAMES = ["alexander", "charlotte", "benjamin", "isabella", "sebastian", "valentina", "christopher", "margaret", "catherine", "nathalie", "sophie", "camille", "lucas",
        "jonathan", "emilie", "thomas", "julien", "antoine", "january", "february", "march", "april", "august", "september", "october", "november", "december", "spring", "autumn"];

    S.lists = [
        { id: "hibp", kind: "range", leak: true, netId: "pwned-passwords", host: "api.pwnedpasswords.com", license: "service terms", declared: 847000000, updated: "2026-11-20", words: HIBP,
            name: { en: "Pwned Passwords (k-anonymity range API)", fr: "Pwned Passwords (API par plages, k-anonymat)" },
            text: { en: "Only the first 5 characters of the password's SHA-1 leave the device (for example 5BAA6). The service answers with every hash suffix of that range and the suffixes are compared here: it never learns which one is yours.",
                fr: "Seuls les 5 premiers caractères du SHA-1 du mot de passe quittent l'appareil (par exemple 5BAA6). Le service répond avec tous les suffixes de cette plage et la comparaison se fait ici : il ne sait jamais lequel est le vôtre." } },
        { id: "seclists", kind: "words", common: true, host: "raw.githubusercontent.com (SecLists)", license: "MIT", declared: 10000, updated: "2026-11-02", words: SECLISTS,
            name: { en: "SecLists common passwords", fr: "SecLists : mots de passe courants" },
            text: { en: "The most used passwords, cached on the device and compared locally.", fr: "Les mots de passe les plus utilisés, gardés sur l'appareil et comparés ici." } },
        { id: "rockyou", kind: "words", leak: true, host: "mirror.example (rockyou-style list)", license: "public leak", declared: 14344391, updated: "2026-10-12", words: ROCKYOU,
            name: { en: "rockyou-style leak", fr: "Fuite de type rockyou" },
            text: { en: "Passwords exposed by a famous breach (demo subset of the real list), cached on the device.", fr: "Mots de passe exposés par une fuite célèbre (extrait de démonstration), gardés sur l'appareil." } },
        { id: "patterns", kind: "patterns", common: true, host: "", license: "built in", declared: 0, updated: "2026-12-02", words: WALKS.concat(SEQUENCES, NAMES),
            name: { en: "Keyboard walks, dates and names", fr: "Parcours de clavier, dates et prénoms" },
            text: { en: "Generated on the device: keyboard walks (qwerty, 1qaz2wsx), sequences, first names, months, birth dates and years.", fr: "Généré sur l'appareil : parcours de clavier (azerty, 1qaz2wsx), suites, prénoms, mois, dates de naissance et années." } },
        { id: "custom", kind: "custom", host: "", license: "yours", declared: 0, updated: "2026-12-02", words: ["alexdemo", "personalvault", "tinkerer"],
            name: { en: "Your own words", fr: "Vos propres mots" },
            text: { en: "Names, pets, places, anything personal an attacker would try first. Stays on the device.", fr: "Prénoms, animaux, lieux, tout ce qui est personnel et qu'un attaquant essaierait en premier. Reste sur l'appareil." } },
    ];
    S.byId = {};
    S.lists.forEach(function (l) { S.byId[l.id] = l; });

    /* the shape of a date used as a password: ddmmyyyy / ddmmyy / yyyymmdd and a lone year */
    S.DATE_RES = [/^(0[1-9]|[12]\d|3[01])[/.\-]?(0[1-9]|1[0-2])[/.\-]?(19|20)\d\d$/, /^(19|20)\d\d[/.\-]?(0[1-9]|1[0-2])[/.\-]?(0[1-9]|[12]\d|3[01])$/, /^(19|20)\d\d$/];

    if (typeof window !== "undefined" && window.XN) { window.XN.vaultLists = S; }
    if (typeof module !== "undefined" && module.exports) { module.exports = S; }
})();
