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
##  @file OpenBase.cpp

File Description:
##  Opening of the base of a run: a folder given on the command line, or the temporary demo base
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/notebook/RepositoryRecords.hpp"
#include "xnote/notebook/tables/Tables.hpp"
#include "xnote/notebook/demo/Starter.hpp"
#include "xnote/storage/BaseWorker.hpp"
#include "xnote/core/base/OpenBase.hpp"
#include "xnote/notebook/demo/Demo.hpp"
#include "xnote/notebook/Notebook.hpp"
#include "xnote/storage/Base.hpp"
#include <filesystem>
#include <random>
#include <string>
#include <ctime>

namespace {

// Today in UTC, ex: 2026-12-04 (the date of a demo base)
std::string today(void)
{
    const std::time_t now = std::time(nullptr);
    char text[16] = {0};

    (void)std::strftime(text, sizeof(text), "%Y-%m-%d", std::gmtime(&now));
    return text;
}

// A folder name nobody else has: the demo bases of two xnote never meet
std::filesystem::path temporary_folder(void)
{
    std::random_device random;
    const std::string name = "xnote-demo-" + std::to_string((static_cast<unsigned long long>(random()) << 32) | random());

    return std::filesystem::temp_directory_path() / name;
}

// A folder that can receive a new base: missing, or empty
bool is_free(const std::filesystem::path& folder)
{
    std::error_code error;

    if (!std::filesystem::exists(folder, error)) return true;
    return std::filesystem::is_directory(folder, error) && std::filesystem::is_empty(folder, error);
}

// The starter templates of a new Notebook base
void seed_templates(xnote::storage::BaseWorker& worker)
{
    (void)worker.submit([](xnote::storage::Repository& repository) {
        xnote::notebook::RepositoryRecords records(repository);
        xnote::notebook::Notebook notebook(records);

        xnote::notebook::Starter::seed(notebook);
        return 0;
    }).get();
}

// Tables of older bases keep their rows inside: split once (idempotent, nothing to do on a current base)
void split_tables(xnote::storage::BaseWorker& worker)
{
    if (worker.getBase().getMode() != xnote::storage::Mode::Notebook || worker.getBase().isReadOnly()) return;
    try {
        (void)worker.submit([](xnote::storage::Repository& repository) {
            xnote::notebook::RepositoryRecords records(repository);

            return xnote::notebook::tables::Tables(records).split();
        }).get();
    } catch (...) {
    }
}

// The fake data of the demo base
void seed_demo(xnote::storage::BaseWorker& worker)
{
    (void)worker.submit([](xnote::storage::Repository& repository) {
        xnote::notebook::RepositoryRecords records(repository);
        xnote::notebook::Notebook notebook(records);

        return xnote::notebook::Demo::seed(notebook);
    }).get();
}

} // namespace

xnote::core::OpenBase::OpenBase(const xnote::core::Options& options)
{
    try {
        this->open_(options);
    } catch (...) {
        this->close_();
        throw;
    }
}

xnote::core::OpenBase::~OpenBase() noexcept
{
    this->close_();
}

void xnote::core::OpenBase::open_(const xnote::core::Options& options)
{
    std::filesystem::path folder;

    if (options.demo == options.base.has_value()) _unlikely
        throw utils::exception::ErrorException(utils::exception::InternalCode::InvalidArgument, "give a base folder or --demo (the install wizard comes with a later version)");

    // The base of the demo is a new folder; a given folder holds a base already, or becomes one when it is free
    bool created = false; // a new Notebook base: it starts with the starter templates
    if (options.demo) {
        this->_temporary = temporary_folder();
        folder = this->_temporary;
        xnote::storage::Base::create(folder, xnote::storage::Mode::Notebook, "Demo");
    } else {
        folder = *options.base;
        if (!xnote::storage::Base::isBase(folder) && is_free(folder)) created = true;
        if (created)
            xnote::storage::Base::create(folder, xnote::storage::Mode::Notebook, folder.filename().string().empty() ? "Notebook" : folder.filename().string());
    }

    this->_worker = std::make_unique<xnote::storage::BaseWorker>(folder);
    this->_store = std::make_unique<xnote::core::BaseStore>(*this->_worker);
    this->_blobStore = std::make_unique<xnote::storage::blobs::BlobStore>(folder, this->_worker->getBase().getLevel() > 0);
    this->_blobs = std::make_unique<xnote::storage::blobs::BlobService>(*this->_worker, *this->_blobStore);
    try {
        (void)this->_blobs->sweep(); // orphans of a crash; a read-only open does nothing
    } catch (...) {
    }

    if (created) seed_templates(*this->_worker);

    if (!created) split_tables(*this->_worker);

    // Fake data goes in before the changes are published: nobody listens yet
    if (options.demo) {
        seed_demo(*this->_worker);
        this->_info.created = today();
    }

    // The window takes the first open base of its mode (the id is the mode in these first versions: one base per run)
    this->_info.mode = xnote::storage::Base::modeName(this->_worker->getBase().getMode());
    this->_info.id = this->_info.mode;
    this->_info.name = this->_worker->getBase().getName();
    this->_info.alias = this->_info.name;
    this->_info.readOnly = this->_worker->getBase().isReadOnly();
}

void xnote::core::OpenBase::close_(void) noexcept
{
    std::error_code error;

    this->_blobs.reset();
    this->_blobStore.reset();
    this->_store.reset();
    this->_worker.reset();
    if (!this->_temporary.empty()) (void)std::filesystem::remove_all(this->_temporary, error);
}
