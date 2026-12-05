/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Wizard.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#ifdef _WIN32
    #include <windows.h> // before libutils (its _unused macro breaks winioctl.h)
    #include <io.h>
#else
    #include <unistd.h>
    #include <fcntl.h>
#endif
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Wizard.hpp"
#include "xnote/install/BaseCatalog.hpp"
#include "xnote/install/Levels.hpp"
#include <system_error>
#include <filesystem>
#include <functional>
#include <exception>
#include <utility>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#define XNOTE_COPY_CHUNK (1 << 20) // bytes copied at once

namespace fs = std::filesystem;
using utils::exception::ErrorException;
using utils::exception::ExternalCode;

/* ------------------------------- helpers ------------------------------- */

namespace {

void sync_folder(const fs::path& folder)
{
    #ifndef _WIN32
        const int fd = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);

        if (fd < 0) return;
        (void)::fsync(fd);
        (void)::close(fd);
    #else
        (void)folder; // a rename is flushed with its file
    #endif
}

[[noreturn]] void io_error(void)
{
    throw ErrorException(ExternalCode::InstallIo);
}

// What a run wrote, to remove when it fails
class Written {
    private:
        std::vector<fs::path> _files;
        std::vector<fs::path> _folders; // created here, removed when empty (or with the base inside), last first
        bool _armed = true;

    public:
        void file(const fs::path& path)   {this->_files.push_back(path);};
        void folder(const fs::path& path) {this->_folders.push_back(path);};
        void keep(void)                   {this->_armed = false;};
        ~Written()
        {
            std::error_code error;

            if (!this->_armed) return;
            for (const fs::path& file: this->_files)
                fs::remove(file, error);
            for (auto it = this->_folders.rbegin(); it != this->_folders.rend(); ++it)
                fs::remove(*it, error); // an empty folder only
        }
};

} // namespace

/* ------------------------------- Wizard ------------------------------- */

xnote::install::Wizard::Wizard(xnote::install::IBaseOpener& opener, const xnote::install::Targets& targets, xnote::install::Dice dice)
: _opener{opener}, _targets{targets}, _dice{std::move(dice)}
{
}

xnote::install::TargetOs xnote::install::Wizard::os_(const xnote::install::WizardRequest& request) const
{
    const xnote::install::Payload payload = this->_targets.payload();
    const bool linux = !payload.linuxBinary.empty();
    const bool windows = !payload.windowsBinary.empty();
    xnote::install::TargetOs os = xnote::install::TargetOs::Both;

    if (request.os.has_value()) os = *request.os;
    else if (linux != windows) os = linux ? xnote::install::TargetOs::Linux : xnote::install::TargetOs::Windows;
    if (os != xnote::install::TargetOs::Windows && !linux) throw ErrorException(ExternalCode::InstallBinaryMissing, "linux");
    if (os != xnote::install::TargetOs::Linux && !windows) throw ErrorException(ExternalCode::InstallBinaryMissing, "windows");
    return os;
}

xnote::install::WizardPlan xnote::install::Wizard::check(const xnote::install::WizardRequest& request, const bool partial) const
{
    xnote::install::WizardPlan plan;
    std::error_code error;

    const bool withTarget = !partial || !request.target.empty();

    if (request.targetKind != "folder" && request.targetKind != "removable") throw ErrorException(ExternalCode::ApiBadRequest, "target.kind");
    plan.os = this->os_(request);
    if (!partial || (!request.base.mode.empty() && !request.base.preset.empty())) (void)xnote::install::BaseCatalog::validate(request.base, nullptr, nullptr, false);
    if (!withTarget) return plan;
    plan.target = xnote::install::Targets::normalize(request.target);
    if (request.targetKind == "removable" && !this->_targets.isRemovable(plan.target)) throw ErrorException(ExternalCode::InstallInvalidTarget, "not a removable drive");
    if (fs::exists(plan.target, error) && !fs::is_directory(plan.target, error)) throw ErrorException(ExternalCode::InstallInvalidTarget, "not a folder");
    if (!xnote::install::Targets::writableAt(plan.target)) throw ErrorException(ExternalCode::InstallInvalidTarget, "not writable");

    if (fs::is_directory(plan.target / "bases", error)) {
        const std::size_t there = xnote::install::Discovery(this->_opener, {plan.target / "bases"}).scan().size();

        if (there > 0) plan.warnings.push_back({"exists", std::to_string(there)});
    }
    for (const char* name: {"xnote", "xnote.exe"}) {
        const bool linux = std::string(name) == "xnote";

        if ((linux && plan.os == xnote::install::TargetOs::Windows) || (!linux && plan.os == xnote::install::TargetOs::Linux)) continue;
        if (fs::exists(plan.target / name, error) && !request.overwriteBinaries) plan.warnings.push_back({"binaries_kept", name});
    }
    if (request.targetKind == "removable") plan.warnings.push_back({"removable_slow", ""});
    const fs::space_info space = fs::space(fs::is_directory(plan.target, error) ? plan.target : plan.target.parent_path(), error);

    if (!error && space.available < (64ull << 20)) plan.warnings.push_back({"no_space", std::to_string(space.available)});
    return plan;
}

fs::path xnote::install::Wizard::copy_(const fs::path& from, const fs::path& to, const bool overwrite, bool& skipped) const
{
    std::error_code error;
    const fs::path part = fs::path(to).concat(".part");

    skipped = false;
    if (fs::symlink_status(to, error).type() != fs::file_type::not_found) {
        if (!overwrite) {
            skipped = true;
            return to;
        }
        fs::remove(to, error); // a link or a file: the link itself, never its target
    }
    fs::remove(part, error);
    #ifdef _WIN32
        std::FILE* out = std::fopen(part.string().c_str(), "wb");
    #else
        std::FILE* out = std::fopen(part.c_str(), "wbx"); // exclusive: never through a link
    #endif
    std::FILE* in = std::fopen(from.string().c_str(), "rb");

    if (out == nullptr || in == nullptr) {
        if (out != nullptr) std::fclose(out);
        if (in != nullptr) std::fclose(in);
        fs::remove(part, error);
        io_error();
    }
    std::vector<char> buffer(XNOTE_COPY_CHUNK);
    bool failed = false;

    for (std::size_t got = std::fread(buffer.data(), 1, buffer.size(), in); got > 0 && !failed; got = std::fread(buffer.data(), 1, buffer.size(), in))
        failed = std::fwrite(buffer.data(), 1, got, out) != got;
    failed = failed || std::ferror(in) != 0 || std::fflush(out) != 0;
    #ifdef _WIN32
        failed = failed || _commit(_fileno(out)) != 0;
    #else
        failed = failed || ::fsync(::fileno(out)) != 0;
    #endif
    failed = (std::fclose(out) != 0) || failed;
    (void)std::fclose(in);
    if (failed) {
        fs::remove(part, error);
        io_error();
    }
    if (to.extension() != ".exe") fs::permissions(part, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec, error);
    fs::rename(part, to, error);
    if (error) {
        fs::remove(part, error);
        io_error();
    }
    sync_folder(to.parent_path());
    return to;
}

xnote::install::WizardResult xnote::install::Wizard::run(const xnote::install::WizardRequest& request, const xnote::crypto::SecureBuffer* passphrase, const xnote::crypto::SecureBuffer* duress, const xnote::install::WizardProgress& progress)
{
    if (this->_running.exchange(true)) throw ErrorException(ExternalCode::InstallBusy);
    struct Release {
        std::atomic<bool>& flag;
        ~Release() {this->flag.store(false);}
    } release{this->_running};
    const std::function<void(const std::string&, const int)> tell = [&progress](const std::string& stage, const int percent) {
        if (progress) progress(stage, percent);
    };
    xnote::install::WizardResult result;
    Written written;
    std::error_code error;

    try {
        const xnote::install::WizardPlan plan = this->check(request);
        const xnote::install::Payload payload = this->_targets.payload();
        const bool encrypted = xnote::install::Levels::encrypted(xnote::install::BaseCatalog::validate(request.base, passphrase, duress));

        result.target = plan.target;
        tell("folder", 5);
        if (!fs::exists(plan.target, error)) {
            fs::create_directory(plan.target, error);
            if (error) io_error();
            written.folder(plan.target);
        }
        if (!fs::exists(plan.target / "bases", error)) {
            fs::create_directory(plan.target / "bases", error);
            if (error) io_error();
            written.folder(plan.target / "bases");
        }
        const bool both = plan.os == xnote::install::TargetOs::Both;
        int percent = 10;

        for (const bool linux: {true, false}) {
            if ((linux && plan.os == xnote::install::TargetOs::Windows) || (!linux && plan.os == xnote::install::TargetOs::Linux)) continue;
            const fs::path to = plan.target / (linux ? "xnote" : "xnote.exe");
            bool skipped = false;

            tell(linux ? "linux" : "windows", percent);
            (void)this->copy_(linux ? payload.linuxBinary : payload.windowsBinary, to, request.overwriteBinaries, skipped);
            if (!skipped) written.file(to);
            result.binaries.push_back({linux ? "linux" : "windows", to, skipped});
            if (!linux && !payload.windowsLoader.empty()) { // the window of xnote.exe loads it from its own folder: the copy stays one working folder
                bool loaderSkipped = false;
                const fs::path loader = plan.target / "WebView2Loader.dll";

                (void)this->copy_(payload.windowsLoader, loader, request.overwriteBinaries, loaderSkipped);
                if (!loaderSkipped) written.file(loader);
            }
            percent += both ? 20 : 40;
        }
        tell("base", 55);
        {
            xnote::install::BaseCatalog catalog(this->_opener, {plan.target / "bases"}, false, this->_dice); // never the main role: this is the one place it writes any level
            xnote::install::OpenedBase opened;

            if (encrypted) tell("key", 60); // the slow one: the Argon2id derivation
            opened = catalog.create(request.base, passphrase, duress);
            written.folder(opened.entry.folder);
            try {
                this->_opener.lock(opened.entry); // saved and closed: nothing stays open in this process
            } catch (...) {
                fs::remove_all(opened.entry.folder, error);
                throw;
            }
            result.base = opened.entry;
            result.folder = "bases/" + opened.entry.id;
        }
        tell("sync", 90);
        sync_folder(plan.target / "bases");
        sync_folder(plan.target);
        for (const xnote::install::BinaryResult& binary: result.binaries) {
            #ifdef _WIN32
                const bool running = binary.os == "windows";
            #else
                const bool running = binary.os == "linux";
            #endif
            if (running || result.launch.empty()) result.launch = binary.path;
        }
        written.keep();
    } catch (const ErrorException&) {
        if (!result.folder.empty()) fs::remove_all(result.target / result.folder, error);
        throw;
    } catch (const fs::filesystem_error&) {
        if (!result.folder.empty()) fs::remove_all(result.target / result.folder, error);
        io_error();
    }
    tell("sync", 100);
    return result;
}
