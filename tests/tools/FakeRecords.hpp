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
##  @file FakeRecords.hpp

File Description:
##  In-memory IRecords for the tests of the Notebook (same rules as the repository: ids, revisions, soft delete, edges)
\**************************************************************/

#ifndef FAKERECORDS_H
    #define FAKERECORDS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>               // ErrorException, ExternalCode
    #include "xnote/notebook/IRecords.hpp"   // xnote::notebook::IRecords
    #include <algorithm>                     // std::find_if, std::remove_if, std::count_if
    #include <functional>                    // std::function
    #include <optional>                      // std::optional
    #include <cstdint>                       // std::uint64_t
    #include <string>                        // std::string, std::to_string
    #include <vector>                        // std::vector

namespace tests::tools { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Records in a vector (creation order), edges in another one
class FakeRecords final: public xnote::notebook::IRecords {
    private:
        std::vector<xnote::storage::Record> _records;
        std::vector<xnote::storage::Edge> _edges;
        std::size_t _next = 1;
        std::int64_t _clock = 0; // created and updated: one tick per write

        xnote::storage::Record* find(const std::string& kind, const std::string& id)
        {
            const auto found = std::find_if(this->_records.begin(), this->_records.end(), [&](const xnote::storage::Record& record) {return record.kind == kind && record.id == id;});

            return found == this->_records.end() ? nullptr : &*found;
        }

    public:
        std::size_t writes = 0; // create + update + remove

        xnote::storage::Record create(const std::string& kind, const std::string& data, const xnote::storage::Author&, const std::string& id) override
        {
            xnote::storage::Record record;

            record.kind = kind;
            record.id = id.empty() ? "gen" + std::to_string(this->_next++) : id;
            if (this->find(kind, record.id) != nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict, record.id);
            record.data = data;
            record.rev = 1;
            record.created = record.updated = ++this->_clock;
            this->_records.push_back(record);
            this->writes++;
            return record;
        }

        std::optional<xnote::storage::Record> get(const std::string& kind, const std::string& id) const override
        {
            for (const xnote::storage::Record& record: this->_records)
                if (record.kind == kind && record.id == id) return record;
            return std::nullopt;
        }

        xnote::storage::Page list(const xnote::storage::Query& query) const override
        {
            xnote::storage::Page page;
            std::size_t start = query.cursor.empty() ? 0 : std::stoul(query.cursor);

            for (std::size_t i = start; i < this->_records.size(); i++) {
                if (this->_records[i].kind != query.kind || (this->_records[i].deleted && !query.withDeleted) || this->_records[i].id.rfind(query.prefix, 0) != 0) continue;
                if (query.limit != 0 && page.records.size() >= query.limit) {
                    page.next = std::to_string(i);
                    break;
                }
                page.records.push_back(this->_records[i]);
            }
            return page;
        }

        std::size_t count(const xnote::storage::Query& query) const override
        {
            return static_cast<std::size_t>(std::count_if(this->_records.begin(), this->_records.end(), [&](const xnote::storage::Record& record) {
                return record.kind == query.kind && (!record.deleted || query.withDeleted) && record.id.rfind(query.prefix, 0) == 0;
            }));
        }

        void batch(const std::function<void(void)>& writes, const std::string&) override
        {
            const std::vector<xnote::storage::Record> records = this->_records;
            const std::vector<xnote::storage::Edge> edges = this->_edges;

            try {
                writes();
            } catch (...) { // all or nothing
                this->_records = records;
                this->_edges = edges;
                throw;
            }
        }

        xnote::storage::Record update(const std::string& kind, const std::string& id, const std::string& data, const std::uint64_t rev, const xnote::storage::Author&, const xnote::storage::Op op = xnote::storage::Op::Update) override
        {
            xnote::storage::Record* record = this->find(kind, id);

            if (record == nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound, id);
            if (record->rev != rev) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict, id);
            if (op == xnote::storage::Op::Revert) record->deleted = false;
            record->data = data;
            record->rev++;
            record->updated = ++this->_clock;
            this->writes++;
            return *record;
        }

        xnote::storage::Record remove(const std::string& kind, const std::string& id, const std::uint64_t rev, const xnote::storage::Author&) override
        {
            xnote::storage::Record* record = this->find(kind, id);

            if (record == nullptr) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotFound, id);
            if (record->rev != rev) throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageConflict, id);
            record->deleted = true;
            record->rev++;
            record->updated = ++this->_clock;
            this->writes++;
            return *record;
        }

        void setEdges(const xnote::storage::Ref& from, const std::string& kind, const std::vector<xnote::storage::Ref>& to) override
        {
            this->_edges.erase(std::remove_if(this->_edges.begin(), this->_edges.end(), [&](const xnote::storage::Edge& edge) {return edge.kind == kind && edge.from.kind == from.kind && edge.from.id == from.id;}), this->_edges.end());
            for (const xnote::storage::Ref& target: to) this->_edges.push_back({from, target, kind});
        }

        std::vector<xnote::storage::Edge> getBacklinks(const xnote::storage::Ref& to) const override
        {
            std::vector<xnote::storage::Edge> out;

            for (const xnote::storage::Edge& edge: this->_edges)
                if (edge.to.kind == to.kind && edge.to.id == to.id) out.push_back(edge);
            return out;
        }

        std::vector<xnote::storage::Edge> getEdges(const xnote::storage::Ref& from) const override
        {
            std::vector<xnote::storage::Edge> out;

            for (const xnote::storage::Edge& edge: this->_edges)
                if (edge.from.kind == from.kind && edge.from.id == from.id) out.push_back(edge);
            return out;
        }

        std::size_t edgeCount(void) const {return this->_edges.size();};

        FakeRecords() = default;
        ~FakeRecords() override = default;
};

} // namespace end
#endif /* FAKERECORDS_H */
