/* xnote POC - the OSINT tool catalogue, pure (tests/profiler/osint.test.js): XN.profiler.osint. Names, licenses and install commands as
   plain text; every run and install is SIMULATED with deterministic fake data, nothing is executed or sent.
   A command is built with the input quoted for a POSIX shell; an input that a tool could read as an option is refused. */
(function () {
    "use strict";

    const XN = window.XN;
    const pr = XN.profiler = XN.profiler || {};
    const osint = pr.osint = {};

    osint.INPUTS = ["email", "username", "phone", "domain", "ip", "image", "place", "name"];
    osint.OSES = ["fedora", "debian", "arch", "macos", "windows"];
    /* which install methods an OS can use, best first */
    const METHODS_OF = {
        fedora: ["dnf", "pipx", "go", "cargo", "appimage", "binary"], debian: ["apt", "pipx", "go", "cargo", "appimage", "binary"],
        arch: ["pacman", "pipx", "go", "cargo", "appimage", "binary"], macos: ["brew", "pipx", "go", "cargo", "binary"], windows: ["exe", "pipx", "go", "cargo"],
    };
    const PATTERNS = {
        email: /^[^\s@-][^\s@]*@[^\s@]+\.[^\s@]+$/, username: /^[A-Za-z0-9_.@][A-Za-z0-9_.-]{0,63}$/, phone: /^\+?[0-9][0-9 ().-]{5,24}$/,
        domain: /^(?=.{3,253}$)[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?(\.[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?)+$/,
        ip: /^((25[0-5]|2[0-4]\d|1?\d?\d)(\.(25[0-5]|2[0-4]\d|1?\d?\d)){3}|[0-9A-Fa-f]{0,4}(:[0-9A-Fa-f]{0,4}){2,7})$/,
        image: /^[^-\u0000-\u001f][^\u0000-\u001f]*$/, place: /^[^-\u0000-\u001f][^\u0000-\u001f]*$/, name: /^[^-\u0000-\u001f][^\u0000-\u001f]*$/,
    };
    osint.valid = function (type, value) {
        const v = String(value || "").trim();
        return v.length > 0 && v.length <= 200 && !!PATTERNS[type] && PATTERNS[type].test(v);
    };
    osint.quote = function (value) {
        const v = String(value);
        return /^[A-Za-z0-9_@.+:,\/][A-Za-z0-9_@.+:,\/-]*$/.test(v) ? v : "'" + v.replace(/'/g, "'\\''") + "'";
    };

    function t(en, fr) { return { en: en, fr: fr }; }
    function local(id, name, license, inputs, cmd, what, install, extra) {
        return Object.assign({ id: id, name: name, license: license, mode: "local", inputs: inputs, cmd: cmd, what: what, install: install, sends: true, installed: false, version: "" }, extra || {});
    }
    function online(id, name, license, inputs, url, what, key) {
        return { id: id, name: name, license: license, mode: "online", inputs: inputs, url: url, what: what, key: key || "", sends: true, installed: true, install: {} };
    }
    const pipx = function (pkg) { return { pipx: "pipx install " + pkg }; };
    const go = function (path) { return "go install -v " + path + "@latest"; };

    /* cmd: {input type: template}, "{}" = the quoted input; url: template, "{}" = the URL-encoded input */
    osint.TOOLS = [
        local("holehe", "holehe", "GPL-3.0", ["email"], { email: "holehe --only-used {}" },
            t("Sites where an e-mail address has an account", "Les sites où une adresse e-mail a un compte"), pipx("holehe"), { installed: true, version: "1.61" }),
        local("h8mail", "h8mail", "BSD-3-Clause", ["email"], { email: "h8mail -t {}" },
            t("Breach and leak lookups for an address", "Recherche de fuites pour une adresse"), pipx("h8mail")),
        local("ghunt", "GHunt", "AGPL-3.0", ["email"], { email: "ghunt email {}" },
            t("Public Google account data of an address", "Données publiques du compte Google d'une adresse"), pipx("ghunt")),
        local("socialscan", "socialscan", "MPL-2.0", ["email", "username"], { email: "socialscan {}", username: "socialscan {}" },
            t("Whether a name or address is taken on large platforms", "Si un nom ou une adresse est pris sur les grandes plateformes"), pipx("socialscan")),
        local("maigret", "Maigret", "MIT", ["username"], { username: "maigret --timeout 10 {}" },
            t("Profiles with a user name on many sites", "Les profils portant un identifiant sur de nombreux sites"), pipx("maigret"), { installed: true, version: "0.5.0" }),
        local("sherlock", "Sherlock", "MIT", ["username"], { username: "sherlock --print-found {}" },
            t("Accounts with a user name on social networks", "Les comptes d'un identifiant sur les réseaux"), Object.assign(pipx("sherlock-project"), { dnf: "sudo dnf install sherlock-project", brew: "brew install sherlock" })),
        local("phoneinfoga", "PhoneInfoga", "GPL-3.0", ["phone"], { phone: "phoneinfoga scan -n {}" },
            t("Country, carrier and footprints of a number", "Pays, opérateur et traces d'un numéro"),
            { go: go("github.com/sundowndev/phoneinfoga/v2"), binary: "curl -sSLO https://github.com/sundowndev/phoneinfoga/releases/latest/download/phoneinfoga_Linux_x86_64.tar.gz", brew: "brew install phoneinfoga" }),
        local("theharvester", "theHarvester", "GPL-2.0", ["domain"], { domain: "theHarvester -d {} -b crtsh,duckduckgo" },
            t("Addresses, hosts and names of a domain", "Adresses, hôtes et noms d'un domaine"), Object.assign(pipx("theHarvester"), { apt: "sudo apt install theharvester" }), { installed: true, version: "4.6.0" }),
        local("amass", "Amass", "Apache-2.0", ["domain"], { domain: "amass enum -passive -d {}" },
            t("Sub-domains and network map of a domain", "Sous-domaines et carte réseau d'un domaine"),
            { apt: "sudo apt install amass", brew: "brew install amass", go: go("github.com/owasp-amass/amass/v4/..."), binary: "curl -sSLO https://github.com/owasp-amass/amass/releases/latest/download/amass_linux_amd64.zip" }),
        local("subfinder", "subfinder", "MIT", ["domain"], { domain: "subfinder -silent -d {}" },
            t("Passive sub-domain discovery", "Découverte passive de sous-domaines"), { go: go("github.com/projectdiscovery/subfinder/v2/cmd/subfinder"), brew: "brew install subfinder" }, { installed: true, version: "2.6.6" }),
        local("whois", "whois", "GPL-2.0", ["domain", "ip"], { domain: "whois {}", ip: "whois {}" },
            t("Registration record of a domain or an address", "Enregistrement d'un domaine ou d'une adresse"),
            { dnf: "sudo dnf install whois", apt: "sudo apt install whois", pacman: "sudo pacman -S whois", brew: "brew install whois", exe: "winget install Microsoft.Sysinternals.Whois" }, { installed: true, version: "5.6.3" }),
        local("dig", "dig", "MPL-2.0", ["domain", "ip"], { domain: "dig +noall +answer {} ANY", ip: "dig +short -x {}" },
            t("DNS records, reverse name", "Enregistrements DNS, nom inverse"),
            { dnf: "sudo dnf install bind-utils", apt: "sudo apt install bind9-dnsutils", pacman: "sudo pacman -S bind", brew: "brew install bind" }, { installed: true, version: "9.18" }),
        local("spiderfoot", "SpiderFoot", "MIT", ["domain", "ip", "email", "username", "phone", "name"],
            { domain: "spiderfoot -s {} -u passive", ip: "spiderfoot -s {} -u passive", email: "spiderfoot -s {} -u passive", username: "spiderfoot -s {} -u passive", phone: "spiderfoot -s {} -u passive", name: "spiderfoot -s {} -u passive" },
            t("Correlated collection from many modules", "Collecte corrélée par de nombreux modules"), Object.assign(pipx("spiderfoot"), { apt: "sudo apt install spiderfoot" })),
        local("reconng", "Recon-ng", "GPL-3.0", ["domain", "name"], { domain: "recon-cli -m recon/domains-hosts/hackertarget -o SOURCE={} -x", name: "recon-cli -m recon/companies-multi/whois_miner -o SOURCE={} -x" },
            t("Modular reconnaissance framework", "Cadre de reconnaissance modulaire"), Object.assign(pipx("recon-ng"), { apt: "sudo apt install recon-ng" })),
        local("exiftool", "ExifTool", "Artistic / GPL", ["image"], { image: "exiftool -G -a {}" },
            t("EXIF, GPS and dates of a file (nothing sent)", "EXIF, GPS et dates d'un fichier (rien n'est envoyé)"),
            { dnf: "sudo dnf install perl-Image-ExifTool", apt: "sudo apt install libimage-exiftool-perl", pacman: "sudo pacman -S perl-image-exiftool", brew: "brew install exiftool", exe: "winget install OliverBetz.ExifTool" },
            { installed: true, version: "12.76", sends: false }),
        online("hibp", "Have I Been Pwned", "service terms", ["email"], "https://haveibeenpwned.com/api/v3/breachedaccount/{}",
            t("Known breaches holding an address", "Les fuites connues contenant une adresse"), "HIBP_API_KEY"),
        online("hunter", "Hunter", "service terms", ["domain", "email"], "https://api.hunter.io/v2/domain-search?domain={}",
            t("Professional addresses of a domain", "Adresses professionnelles d'un domaine"), "HUNTER_API_KEY"),
        online("crtsh", "crt.sh", "service terms", ["domain"], "https://crt.sh/?q={}&output=json",
            t("Certificates and sub-domains", "Certificats et sous-domaines")),
        online("urlscan", "urlscan.io", "service terms", ["domain", "ip"], "https://urlscan.io/api/v1/search/?q={}",
            t("Public scans of a site: requests, screenshots", "Analyses publiques d'un site : requêtes, captures")),
        online("shodan", "Shodan", "service terms", ["ip"], "https://api.shodan.io/shodan/host/{}",
            t("Open ports and banners of an address", "Ports ouverts et bannières d'une adresse"), "SHODAN_API_KEY"),
        online("censys", "Censys", "service terms", ["ip", "domain"], "https://search.censys.io/api/v2/hosts/{}",
            t("Hosts and certificates seen on the Internet", "Hôtes et certificats vus sur Internet"), "CENSYS_API_KEY"),
        online("virustotal", "VirusTotal", "service terms", ["domain", "ip"], "https://www.virustotal.com/api/v3/search?query={}",
            t("Reputation and passive DNS", "Réputation et DNS passif"), "VT_API_KEY"),
        online("wayback", "Wayback Machine", "service terms", ["domain"], "https://web.archive.org/cdx/search/cdx?url={}&output=json",
            t("Archived versions of a site", "Versions archivées d'un site")),
        online("nominatim", "OpenStreetMap Nominatim", "ODbL", ["place"], "https://nominatim.openstreetmap.org/search?format=json&q={}",
            t("Coordinates and address of a place", "Coordonnées et adresse d'un lieu")),
        online("tineye", "TinEye", "service terms", ["image"], "https://tineye.com/search?url={}",
            t("Other copies of a picture on the web", "Autres copies d'une image sur le web")),
        online("wikidata", "Wikidata", "CC0", ["name"], "https://www.wikidata.org/w/api.php?action=wbsearchentities&language=en&format=json&search={}",
            t("Public figures and companies", "Personnalités et entreprises")),
    ];
    osint.get = function (id) { return osint.TOOLS.filter(function (x) { return x.id === id; })[0] || null; };
    osint.forInput = function (type) { return osint.TOOLS.filter(function (x) { return x.inputs.indexOf(type) >= 0; }); };

    /* the command to copy, "" when the input is not usable */
    osint.command = function (tool, type, value) {
        const v = String(value || "").trim();
        if (tool.inputs.indexOf(type) < 0 || !osint.valid(type, v)) { return ""; }
        if (tool.mode === "online") {
            const url = tool.url.replace("{}", encodeURIComponent(v));
            return "curl -sS " + (tool.key ? "-H \"Authorization: Bearer $" + tool.key + "\" " : "") + "'" + url.replace(/'/g, "%27") + "'";
        }
        return tool.cmd[type].replace("{}", function () { return osint.quote(v); });
    };
    osint.url = function (tool, value) { return tool.mode === "online" ? tool.url.replace("{}", encodeURIComponent(String(value).trim())) : ""; };
    /* [{method, cmd}] the OS can use */
    osint.installs = function (tool, os) {
        return (METHODS_OF[os] || []).filter(function (m) { return tool.install[m]; }).map(function (m) { return { method: m, cmd: tool.install[m] }; });
    };
    osint.installLog = function (tool, step) {
        return ["resolving " + tool.name + " (" + step.method + ")", "$ " + step.cmd, "downloading… 100 %", "verifying checksum: ok", "installed " + tool.name + " (simulated)"];
    };
    /* deterministic fake output of a run: the same tool and input always give the same lines */
    osint.run = function (tool, type, value, route) {
        const v = String(value).trim();
        const rnd = XN.util.rng("osint:" + tool.id + ":" + v);
        const n = 2 + Math.floor(rnd() * 3);
        const pool = {
            email: ["forum.example.net: account exists", "shop.example.org: account exists", "chirp.example.org: account exists", "mail.example.com: no account", "paste.example.net: 1 mention"],
            username: ["https://chirp.example.org/{}", "https://forum.example.net/u/{}", "https://code.example.org/{}", "https://photos.example.com/{}", "https://games.example.net/p/{}"],
            phone: ["country: fictional (555-01xx range)", "carrier: Example Mobile", "line type: mobile", "listed on: classifieds.example.net", "no spam report"],
            domain: ["www.{} 192.0.2.10", "mail.{} 192.0.2.25", "vpn.{} 198.51.100.7", "dev.{} 192.0.2.44", "registrar: Example Registrar, 2019-03-04"],
            ip: ["22/tcp open ssh", "80/tcp open http", "443/tcp open https (cert: host.example.org)", "reverse: host.example.net", "ASN: AS64500 (documentation range)"],
            image: ["File Type: JPEG", "Create Date: 2024:10:17 01:38:12", "Camera Model: ExampleCam 2", "GPS: none", "Software: Example Editor 1.0"],
            place: ["display_name: " + v + ", Example County", "lat: 0.0000, lon: 0.0000 (placeholder)", "type: harbour", "address: 12 Quay Road", "1 result"],
            name: ["Q000001: " + v + " (fictional)", "company register: 1 match (Example)", "news.example.org: 2 mentions", "no public figure", "forum.example.net: 1 mention"],
        }[type];
        const lines = ["route: " + route, "$ " + osint.command(tool, type, v)];
        const start = Math.floor(rnd() * pool.length);
        for (let i = 0; i < n; i += 1) { lines.push("[+] " + pool[(start + i) % pool.length].replace("{}", v)); }
        lines.push(n + " result(s), simulated");
        return lines;
    };
})();
