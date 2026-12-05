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
##  @file FakeOpener.hpp

File Description:
##  Helpers of the install and api tests: a fake opener (fake bases, passphrases, counters), temporary folders, expected exception codes
\**************************************************************/

#ifndef FAKEOPENER_H
    #define FAKEOPENER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                   // IException, ExternalCode
    #include "xnote/install/IBaseOpener.hpp"     // xnote::install::IBaseOpener
    #include "xnote/install/InstallType.hpp"     // BaseEntry, CreateSpec, OpenedBase, UnlockOutcome
    #include "xnote/crypto/SecureBuffer.hpp"     // xnote::crypto::SecureBuffer
    #include "xnote/api/Support.hpp"             // tests::api::FakeStore
    #include <condition_variable>                // std::condition_variable
    #include <gtest/gtest.h>                     // EXPECT_EQ, ADD_FAILURE
    #include <filesystem>                        // std::filesystem
    #include <functional>                        // std::function
    #include <optional>                          // std::optional
    #include <cstdint>                           // std::uint8_t
    #include <random>                            // std::random_device
    #include <memory>                            // std::unique_ptr
    #include <string>                            // std::string
    #include <atomic>                            // std::atomic
    #include <mutex>                             // std::mutex
    #include <map>                               // std::map
    #include <set>                               // std::set

namespace tests::install { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The call must throw an exception whose code is `code`
template <typename Function>
void expectCode(Function function, const utils::exception::ExternalCode code)
{
    try {
        function();
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), static_cast<utils::exception::InternalCode>(code));
        return;
    }
    ADD_FAILURE() << "no exception";
}

inline xnote::crypto::SecureBuffer secret(const std::string& text)
{
    xnote::crypto::SecureBuffer buffer(text.size());

    for (std::size_t i = 0; i < text.size(); i++)
        buffer[i] = static_cast<std::uint8_t>(text[i]);
    return buffer;
}

inline std::string text(const xnote::crypto::SecureBuffer& buffer)
{
    return std::string(reinterpret_cast<const char*>(buffer.data()), buffer.size());
}

//----------------------------------------------------------------//
/* CLASS */

// A folder under the system temporary folder, removed with the object
class TempDir {
    private:
        std::filesystem::path _path;

    public:
        const std::filesystem::path& path(void) const            {return this->_path;};
        std::filesystem::path sub(const std::string& name) const {return this->_path / name;};
        std::filesystem::path make(const std::string& name) const
        {
            std::filesystem::create_directories(this->_path / name);
            return this->_path / name;
        }

        TempDir()
        {
            static std::atomic<int> counter{0};
            std::random_device device;

            this->_path = std::filesystem::temp_directory_path() / ("xnote-install-test-" + std::to_string(device()) + "-" + std::to_string(counter++));
            std::filesystem::create_directories(this->_path);
        }

        TempDir(const TempDir& other) = delete;
        TempDir& operator=(const TempDir& other) = delete;

        ~TempDir()
        {
            std::error_code error;

            std::filesystem::remove_all(this->_path, error);
        }
};

// Bases kept in memory by folder: passphrases, failure counter, duress, counters of the calls
class FakeOpener final: public xnote::install::IBaseOpener {
    public:
        struct Fake {
            xnote::install::BaseEntry entry; // clear part + real name, owner, created
            std::string passphrase;
            std::string duress; // empty = none
            std::string duressAction;
            int failures = 0;
            int maxFailures = 5;
            std::unique_ptr<tests::api::FakeStore> store = std::make_unique<tests::api::FakeStore>();
        };

        std::map<std::filesystem::path, Fake> bases;
        std::set<std::filesystem::path> unprobeable; // probe throws for these
        std::function<void(void)> unlockHook; // runs inside unlock (before the answer)
        std::optional<xnote::crypto::SecureBuffer> lastPassphrase;
        std::atomic<int> unlocks{0};
        std::atomic<int> opens{0};
        std::atomic<int> locks{0};
        std::atomic<int> wipes{0};
        std::atomic<int> listings{0};
        bool failCreate = false;
        bool failLock = false;
        bool failOpen = false;

        std::optional<xnote::install::BaseEntry> probe(const std::filesystem::path& folder) const override
        {
            if (this->unprobeable.count(folder) > 0) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid);
            const auto it = this->bases.find(folder);

            if (it == this->bases.end()) return std::nullopt;
            xnote::install::BaseEntry entry = it->second.entry;

            entry.id.clear();
            entry.folder.clear();
            if (entry.kind == "sealed") {
                entry.name.clear();
                entry.owner.clear();
                entry.created.clear();
            }
            return entry;
        }

        void setListing(const xnote::install::BaseEntry& entry, const std::string& alias, const std::string& displayName, const int maxFailures) override
        {
            const auto it = this->bases.find(entry.folder);

            if (it == this->bases.end()) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBaseLocked);
            if (maxFailures < 0 || maxFailures > 50) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidSpec);
            it->second.entry.alias = alias;
            it->second.entry.displayName = displayName;
            it->second.maxFailures = maxFailures;
            it->second.entry.maxFailures = maxFailures;
            this->listings++;
        }

        xnote::install::OpenedBase create(const std::filesystem::path& folder, const xnote::install::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress) override
        {
            if (this->failCreate) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo);
            Fake& fake = this->bases[folder];

            fake.entry.mode = spec.mode;
            fake.entry.level = spec.level;
            fake.entry.kind = (spec.level & XNOTE_LEVEL_ENCRYPTED) != 0 ? "sealed" : "open";
            fake.entry.alias = spec.alias;
            fake.entry.displayName = spec.displayName;
            fake.entry.name = spec.name;
            fake.entry.owner = spec.owner;
            fake.entry.created = "2026-12-04";
            fake.passphrase = tests::install::text(passphrase);
            fake.duress = duress != nullptr ? tests::install::text(*duress) : "";
            fake.duressAction = spec.duressAction;
            fake.maxFailures = spec.maxFailures;
            fake.entry.maxFailures = (spec.level & XNOTE_LEVEL_ENCRYPTED) != 0 ? spec.maxFailures : -1;
            return {fake.store.get(), fake.entry};
        }

        xnote::install::UnlockOutcome unlock(const xnote::install::BaseEntry& entry, const xnote::crypto::SecureBuffer& passphrase, const bool readOnly) override
        {
            xnote::install::UnlockOutcome outcome;
            Fake& fake = this->bases.at(entry.folder);
            const std::string given = tests::install::text(passphrase);

            this->unlocks++;
            this->lastPassphrase = passphrase.clone();
            if (this->unlockHook) this->unlockHook();
            if (given == fake.passphrase || (!fake.duress.empty() && given == fake.duress)) {
                fake.failures = 0;
                outcome.opened = {fake.store.get(), fake.entry};
                outcome.opened.entry.readOnly = readOnly;
                return outcome;
            }
            fake.failures++;
            if (fake.maxFailures > 0 && fake.failures >= fake.maxFailures) {
                outcome.status = xnote::install::UnlockStatus::Destroyed;
                std::filesystem::remove_all(entry.folder);
                this->bases.erase(entry.folder);
                return outcome;
            }
            outcome.status = xnote::install::UnlockStatus::WrongPassphrase;
            if (fake.maxFailures > 0) outcome.remaining = fake.maxFailures - fake.failures;
            return outcome;
        }

        xnote::install::OpenedBase open(const xnote::install::BaseEntry& entry, const bool readOnly) override
        {
            Fake& fake = this->bases.at(entry.folder);

            this->opens++;
            if (this->failOpen) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseLocked);
            xnote::install::OpenedBase opened = {fake.store.get(), fake.entry};

            opened.entry.readOnly = readOnly;
            return opened;
        }

        void lock(const xnote::install::BaseEntry& entry) override
        {
            (void)entry;
            this->locks++;
            if (this->failLock) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo);
        }

        void wipe(const xnote::install::BaseEntry& entry) override
        {
            (void)entry;
            this->wipes++;
        }

        // A base found in a folder (the folder is created); clear fields as a sealed base shows them
        Fake& add(const TempDir& root, const std::string& folder, const std::string& mode, const int level, const std::string& alias, const std::string& passphrase = "")
        {
            Fake& fake = this->bases[root.make(folder)];

            fake.entry.mode = mode;
            fake.entry.level = level;
            fake.entry.kind = (level & XNOTE_LEVEL_ENCRYPTED) != 0 ? "sealed" : "open";
            fake.entry.alias = alias;
            fake.entry.name = alias + " (real)";
            fake.entry.owner = "owner.example";
            fake.entry.created = "2026-12-01";
            fake.passphrase = passphrase;
            return fake;
        }
};

} // namespace end
#endif /* FAKEOPENER_H */
