/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file BaseCatalog.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/IBaseOpener.hpp"
#include "xnote/install/InstallType.hpp"
#include "xnote/install/Discovery.hpp"
#include "xnote/install/Aliases.hpp"
#include "xnote/install/Levels.hpp"
#include <filesystem>
#include <algorithm>
#include <exception>
#include <utility>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <mutex>
#include <set>

#define XNOTE_ID_ATTEMPTS 64 // random ids tried before giving up
#define XNOTE_NAME_MAX 128 // bytes of a name or an owner
#define XNOTE_FAILURES_MAX 50 // self-destruct threshold at most

namespace fs = std::filesystem;
using utils::exception::ErrorException;
using utils::exception::ExternalCode;

/* ------------------------------- helpers ------------------------------- */

namespace {

[[noreturn]] void bad_request(const std::string& info)
{
    throw ErrorException(ExternalCode::ApiBadRequest, info);
}

void check_text(const std::string& text, const bool required, const std::string& what)
{
    bool valid = text.size() <= XNOTE_NAME_MAX && (!required || !text.empty());

    for (const char c: text)
        valid = valid && static_cast<unsigned char>(c) >= 0x20 && c != 0x7f;
    if (!valid) bad_request(what);
}

// 12 random hex digits: the folder of a sealed base leaks nothing
std::string random_id(const xnote::install::Dice& dice)
{
    static const char HEX[] = "0123456789abcdef";
    std::string id = "b-";

    for (std::size_t i = 0; i < 12; i++)
        id += HEX[dice(16)];
    return id;
}

// Removes a folder created here when the creation fails
class FolderGuard {
    private:
        fs::path _folder;
        bool _armed = true;

    public:
        explicit FolderGuard(fs::path folder): _folder{std::move(folder)} {}
        void keep(void) {this->_armed = false;};
        ~FolderGuard()
        {
            std::error_code error;

            if (this->_armed) fs::remove_all(this->_folder, error);
        }
};

// The entry of a new base: what the opener left empty comes from the spec
void describe_created(xnote::install::BaseEntry& entry, const std::string& id, const fs::path& folder, const xnote::install::CreateSpec& spec, const bool sealed)
{
    entry.id = id;
    entry.folder = folder;
    entry.mode = spec.mode;
    entry.level = spec.level;
    entry.kind = sealed ? "sealed" : "open";
    entry.alias = spec.alias;
    entry.displayName = spec.displayName;
    entry.locked = false;
    entry.refused = false;
    entry.readOnly = false;
    entry.maxFailures = sealed ? spec.maxFailures : -1;
    if (entry.name.empty()) entry.name = spec.name;
    if (entry.owner.empty()) entry.owner = spec.owner;
}

} // namespace

/* ------------------------------- setup ------------------------------- */

xnote::install::BaseCatalog::BaseCatalog(xnote::install::IBaseOpener& opener, std::vector<std::filesystem::path> roots, const bool mainRole, xnote::install::Dice dice)
: _opener{opener}, _discovery{opener, std::move(roots)}, _mainRole{mainRole}, _dice{dice ? std::move(dice) : xnote::install::Aliases::randomDice()}
{
}

/* ------------------------------- tools ------------------------------- */

void xnote::install::BaseCatalog::refresh_(void)
{
    std::vector<xnote::install::BaseEntry> found = this->_discovery.scan();
    std::lock_guard<std::mutex> lock(this->_lock);
    std::map<std::string, xnote::install::BaseEntry> known;
    std::vector<xnote::install::BaseEntry> fresh;

    for (const auto &[id, entry]: this->_known) { // a base opened here stays known even when its folder is not scanned
        if (this->_open.find(id) != this->_open.end()) known[id] = entry;
    }
    for (xnote::install::BaseEntry& entry: found) { // first the folders that already have an id: ids stay stable
        std::string id;

        for (const auto &[oldId, oldEntry]: this->_known) {
            if (oldEntry.folder == entry.folder) id = oldId;
        }
        if (id.empty()) {
            fresh.push_back(std::move(entry));
            continue;
        }
        if (this->_open.find(id) != this->_open.end()) continue; // its opened entry is kept
        entry.id = id;
        known[id] = std::move(entry);
    }
    for (xnote::install::BaseEntry& entry: fresh) {
        const std::string base = xnote::install::Discovery::slug(entry.folder.filename().string());
        std::string id = base;

        for (std::size_t n = 2; known.find(id) != known.end() || this->_destroyed.find(id) != this->_destroyed.end(); n++)
            id = base.substr(0, 60) + "-" + std::to_string(n);
        entry.id = id;
        known[id] = std::move(entry);
    }
    this->_known = std::move(known);
}

xnote::install::BaseEntry xnote::install::BaseCatalog::view_(const xnote::install::BaseEntry& found) const
{
    xnote::install::BaseEntry entry = found;
    const auto open = this->_open.find(found.id);

    if (open != this->_open.end()) {
        entry = open->second;
        entry.locked = false;
    } else {
        entry.locked = found.kind == "sealed";
        if (entry.locked) { // encrypted: only the clear part is known
            entry.name.clear();
            entry.owner.clear();
            entry.created.clear();
        }
        entry.readOnly = false;
    }
    if (entry.maxFailures < 0) entry.maxFailures = found.maxFailures;
    entry.refused = this->_mainRole && entry.level != XNOTE_LEVEL_OPEN;
    if (entry.refused) entry.locked = true;
    return entry;
}

std::set<std::string> xnote::install::BaseCatalog::taken_(void) const
{
    std::set<std::string> names;

    for (const auto &[id, entry]: this->_known) {
        names.insert(entry.alias);
        if (!entry.displayName.empty()) names.insert(entry.displayName);
    }
    return names;
}

/* ------------------------------- list, find ------------------------------- */

std::vector<xnote::install::BaseEntry> xnote::install::BaseCatalog::list(void)
{
    std::vector<xnote::install::BaseEntry> entries;

    this->refresh_();
    std::lock_guard<std::mutex> lock(this->_lock);

    for (const auto &[id, found]: this->_known)
        entries.push_back(this->view_(found));
    std::sort(entries.begin(), entries.end(), [](const xnote::install::BaseEntry& a, const xnote::install::BaseEntry& b) {
        const std::string& left = a.displayName.empty() ? a.alias : a.displayName;
        const std::string& right = b.displayName.empty() ? b.alias : b.displayName;

        return left == right ? a.id < b.id : left < right;
    });
    return entries;
}

xnote::install::BaseEntry xnote::install::BaseCatalog::find(const std::string& id)
{
    for (int attempt = 0; attempt < 2; attempt++) {
        {
            std::lock_guard<std::mutex> lock(this->_lock);

            if (this->_destroyed.find(id) != this->_destroyed.end()) throw ErrorException(ExternalCode::InstallBaseDestroyed);
            const auto it = this->_known.find(id);

            if (it != this->_known.end()) return this->view_(it->second);
        }
        if (attempt == 0) this->refresh_(); // a base added since the last listing
    }
    throw ErrorException(ExternalCode::ApiBaseNotFound);
}

std::string xnote::install::BaseCatalog::idOf(const std::filesystem::path& folder)
{
    std::error_code error;
    const fs::path real = fs::weakly_canonical(folder, error);

    for (const xnote::install::BaseEntry& entry: this->list()) {
        if (fs::weakly_canonical(entry.folder, error) == (real.empty() ? folder : real)) return entry.id;
    }
    return {};
}

bool xnote::install::BaseCatalog::isUnlocked(const std::string& id) const
{
    std::lock_guard<std::mutex> lock(this->_lock);

    return this->_open.find(id) != this->_open.end();
}

/* ------------------------------- unlock, lock ------------------------------- */

void xnote::install::BaseCatalog::checkUnlock(const xnote::install::BaseEntry& entry) const
{
    if (entry.refused) throw ErrorException(ExternalCode::InstallLevelRefused);
    if (entry.kind != "sealed") throw ErrorException(ExternalCode::InstallNotSealed);
}

xnote::install::UnlockOutcome xnote::install::BaseCatalog::unlock(const std::string& id, const xnote::crypto::SecureBuffer& passphrase, const bool readOnly)
{
    const xnote::install::BaseEntry entry = this->find(id);
    xnote::install::UnlockOutcome outcome;

    this->checkUnlock(entry);
    {
        std::lock_guard<std::mutex> lock(this->_lock);

        if (this->_open.find(id) != this->_open.end()) throw ErrorException(ExternalCode::InstallAlreadyUnlocked);
        if (!this->_busy.insert(id).second) throw ErrorException(ExternalCode::InstallUnlockBusy);
    }
    try {
        outcome = this->_opener.unlock(entry, passphrase, readOnly);
    } catch (...) {
        std::lock_guard<std::mutex> lock(this->_lock);

        this->_busy.erase(id);
        throw;
    }
    std::lock_guard<std::mutex> lock(this->_lock);

    this->_busy.erase(id);
    if (outcome.status == xnote::install::UnlockStatus::Destroyed) {
        this->_destroyed.insert(id);
        this->_known.erase(id);
        return outcome;
    }
    if (outcome.status == xnote::install::UnlockStatus::Opened) {
        xnote::install::BaseEntry& opened = outcome.opened.entry;

        opened.id = id;
        opened.folder = entry.folder;
        opened.kind = entry.kind;
        opened.level = entry.level;
        opened.mode = entry.mode;
        opened.alias = entry.alias;
        opened.displayName = entry.displayName;
        opened.locked = false;
        opened.refused = false;
        opened.readOnly = readOnly;
        this->_open[id] = opened;
    }
    return outcome;
}

xnote::install::OpenedBase xnote::install::BaseCatalog::open(const std::string& id, const bool readOnly)
{
    const xnote::install::BaseEntry entry = this->find(id);
    xnote::install::OpenedBase opened;

    if (entry.refused) throw ErrorException(ExternalCode::InstallLevelRefused);
    if (entry.kind == "sealed") throw ErrorException(ExternalCode::InstallSealed);
    {
        std::lock_guard<std::mutex> lock(this->_lock);

        if (this->_open.find(id) != this->_open.end()) throw ErrorException(ExternalCode::InstallAlreadyUnlocked);
        if (!this->_busy.insert(id).second) throw ErrorException(ExternalCode::InstallUnlockBusy);
    }
    try {
        opened = this->_opener.open(entry, readOnly);
    } catch (...) {
        std::lock_guard<std::mutex> lock(this->_lock);

        this->_busy.erase(id);
        throw;
    }
    std::lock_guard<std::mutex> lock(this->_lock);

    this->_busy.erase(id);
    opened.entry.id = id;
    opened.entry.folder = entry.folder;
    opened.entry.kind = entry.kind;
    opened.entry.level = entry.level;
    opened.entry.mode = entry.mode;
    opened.entry.alias = entry.alias;
    opened.entry.displayName = entry.displayName;
    opened.entry.locked = false;
    opened.entry.refused = false;
    opened.entry.readOnly = readOnly;
    if (opened.entry.name.empty()) opened.entry.name = entry.name;
    if (opened.entry.owner.empty()) opened.entry.owner = entry.owner;
    if (opened.entry.created.empty()) opened.entry.created = entry.created;
    this->_open[id] = opened.entry;
    return opened;
}

xnote::install::BaseEntry xnote::install::BaseCatalog::lock(const std::string& id)
{
    xnote::install::BaseEntry entry = this->find(id);
    bool wasOpen = false;

    if (entry.kind != "sealed") throw ErrorException(ExternalCode::InstallNotSealed);
    {
        std::lock_guard<std::mutex> lock(this->_lock);

        wasOpen = this->_open.erase(id) > 0; // locked from now on, whatever the save says
    }
    entry = this->find(id);
    if (wasOpen) this->_opener.lock(entry);
    return entry;
}

void xnote::install::BaseCatalog::wipeAll(void)
{
    std::vector<xnote::install::BaseEntry> opened;

    {
        std::lock_guard<std::mutex> lock(this->_lock);

        for (const auto &[id, entry]: this->_open) {
            if (entry.kind == "sealed" || xnote::install::Levels::sensitive(entry.level)) opened.push_back(entry);
        }
        for (const xnote::install::BaseEntry& entry: opened)
            this->_open.erase(entry.id);
    }
    for (const xnote::install::BaseEntry& entry: opened) {
        try {
            this->_opener.wipe(entry);
        } catch (...) { // a wipe never stops halfway: the next base is wiped anyway
            continue;
        }
    }
}

/* ------------------------------- create ------------------------------- */

int xnote::install::BaseCatalog::validate(const xnote::install::CreateRequest& request, const xnote::crypto::SecureBuffer* passphrase, const xnote::crypto::SecureBuffer* duress, const bool secrets)
{
    const int level = xnote::install::Levels::resolve(request);
    const bool sealed = xnote::install::Levels::encrypted(level);

    check_text(request.name, true, "name");
    check_text(request.owner, false, "owner");
    if (!sealed && (request.alias || request.theme || request.displayName || request.duressAction || request.maxFailures || request.hasPassphrase || request.hasDuress))
        bad_request("a field of the encrypted bases only");
    if (request.alias && request.theme) bad_request("alias and theme");
    if (secrets && request.hasDuress != request.duressAction.has_value()) bad_request("duress");
    if (request.duressAction && *request.duressAction != "decoy" && *request.duressAction != "wipe") bad_request("duress action");
    if (request.maxFailures && (*request.maxFailures < 0 || *request.maxFailures > XNOTE_FAILURES_MAX)) bad_request("maxFailures");
    if (sealed) {
        if (secrets && (!request.hasPassphrase || passphrase == nullptr || passphrase->empty())) throw ErrorException(ExternalCode::InstallInvalidPassphrase, "passphrase");
        if (secrets && request.hasDuress && (duress == nullptr || duress->empty() || duress->equals(*passphrase))) throw ErrorException(ExternalCode::InstallInvalidPassphrase, "duress passphrase");
        if (request.displayName) {
            xnote::install::Aliases::checkDisplayName(*request.displayName);
            if (!request.displayNameAck) throw ErrorException(ExternalCode::InstallInvalidAlias, "the display name is readable without the passphrase: acknowledge it");
        }
        if (request.theme && !request.theme->empty() && !xnote::install::Aliases::isTheme(*request.theme)) bad_request("theme");
        if (request.alias) xnote::install::Aliases::checkAlias(*request.alias);
    }
    return level;
}

std::string xnote::install::BaseCatalog::identify_(const xnote::install::CreateRequest& request, const bool sealed, const fs::path& root,
    const std::set<std::string>& ids, const std::set<std::string>& names, xnote::install::CreateSpec& spec)
{
    std::string id;

    if (sealed) {
        spec.alias = request.alias ? xnote::install::Aliases::unique(*request.alias, names) : xnote::install::Aliases::generate(request.theme.value_or(""), names, this->_dice);
        spec.displayName = request.displayName.value_or("");
        spec.duressAction = request.duressAction.value_or("");
        spec.maxFailures = request.maxFailures.value_or(XNOTE_FAILURES_DEFAULT);
        for (std::size_t attempt = 0; attempt == 0 || ids.find(id) != ids.end() || fs::exists(root / id); attempt++) {
            if (attempt >= XNOTE_ID_ATTEMPTS) throw ErrorException(ExternalCode::InstallBaseExists, "id");
            id = random_id(this->_dice);
        }
    } else {
        spec.alias = request.name;
        const std::string base = xnote::install::Discovery::slug(request.name);

        id = base;
        for (std::size_t n = 2; ids.find(id) != ids.end() || fs::exists(root / id); n++)
            id = base.substr(0, 60) + "-" + std::to_string(n);
    }
    return id;
}

xnote::install::OpenedBase xnote::install::BaseCatalog::create(const xnote::install::CreateRequest& request, const xnote::crypto::SecureBuffer* passphrase, const xnote::crypto::SecureBuffer* duress)
{
    const int level = xnote::install::Levels::resolve(request);
    const bool sealed = xnote::install::Levels::encrypted(level);
    xnote::install::CreateSpec spec;
    std::lock_guard<std::mutex> creating(this->_createLock);

    if (this->_mainRole && level != XNOTE_LEVEL_OPEN) throw ErrorException(ExternalCode::InstallLevelRefused);
    (void)xnote::install::BaseCatalog::validate(request, passphrase, duress);
    this->refresh_();

    std::string id;
    std::set<std::string> ids;
    std::set<std::string> names;

    {
        std::lock_guard<std::mutex> lock(this->_lock);

        for (const auto &[known, entry]: this->_known)
            ids.insert(known);
        ids.insert(this->_destroyed.begin(), this->_destroyed.end());
        names = this->taken_();
    }
    const std::vector<fs::path>& roots = this->_discovery.roots();

    if (roots.empty()) bad_request("no install folder");
    spec.mode = request.mode;
    spec.level = level;
    spec.name = request.name;
    spec.owner = request.owner;
    id = this->identify_(request, sealed, roots.front(), ids, names, spec);
    const fs::path folder = roots.front() / id;
    std::error_code error;

    fs::create_directories(roots.front(), error);
    if (!fs::create_directory(folder, error) || error) throw ErrorException(error ? ExternalCode::StorageIo : ExternalCode::InstallBaseExists);
    FolderGuard guard(folder);
    xnote::crypto::SecureBuffer none;
    xnote::install::OpenedBase opened = this->_opener.create(folder, spec, passphrase != nullptr ? *passphrase : none, duress);

    guard.keep();
    describe_created(opened.entry, id, folder, spec, sealed);
    std::lock_guard<std::mutex> lock(this->_lock);

    this->_known[id] = opened.entry;
    this->_open[id] = opened.entry;
    return opened;
}

/* ------------------------------- scan, settings ------------------------------- */

std::vector<xnote::install::BaseEntry> xnote::install::BaseCatalog::scan(const std::vector<std::filesystem::path>& places)
{
    std::set<std::string> ids;
    std::vector<xnote::install::BaseEntry> out;
    std::vector<fs::path> folders;

    for (const fs::path& place: places) {
        std::error_code error;

        if (!fs::is_directory(place, error)) continue;
        try {
            if (this->_opener.probe(place)) folders.push_back(place);
        } catch (...) {
            // a folder that cannot be probed is not a base
        }
        for (const xnote::install::BaseEntry& found: xnote::install::Discovery(this->_opener, {place}).scan())
            folders.push_back(found.folder);
    }
    for (const fs::path& folder: folders)
        this->_discovery.addFolder(folder);
    this->refresh_();
    for (const fs::path& folder: folders) {
        const std::string id = this->idOf(folder);

        if (id.empty() || !ids.insert(id).second) continue;
        out.push_back(this->find(id));
    }
    std::sort(out.begin(), out.end(), [](const xnote::install::BaseEntry& a, const xnote::install::BaseEntry& b) {return a.alias < b.alias;});
    return out;
}

xnote::install::BaseEntry xnote::install::BaseCatalog::setListing(const std::string& id, const xnote::install::ListingChange& change)
{
    const std::lock_guard<std::mutex> editing(this->_createLock); // names are unique: no creation or rename at the same time
    xnote::install::BaseEntry entry = this->find(id);

    if (this->_mainRole) throw ErrorException(ExternalCode::InstallSettingsLocked);
    if (entry.kind != "sealed") throw ErrorException(ExternalCode::InstallNotSealed);
    if (!this->isUnlocked(id)) throw ErrorException(ExternalCode::ApiBaseLocked);
    if (entry.readOnly) throw ErrorException(ExternalCode::StorageReadOnly);
    std::string alias = entry.alias;
    std::string display = entry.displayName;
    int failures = entry.maxFailures >= 0 ? entry.maxFailures : XNOTE_FAILURES_DEFAULT;

    if (change.alias) {
        xnote::install::Aliases::checkAlias(*change.alias);
        alias = *change.alias;
    }
    if (change.displayName) {
        if (!change.displayName->empty()) {
            xnote::install::Aliases::checkDisplayName(*change.displayName);
            if (!change.displayNameAck) throw ErrorException(ExternalCode::InstallInvalidAlias, "the display name is readable without the passphrase: acknowledge it");
        }
        display = *change.displayName;
    }
    if (change.maxFailures) {
        if (*change.maxFailures < 0 || *change.maxFailures > XNOTE_FAILURES_MAX) throw ErrorException(ExternalCode::StorageInvalidSpec, "maxFailures");
        failures = *change.maxFailures;
    }
    {
        std::lock_guard<std::mutex> lock(this->_lock);

        for (const auto &[other, known]: this->_known) {
            if (other == id) continue;
            if ((change.alias && (known.alias == alias || known.displayName == alias)) || (change.displayName && !display.empty() && (known.alias == display || known.displayName == display)))
                throw ErrorException(ExternalCode::InstallAliasTaken);
        }
    }
    this->_opener.setListing(entry, alias, display, failures);
    std::lock_guard<std::mutex> lock(this->_lock);

    for (std::map<std::string, xnote::install::BaseEntry>* group: {&this->_known, &this->_open}) {
        const auto it = group->find(id);

        if (it == group->end()) continue;
        it->second.alias = alias;
        it->second.displayName = display;
        it->second.maxFailures = failures;
    }
    entry.alias = alias;
    entry.displayName = display;
    entry.maxFailures = failures;
    return entry;
}
