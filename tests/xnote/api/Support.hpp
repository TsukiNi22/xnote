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
##  @file Support.hpp

File Description:
##  Helpers of the api tests: an in-memory record store and the check of an exception code
\**************************************************************/

#ifndef SUPPORT_H
    #define SUPPORT_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                 // IException, ExternalCode
    #include "xnote/storage/StorageType.hpp"   // xnote::storage::Record, Page, Query, Change, Author
    #include "xnote/api/IRecordStore.hpp"      // xnote::api::IRecordStore
    #include <gtest/gtest.h>                   // ADD_FAILURE, EXPECT_EQ
    #include <functional>                      // std::function
    #include <algorithm>                       // std::find_if
    #include <optional>                        // std::optional
    #include <utility>                         // std::move
    #include <cstdint>                         // std::uint64_t
    #include <cstddef>                         // std::size_t
    #include <string>                          // std::string
    #include <vector>                          // std::vector

namespace tests::api { // namespace start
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

//----------------------------------------------------------------//
/* CLASS */

// Records in a vector (creation order); the cursor of a list is the position of the next record
class FakeStore final: public xnote::api::IRecordStore {
    private:
        std::vector<xnote::storage::Record> _records;
        std::function<void(const xnote::storage::Change&)> _listener;
        std::uint64_t _number = 0;
        std::size_t _generated = 0;

        xnote::storage::Record* find_(const std::string& kind, const std::string& id)
        {
            const auto it = std::find_if(this->_records.begin(), this->_records.end(), [&](const xnote::storage::Record& record) {return record.kind == kind && record.id == id;});

            return it == this->_records.end() ? nullptr : &*it;
        }

        void notify_(const xnote::storage::Op op, const xnote::storage::Record& record, const xnote::storage::Author& author)
        {
            xnote::storage::Change change;

            change.op = op;
            change.kind = record.kind;
            change.id = record.id;
            change.rev = record.rev;
            change.number = ++this->_number;
            change.author = author;
            if (this->_listener) this->_listener(change);
        }

    public:
        xnote::storage::Author lastAuthor; // of the last write

        std::optional<xnote::storage::Record> get(const std::string& kind, const std::string& id) const override
        {
            for (const xnote::storage::Record& record: this->_records)
                if (record.kind == kind && record.id == id) return record;
            return std::nullopt;
        }

        xnote::storage::Page list(const xnote::storage::Query& query) const override
        {
            xnote::storage::Page page;
            std::size_t from = 0;

            if (!query.cursor.empty() && query.cursor.find_first_not_of("0123456789") != std::string::npos)
                throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageInvalidId, "cursor: " + query.cursor);
            if (!query.cursor.empty()) from = std::stoul(query.cursor);

            page.rev = this->_number;
            for (std::size_t i = from; i < this->_records.size(); ++i) {
                const xnote::storage::Record& record = this->_records[i];

                if (record.kind != query.kind || (record.deleted && !query.withDeleted)) continue;
                if (query.limit != 0 && page.records.size() == query.limit) {
                    page.next = std::to_string(i);
                    break;
                }
                page.records.push_back(record);
            }
            return page;
        }

        xnote::storage::Record create(const std::string& kind, const std::string& id, const std::string& data, const xnote::storage::Author& author) override
        {
            xnote::storage::Record record;

            record.kind = kind;
            record.id = id.empty() ? "gen" + std::to_string(++this->_generated) : id;
            if (this->find_(kind, record.id) != nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict);
            record.data = data;
            record.rev = 1;
            record.created = record.updated = 1796376600000; // 2026-12-04T09:30:00.000Z
            this->_records.push_back(record);
            this->lastAuthor = author;
            this->notify_(xnote::storage::Op::Create, record, author);
            return record;
        }

        xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author& author, const xnote::storage::Op op = xnote::storage::Op::Update) override
        {
            xnote::storage::Record* record = this->find_(kind, id);

            if (record == nullptr || (record->deleted && op != xnote::storage::Op::Revert)) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
            if (record->rev != rev) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict);
            record->deleted = false;
            record->data = data;
            ++record->rev;
            this->lastAuthor = author;
            this->notify_(op, *record, author);
            return *record;
        }

        xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author& author) override
        {
            xnote::storage::Record* record = this->find_(kind, id);

            if (record == nullptr || record->deleted) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound);
            if (record->rev != rev) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict);
            record->deleted = true;
            ++record->rev;
            this->lastAuthor = author;
            this->notify_(xnote::storage::Op::Delete, *record, author);
            return *record;
        }

        void setListener(std::function<void(const xnote::storage::Change&)> listener) override {this->_listener = std::move(listener);};
};

} // namespace end
#endif /* SUPPORT_H */
