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
##  @file BaseCatalog.hpp

File Description:
##  The bases of the install: list, create, unlock and lock through an IBaseOpener, with the rules of the role and of the levels
\**************************************************************/

#ifndef BASECATALOG_H
    #define BASECATALOG_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                  // _cold, _hot, _nodiscard
    #include "../crypto/SecureBuffer.hpp"       // xnote::crypto::SecureBuffer
    #include "IBaseOpener.hpp"                  // xnote::install::IBaseOpener
    #include "InstallType.hpp"                  // BaseEntry, CreateRequest, OpenedBase, UnlockOutcome
    #include "Discovery.hpp"                    // xnote::install::Discovery
    #include "Aliases.hpp"                      // xnote::install::Dice
    #include <filesystem>                       // std::filesystem::path
    #include <string>                           // std::string
    #include <vector>                           // std::vector
    #include <mutex>                            // std::mutex
    #include <map>                              // std::map
    #include <set>                              // std::set

namespace xnote::install { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Thread safe. The main app role (mainRole) finds every base but opens Open ones only: the others are listed locked and
// refused. The first root is the install folder where new bases are created
class BaseCatalog {
    private:
        xnote::install::IBaseOpener& _opener;
        xnote::install::Discovery _discovery;
        bool _mainRole;
        xnote::install::Dice _dice;
        mutable std::mutex _lock; // the maps below
        std::mutex _createLock; // one creation at a time (ids and folders)
        std::map<std::string, xnote::install::BaseEntry> _known; // by id: found or created
        std::map<std::string, xnote::install::BaseEntry> _open; // by id: unlocked sealed bases and the ones opened here
        std::set<std::string> _busy; // unlocks running
        std::set<std::string> _destroyed; // self-destructed: listed no more, every call is InstallBaseDestroyed

        // ---------- Pre-Function -------- //
        /* tools */
        _cold void refresh_(void); // scan and give an id to each new folder (ids stay stable)
        _cold _nodiscard xnote::install::BaseEntry view_(const xnote::install::BaseEntry& found) const; // the entry as the listing shows it (_lock held)
        _cold _nodiscard std::set<std::string> taken_(void) const; // listing names in use (_lock held)
        _cold _nodiscard std::string identify_(const xnote::install::CreateRequest& request, const bool sealed, const std::filesystem::path& root,
            const std::set<std::string>& ids, const std::set<std::string>& names, xnote::install::CreateSpec& spec); // the id and the names of a new base (_createLock held)

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard std::vector<xnote::install::BaseEntry> list(void); // every base, sorted by alias, none opened
        _cold _nodiscard xnote::install::BaseEntry find(const std::string& id); // ApiBaseNotFound, InstallBaseDestroyed
        _cold void checkUnlock(const xnote::install::BaseEntry& entry) const; // InstallLevelRefused (main role, level above 0), InstallNotSealed
        _cold _nodiscard std::string idOf(const std::filesystem::path& folder); // the id of the listed base in this folder ("" when none)
        _cold _nodiscard bool isUnlocked(const std::string& id) const;
        _cold _nodiscard xnote::install::OpenedBase create(const xnote::install::CreateRequest& request, const xnote::crypto::SecureBuffer* passphrase, const xnote::crypto::SecureBuffer* duress); // the rules of the level, aliases and secrets; 201 of POST /bases
        _cold _nodiscard xnote::install::UnlockOutcome unlock(const std::string& id, const xnote::crypto::SecureBuffer& passphrase, const bool readOnly); // InstallAlreadyUnlocked, InstallUnlockBusy + checkUnlock; a wrong passphrase is an outcome
        _cold _nodiscard xnote::install::OpenedBase open(const std::string& id, const bool readOnly); // an Open base (level 0 or 2) from the picker: InstallLevelRefused, InstallAlreadyUnlocked, InstallUnlockBusy, InstallSealed (use unlock)
        _cold _nodiscard xnote::install::BaseEntry lock(const std::string& id); // idempotent; the entry locked; the opener's exception (StorageIo) comes after the base is locked

        _cold _nodiscard std::vector<xnote::install::BaseEntry> scan(const std::vector<std::filesystem::path>& places); // POST /bases/scan: the bases of each place (one level, or the place itself) join the catalog; sorted by alias, none opened
        _cold _nodiscard xnote::install::BaseEntry setListing(const std::string& id, const xnote::install::ListingChange& change); // alias, display name, failure limit of an unlocked sealed base: InstallSettingsLocked (main role), InstallNotSealed, ApiBaseLocked, StorageReadOnly, InstallInvalidAlias, InstallAliasTaken, StorageInvalidSpec
        _cold _nodiscard static int validate(const xnote::install::CreateRequest& request, const xnote::crypto::SecureBuffer* passphrase, const xnote::crypto::SecureBuffer* duress, const bool secrets = true); // the shape and level rules of create (nothing written); secrets = false: the passphrases are not given, only their flags are checked. Returns the level
        _cold void wipeAll(void); // panic: every unlocked sealed or sensitive base zeroed without a final save (the opener's wipe), then locked; never throws

        // ------------ Function ---------- //
        _cold inline void addFolder(const std::filesystem::path& folder) {this->_discovery.addFolder(folder);}; // a base outside the roots (the one of the command line): listed with the others
        _cold inline void exclude(const std::filesystem::path& folder)   {this->_discovery.exclude(folder);}; // a base the app holds open under its own id: never listed here

        // ------------ Operator ---------- //
        BaseCatalog& operator=(const BaseCatalog& other) = delete;
        BaseCatalog& operator=(BaseCatalog&& other) = delete;

        // ---------- Constructor --------- //
        BaseCatalog(xnote::install::IBaseOpener& opener, std::vector<std::filesystem::path> roots, const bool mainRole = false, xnote::install::Dice dice = {});

        BaseCatalog(const BaseCatalog& other) = delete;
        BaseCatalog(BaseCatalog&& other) = delete;

        // ----------- Destructor --------- //
        ~BaseCatalog() = default;
};

} // namespace end
#endif /* BASECATALOG_H */
