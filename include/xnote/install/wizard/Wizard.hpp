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
##  @file Wizard.hpp
File Description:
##  The install wizard: check the choices, copy the binaries, create the base and lock it, start the copy
\**************************************************************/
#ifndef WIZARD_H
    #define WIZARD_H
    //----------------------------------------------------------------//
    /* INCLUDE */
    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _nodiscard
    #include "../../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "../InstallType.hpp"            // BaseEntry, CreateRequest
    #include "../IBaseOpener.hpp"            // xnote::install::IBaseOpener
    #include "../Aliases.hpp"                // xnote::install::Dice
    #include "Targets.hpp"                   // xnote::install::Targets
    #include <filesystem>                    // std::filesystem::path
    #include <functional>                    // std::function
    #include <optional>                      // std::optional
    #include <cstdint>                       // std::uint8_t
    #include <atomic>                        // std::atomic
    #include <string>                        // std::string
    #include <vector>                        // std::vector
namespace xnote::install { // namespace start
//----------------------------------------------------------------//
/* ENUM */
enum class TargetOs: std::uint8_t {
    Linux,
    Windows,
    Both,
};
//----------------------------------------------------------------//
/* TYPEDEF */
// stage (folder, linux, windows, base, key, sync) and progress 0..100; called from the thread that runs the wizard
using WizardProgress = std::function<void(const std::string& stage, const int progress)>;
//----------------------------------------------------------------//
/* STRUCT */
// POST /install after the shape check; the secrets travel apart in SecureBuffer
struct WizardRequest {
    std::filesystem::path target;                  // the install folder (absolute)
    std::string targetKind = "folder";             // folder, removable
    std::optional<xnote::install::TargetOs> os;    // none: both when both binaries are there, else the one that is
    bool overwriteBinaries = false;
    xnote::install::CreateRequest base;            // the same rules as POST /bases
};
struct WizardWarning {
    std::string code;                              // exists, binaries_kept, no_space, removable_slow
    std::string detail;
};
struct WizardPlan {
    std::filesystem::path target;                  // normalized
    xnote::install::TargetOs os = xnote::install::TargetOs::Both;
    std::vector<xnote::install::WizardWarning> warnings;
};
struct BinaryResult {
    std::string os;                                // linux, windows
    std::filesystem::path path;
    bool skipped = false;                          // already there and not overwritten
};
struct WizardResult {
    std::filesystem::path target;
    std::vector<xnote::install::BinaryResult> binaries;
    xnote::install::BaseEntry base;                // alias, displayName, mode, level; locked
    std::string folder;                            // bases/<id>
    std::filesystem::path launch;                  // the binary of the running OS, else the first copied
};
//----------------------------------------------------------------//
/* CLASS */
// One wizard at a time (InstallBusy). Nothing is written before every check passed; a failed run removes what it wrote.
// The base is created through a private catalog on <target>/bases and locked at once: the running process keeps nothing open
class Wizard {
    private:
        xnote::install::IBaseOpener& _opener;
        const xnote::install::Targets& _targets;
        xnote::install::Dice _dice;
        std::atomic<bool> _running{false};
        // ---------- Pre-Function -------- //
        /* tools */
        _cold _nodiscard xnote::install::TargetOs os_(const xnote::install::WizardRequest& request) const; // the asked OS or the default; InstallBinaryMissing
        _cold _nodiscard std::filesystem::path copy_(const std::filesystem::path& from, const std::filesystem::path& to, const bool overwrite, bool& skipped) const; // <to>.part, fsync, rename, fsync of the folder; InstallIo
        _cold void copyBinaries_(const xnote::install::WizardPlan& plan, const xnote::install::Payload& payload, const bool overwrite, const std::function<void(const std::filesystem::path&)>& wrote, const xnote::install::WizardProgress& tell, std::vector<xnote::install::BinaryResult>& binaries) const; // the binaries of the plan into the target; `wrote` for each file written
    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard xnote::install::WizardPlan check(const xnote::install::WizardRequest& request, const bool partial = false) const; // no write, no secret; partial: an empty target or an empty mode / preset is not checked; InstallInvalidTarget, InstallBinaryMissing, the level / alias rules of POST /bases
        _cold _nodiscard xnote::install::WizardResult run(const xnote::install::WizardRequest& request, const xnote::crypto::SecureBuffer* passphrase, const xnote::crypto::SecureBuffer* duress, const xnote::install::WizardProgress& progress); // check, then folder, binaries, base, lock, sync; InstallBusy, InstallIo + check's
        _cold static void launch(const xnote::install::WizardResult& result); // start result.launch detached (own session, own port); InstallLaunchRefused when the file is gone
        // ------------ Operator ---------- //
        Wizard& operator=(const Wizard& other) = delete;
        Wizard& operator=(Wizard&& other) = delete;
        // ---------- Constructor --------- //
        Wizard(xnote::install::IBaseOpener& opener, const xnote::install::Targets& targets, xnote::install::Dice dice = {});
        Wizard(const Wizard& other) = delete;
        Wizard(Wizard&& other) = delete;
        // ----------- Destructor --------- //
        ~Wizard() = default;
};
} // namespace end
#endif /* WIZARD_H */
