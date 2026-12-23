/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Bench.cpp

File Description:
##  Search benchmark of M5: 100 000 fake records, index build and size, query, completion, related, classify and write times
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/search/complete/Complete.hpp"
#include "xnote/search/complete/Similar.hpp"
#include "xnote/storage/Repository.hpp"
#include "xnote/search/Engine.hpp"
#include "xnote/search/Index.hpp"
#include "xnote/search/Match.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <sys/resource.h>
#include <system_error>
#include <filesystem>
#include <functional>
#include <algorithm>
#include <iostream>
#include <unistd.h>
#include <cstdint>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <chrono>
#include <string>
#include <vector>
#include <array>

namespace {

using Clock = std::chrono::steady_clock;

// Deterministic generator (the same base at every run)
class Random {
    private:
        std::uint64_t _state = 0x9e3779b97f4a7c15ULL;

    public:
        std::uint64_t next(void)
        {
            this->_state ^= this->_state << 13;
            this->_state ^= this->_state >> 7;
            this->_state ^= this->_state << 17;
            return this->_state;
        }
        std::size_t below(const std::size_t max) {return static_cast<std::size_t>(this->next() % max);};
};

double ms_since(const Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// p50 and p95 of `runs` calls, in ms
std::array<double, 2> measure(const std::size_t runs, const std::function<void(void)>& fn)
{
    std::vector<double> times;

    fn(); // warm the page cache
    for (std::size_t i = 0; i < runs; ++i) {
        const Clock::time_point start = Clock::now();

        fn();
        times.push_back(ms_since(start));
    }
    std::sort(times.begin(), times.end());
    return {times[times.size() / 2], times[std::min(times.size() - 1, times.size() * 95 / 100)]};
}

std::string fixed(const double value, const int digits = 1)
{
    std::ostringstream out;

    out.setf(std::ios::fixed);
    out.precision(digits);
    out << value;
    return out.str();
}

// Fake words made of syllables: a vocabulary with rare and frequent words, never a real person or place
std::vector<std::string> vocabulary(Random& random, const std::size_t count)
{
    static const std::array<const char*, 24> syllables = {"ka", "lo", "mi", "ne", "ru", "sa", "to", "vi", "bra", "cel", "dor", "fen", "gal", "hor", "lin", "mar", "nor", "pel", "quo", "ris", "sel", "tar", "ven", "zul"};
    std::vector<std::string> out;

    while (out.size() < count) {
        std::string word;
        const std::size_t parts = 2 + random.below(3);

        for (std::size_t i = 0; i < parts; ++i)
            word += syllables[random.below(syllables.size())];
        out.push_back(word);
    }
    return out;
}

// A text of `words` words, Zipf-like: the first words of the vocabulary much more often
std::string text(Random& random, const std::vector<std::string>& words, const std::size_t count)
{
    std::string out;

    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t rank = random.below(4) == 0 ? random.below(words.size()) : random.below(1 + random.below(words.size() / 8));

        out += (i == 0 ? "" : " ") + words[rank];
    }
    return out;
}

std::int64_t index_bytes(sqlite3* db, const std::string& where)
{
    try {
        xnote::storage::Statement statement(db, "SELECT SUM(pgsize) FROM dbstat WHERE " + where);

        return statement.step() ? statement.integer(0) : -1;
    } catch (const utils::exception::IException&) {
        return -1; // no dbstat in this SQLite
    }
}

std::string mib(const std::int64_t bytes)
{
    return bytes < 0 ? std::string("n/a") : fixed(static_cast<double>(bytes) / (1024.0 * 1024.0));
}

}

int main(int argc, char** argv)
{
    std::size_t records = 100000;
    std::size_t runs = 30;
    std::string out_path;

    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string key = argv[i]; // xstyle: ignore LU-ARGS (bench filter only)

        if (key == "--records") records = std::stoul(argv[i + 1]);
        else if (key == "--runs") runs = std::stoul(argv[i + 1]);
        else if (key == "--out") out_path = argv[i + 1];
    }
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("xnote-bench-" + std::to_string(::getpid()));
    std::ostringstream report;
    Random random;
    const std::vector<std::string> words = vocabulary(random, 20000);
    static const std::array<const char*, 4> priorities = {"low", "normal", "high", "urgent"};
    std::vector<std::string> tags;
    const xnote::storage::Author me{"Ada Example", false};

    for (std::size_t i = 0; i < 60; ++i)
        tags.push_back(words[i * 7] + "-" + std::to_string(i));
    try {
        std::error_code ignored;

        std::filesystem::remove_all(folder, ignored);
        std::filesystem::create_directories(folder);
        xnote::storage::Base::create(folder / "base", xnote::storage::Mode::Notebook, "Bench example");
        xnote::storage::Base base(folder / "base");

        base.open();
        sqlite3* db = base.getHandle();
        xnote::storage::Repository repository(base);
        const std::string columns = R"({"title":"Inventory","columns":[{"id":"c1","name":"Name","type":"text"},{"id":"c2","name":"State","type":"select","options":["new","used","broken"]},{"id":"c3","name":"Note","type":"text"}]})";

        repository.create("tables", columns, me, "tb1");
        repository.create("tables", columns, me, "tb2");

        // 1. Write every record (the triggers fill the index queue, flushed after each batch like the Api listener)
        const Clock::time_point write_start = Clock::now();
        std::size_t made = 0;
        std::string first_page;

        while (made < records) {
            repository.batch([&]() {
                for (std::size_t i = 0; i < 1000 && made < records; ++i, ++made) {
                    const std::size_t pick = random.below(100);
                    const std::string id = "r" + std::to_string(made);
                    const std::string tag = "\"" + tags[random.below(tags.size())] + "\",\"" + tags[random.below(12)] + "\"";

                    if (pick < 45 && first_page.empty()) first_page = id;
                    if (pick < 45) repository.create("pages", "{\"title\":\"" + text(random, words, 3 + random.below(4)) + "\",\"tags\":[" + tag + "],\"body\":\"" + text(random, words, 60 + random.below(140)) + "\",\"lang\":\"en\"}", me, id);
                    else if (pick < 70) repository.create("tasks", "{\"title\":\"" + text(random, words, 4) + "\",\"tags\":[" + tag + "],\"note\":\"" + text(random, words, 12) + "\",\"priority\":\"" + priorities[random.below(4)] + "\",\"lang\":\"en\"}", me, id);
                    else if (pick < 82) repository.create("bookmarks", "{\"title\":\"" + text(random, words, 3) + "\",\"site\":\"example.org\",\"url\":\"https://example.org/" + id + "\",\"notes\":\"" + text(random, words, 10) + "\",\"tags\":[" + tag + "]}", me, id);
                    else repository.create("rows", "{\"table\":\"tb" + std::to_string(1 + random.below(2)) + "\",\"cells\":{\"c1\":\"" + text(random, words, 2) + "\",\"c2\":\"" + (random.below(2) == 0 ? "new" : "used") + "\",\"c3\":\"" + text(random, words, 8) + "\"}}", me, id);
                }
            });
            (void)repository.takeChanges();
            (void)xnote::search::Index::flush(db);
        }
        const double write_ms = ms_since(write_start);

        // 2. The index fill alone (what migration 3 does on an existing base), through the rebuild of 5.A in one step
        const Clock::time_point fill_start = Clock::now();

        while (xnote::search::Index::rebuild(db, std::chrono::hours(1)) < 100) { /* one step */ }
        (void)xnote::search::Index::flush(db);
        const double fill_ms = ms_since(fill_start);
        const xnote::search::Status status = xnote::search::Index::status(db, false);

        // 3. Queries per tier: words of the generated vocabulary
        const xnote::search::Engine engine(base);
        const std::string frequent = words[3];
        const std::string rare = words[15000];
        const std::string typo = rare.substr(0, 2) + rare[3] + rare[2] + rare.substr(4);
        const std::vector<std::pair<std::string, std::string>> queries = {
            {"frequent word", frequent}, {"rare word", rare}, {"prefix (typing)", rare.substr(0, rare.size() - 2)}, {"two words", frequent + " " + words[40]},
            {"substring", rare.substr(1, rare.size() - 2) + " "}, {"typo (fuzzy)", typo + " "}, {"tag", "#" + tags[3]}};
        std::string tiers;

        report << "# xnote search benchmark\n\n";
        report << "| What | Value |\n|---|---|\n";
        report << "| records | " << records << " (pages 45 %, tasks 25 %, bookmarks 12 %, rows 18 %) |\n";
        report << "| write of every record, index included | " << fixed(write_ms / 1000.0, 2) << " s (" << fixed(write_ms * 1000.0 / static_cast<double>(records), 0) << " us / record) |\n";
        report << "| index fill alone (migration 3) | " << fixed(fill_ms / 1000.0, 2) << " s |\n";
        report << "| index rows / terms | " << status.rows << " / " << status.terms << " |\n";
        const std::int64_t records_bytes = index_bytes(db, "name = 'records' OR name LIKE 'sqlite_autoindex_records%'");
        const std::int64_t fts_bytes = index_bytes(db, "name IN ('search', 'search_data', 'search_idx', 'search_docsize', 'search_config')");
        const std::int64_t vocabulary_bytes = index_bytes(db, "name LIKE 'search_terms%' OR name LIKE 'search_grams%' OR name LIKE 'search_rows%'");

        report << "| size: records / FTS5 / vocabulary, trigrams and row map | " << mib(records_bytes) << " / " << mib(fts_bytes) << " / " << mib(vocabulary_bytes) << " MiB |\n";
        report << "| size: whole file | " << mib(static_cast<std::int64_t>(std::filesystem::file_size(folder / "base" / "base.xnote", ignored))) << " MiB |\n\n";
        report << "| Query (" << runs << " runs) | Tier of the first | Total | p50 ms | p95 ms |\n|---|---|---|---|---|\n";
        for (const auto &[name, q]: queries) {
            xnote::search::Query query;

            query.text = q;
            query.lang = "en";
            const xnote::search::Results results = engine.search(query);
            const std::array<double, 2> time = measure(runs, [&]() {(void)engine.search(query);});

            report << "| " << name << " | " << (results.results.empty() ? std::string("-") : xnote::search::Match::tierName(results.results.front().tier)) << " | " << results.total << (results.approx ? "+" : "")
                << " | " << fixed(time[0]) << " | " << fixed(time[1]) << " |\n";
        }
        xnote::search::Query grouped;

        grouped.text = frequent;
        grouped.lang = "en";
        grouped.group = true;
        const std::array<double, 2> group_time = measure(runs, [&]() {(void)engine.search(grouped);});

        report << "| frequent word, group=kind | - | - | " << fixed(group_time[0]) << " | " << fixed(group_time[1]) << " |\n\n";

        // 4. Completion, related, classify
        const xnote::search::complete::Complete complete(base);
        const xnote::search::complete::Similar similar(base);
        const xnote::search::complete::ValueQuery priority = {"tasks", "", {"priority"}};
        const xnote::search::complete::ValueQuery state = {"rows", "tb1", {"cells", "c2"}};
        const std::vector<std::pair<std::string, std::function<void(void)>>> calls = {
            {"complete word", [&]() {(void)complete.words(rare.substr(0, 3), 10);}},
            {"complete title", [&]() {(void)complete.titles(rare.substr(0, 4), {}, 10);}},
            {"complete tag (prefix)", [&]() {(void)complete.tags(tags[5].substr(0, 3), 10);}},
            {"complete tag (empty)", [&]() {(void)complete.tags("", 10);}},
            {"complete person", [&]() {(void)complete.people("ad", 10);}},
            {"complete section", [&]() {(void)complete.sections("", 10);}},
            {"complete value (tasks priority)", [&]() {(void)complete.values(priority, "", 10);}},
            {"complete value (rows of a table)", [&]() {(void)complete.values(state, "u", 10);}},
            {"related of a page", [&]() {(void)similar.related("pages", first_page, "en", 5);}},
            {"classify a 60-word text", [&]() {(void)similar.classify("", text(random, words, 60));}},
        };

        report << "| Call (" << runs << " runs) | p50 ms | p95 ms |\n|---|---|---|\n";
        for (const auto &[name, call]: calls) {
            const std::array<double, 2> time = measure(runs, call);

            report << "| " << name << " | " << fixed(time[0]) << " | " << fixed(time[1]) << " |\n";
        }

        // 5. One write of a 10 KiB page on the full base, and the edit of one word of it
        std::string big;
        std::size_t page = 0;

        while (big.size() < 10 * 1024)
            big += words[random.below(words.size())] + " ";
        const std::array<double, 2> create_time = measure(runs, [&]() {
            repository.create("pages", "{\"title\":\"Long page " + std::to_string(page) + "\",\"body\":\"" + big + "\",\"lang\":\"en\"}", me, "big" + std::to_string(page));
            ++page;
            (void)repository.takeChanges();
            (void)xnote::search::Index::flush(db);
        });
        std::uint64_t rev = 1;
        std::size_t edit = 0;
        const std::array<double, 2> edit_time = measure(runs, [&]() {
            repository.update("pages", "big0", "{\"title\":\"Long page 0\",\"body\":\"" + big + words[edit++] + "\",\"lang\":\"en\"}", rev++, me);
            (void)repository.takeChanges();
            (void)xnote::search::Index::flush(db);
        });
        struct rusage usage = {};

        (void)::getrusage(RUSAGE_SELF, &usage);
        report << "| write a 10 KiB page (index included) | " << fixed(create_time[0], 2) << " | " << fixed(create_time[1], 2) << " |\n";
        report << "| edit one word of it | " << fixed(edit_time[0], 2) << " | " << fixed(edit_time[1], 2) << " |\n\n";
        report << "Memory peak of the process: " << usage.ru_maxrss / 1024 << " MiB (the generator and the SQLite page cache included).\n";
        if (!xnote::search::Index::check(db)) report << "\nFTS5 integrity-check: FAILED\n";
    } catch (const std::exception& e) {
        std::cerr << "xnote_bench: " << e.what() << std::endl;
        std::filesystem::remove_all(folder);
        return 1;
    }
    std::filesystem::remove_all(folder);
    std::cout << report.str();
    if (!out_path.empty()) std::ofstream(out_path) << report.str();
    return 0;
}
