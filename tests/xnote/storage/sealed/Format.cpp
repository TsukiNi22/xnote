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
##  @file Format.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedType.hpp"
#include "xnote/storage/sealed/Format.hpp"
#include "xnote/storage/TempBase.hpp"
#include "xnote/crypto/Envelope.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <vector>
#include <string>
#include <array>

namespace sealed = xnote::storage::sealed;
namespace format = xnote::storage::sealed::format;

/* ------------------------------- helpers ------------------------------- */

namespace {

const std::uint64_t EMPTY_REGION = sealed::SAVE_SALT_SIZE + xnote::crypto::envelope::sealedSize(sealed::PADDING_MIN);

sealed::Header sample(void)
{
    sealed::Header header;

    header.counter = {7, 2};
    header.fileId.fill(0x11);
    header.salt.fill(0x22);
    header.params = {256, 1, 1};
    header.mode = xnote::storage::Mode::Vault;
    header.level = 1;
    header.maxFailures = 10;
    header.alias = "vault-example";
    header.displayName = "Vault \xc3\xa9xample";
    header.slots[0].fill(0x33);
    header.slots[1].fill(0x44);
    header.regionSizes = {EMPTY_REGION, EMPTY_REGION};
    return header;
}

// raw with its check computed again (a forged field that passes the checksum)
void recheck(std::vector<std::uint8_t>& raw)
{
    const std::array<std::uint8_t, sealed::CHECK_SIZE> check = format::headerCheck(raw);

    std::copy(check.begin(), check.end(), raw.end() - sealed::CHECK_SIZE);
}

}

/* ------------------------------- header ------------------------------- */

TEST(SealedFormat, RoundTrip) {
    const sealed::Header header = sample();
    const std::vector<std::uint8_t> raw = format::serialize(header);
    const sealed::Header read = format::parse(raw, raw.size() + 2 * EMPTY_REGION);

    EXPECT_EQ(read.size, raw.size());
    EXPECT_EQ(read.counter.seq, 7u);
    EXPECT_EQ(read.counter.failures, 2u);
    EXPECT_TRUE(read.counterValid);
    EXPECT_EQ(read.fileId, header.fileId);
    EXPECT_EQ(read.salt, header.salt);
    EXPECT_EQ(read.params.memory, 256u);
    EXPECT_EQ(read.mode, xnote::storage::Mode::Vault);
    EXPECT_EQ(read.level, 1);
    EXPECT_EQ(read.maxFailures, 10);
    EXPECT_EQ(read.alias, header.alias);
    EXPECT_EQ(read.displayName, header.displayName);
    EXPECT_EQ(read.slots, header.slots);
    EXPECT_EQ(read.regionSizes, header.regionSizes);
    EXPECT_EQ(raw[88], 2); // mode and level in the binding part
    EXPECT_EQ(raw[89], 1);
    EXPECT_EQ(raw[90], 10); // maxFailures opens the clear part
}

TEST(SealedFormat, Offsets) {
    sealed::Header header = sample();
    const std::vector<std::uint8_t> raw = format::serialize(header);

    header.size = raw.size();
    for (std::size_t i = 0; i < sealed::SLOT_COUNT; ++i)
        EXPECT_TRUE(std::equal(header.slots[i].begin(), header.slots[i].end(), raw.begin() + static_cast<std::ptrdiff_t>(format::slotOffset(header, i))));
    EXPECT_EQ(format::regionOffset(header, 0), raw.size());
    EXPECT_EQ(format::regionOffset(header, 1), raw.size() + EMPTY_REGION);
    EXPECT_EQ(format::binding(header).size(), 8u + 46u);
    EXPECT_NE(format::slotAad(header, 0), format::slotAad(header, 1));
    EXPECT_NE(format::regionAad(header, 0), format::slotAad(header, 0));
}

TEST(SealedFormat, ClearFieldsOutOfTheBinding) {
    sealed::Header header = sample();
    const std::vector<std::uint8_t> before = format::slotAad(header, 0);

    header.alias = "renamed-example";
    header.displayName.clear();
    header.maxFailures = 0;
    EXPECT_EQ(format::slotAad(header, 0), before);
    header.level = 3;
    EXPECT_NE(format::slotAad(header, 0), before);
}

TEST(SealedFormat, Limits) {
    const std::vector<std::uint8_t> raw = format::serialize(sample());
    std::vector<std::uint8_t> bad = raw;

    // damage, file size, magic, version
    bad[95] ^= 0x01;
    tests::storage::expectCode([&](void) {(void)format::parse(bad, bad.size() + 2 * EMPTY_REGION);}, utils::exception::ExternalCode::StorageBaseInvalid);
    tests::storage::expectCode([&](void) {(void)format::parse(raw, raw.size() + 2 * EMPTY_REGION + 1);}, utils::exception::ExternalCode::StorageBaseInvalid);
    tests::storage::expectCode([&](void) {(void)format::parse(raw, raw.size() + 2 * EMPTY_REGION - 1);}, utils::exception::ExternalCode::StorageBaseInvalid);
    bad = raw;
    bad[0] = 'Y';
    tests::storage::expectCode([&](void) {(void)format::parse(bad, bad.size() + 2 * EMPTY_REGION);}, utils::exception::ExternalCode::StorageBaseInvalid);
    bad = raw;
    bad[7] = 2;
    recheck(bad);
    tests::storage::expectCode([&](void) {(void)format::parse(bad, bad.size() + 2 * EMPTY_REGION);}, utils::exception::ExternalCode::StorageSchemaTooNew);

    // forged fields with a good checksum
    bad = raw;
    bad[89] = 2; // level 2
    recheck(bad);
    tests::storage::expectCode([&](void) {(void)format::parse(bad, bad.size() + 2 * EMPTY_REGION);}, utils::exception::ExternalCode::StorageBaseInvalid);
    bad = raw;
    bad[90] = 51; // maxFailures
    recheck(bad);
    tests::storage::expectCode([&](void) {(void)format::parse(bad, bad.size() + 2 * EMPTY_REGION);}, utils::exception::ExternalCode::StorageBaseInvalid);
    bad = raw;
    bad[76] = 0x01; // memory over the cap (16 GiB)
    recheck(bad);
    tests::storage::expectCode([&](void) {(void)format::parse(bad, bad.size() + 2 * EMPTY_REGION);}, utils::exception::ExternalCode::StorageBaseInvalid);
    bad = raw;
    bad[bad.size() - sealed::CHECK_SIZE - 1] ^= 0x01; // L1 is not an envelope size
    recheck(bad);
    tests::storage::expectCode([&](void) {(void)format::parse(bad, bad.size() + 2 * EMPTY_REGION);}, utils::exception::ExternalCode::StorageBaseInvalid);
}

TEST(SealedFormat, SerializeRefusesBadFields) {
    sealed::Header header = sample();

    header.alias.clear();
    tests::storage::expectCode([&](void) {(void)format::serialize(header);}, utils::exception::ExternalCode::StorageInvalidSpec);
    header.alias = std::string(sealed::ALIAS_MAX + 1, 'a');
    tests::storage::expectCode([&](void) {(void)format::serialize(header);}, utils::exception::ExternalCode::StorageInvalidSpec);
    header.alias = "bad-\xff-example"; // not UTF-8
    tests::storage::expectCode([&](void) {(void)format::serialize(header);}, utils::exception::ExternalCode::StorageInvalidSpec);
    header = sample();
    header.level = 2;
    tests::storage::expectCode([&](void) {(void)format::serialize(header);}, utils::exception::ExternalCode::StorageInvalidSpec);
    header = sample();
    header.maxFailures = sealed::MAX_FAILURES_MAX + 1;
    tests::storage::expectCode([&](void) {(void)format::serialize(header);}, utils::exception::ExternalCode::StorageInvalidSpec);
    header = sample();
    header.alias = std::string(sealed::ALIAS_MAX, 'a');
    header.displayName = std::string(sealed::DISPLAY_NAME_MAX, 'd');
    EXPECT_NO_THROW((void)format::serialize(header));
}

/* ------------------------------- counter ------------------------------- */

TEST(SealedFormat, CounterRecords) {
    sealed::Header header = sample();
    std::vector<std::uint8_t> raw = format::serialize(header); // {6, 2} and {7, 2}
    const std::size_t newer = format::counterOffset(header.counter);
    const std::size_t older = format::counterOffset({header.counter.seq - 1, 0});
    std::vector<std::uint8_t> damaged = raw;

    ASSERT_NE(newer, older);
    EXPECT_EQ(format::readCounter(raw, header.fileId)->seq, 7u);
    damaged[newer + 12] ^= 0x01;
    EXPECT_EQ(format::readCounter(damaged, header.fileId)->seq, 6u); // the older record holds
    damaged[older + 12] ^= 0x01;
    EXPECT_FALSE(format::readCounter(damaged, header.fileId).has_value());
    EXPECT_FALSE(format::parse(damaged, damaged.size() + 2 * EMPTY_REGION).counterValid); // the counter is out of the check

    // the next write goes to the older record, and wins
    const sealed::Counter next = {header.counter.seq + 1, 3};
    const std::array<std::uint8_t, sealed::COUNTER_RECORD_SIZE> record = format::counterRecord(next, header.fileId);

    EXPECT_EQ(format::counterOffset(next), older);
    std::copy(record.begin(), record.end(), raw.begin() + static_cast<std::ptrdiff_t>(older));
    EXPECT_EQ(format::readCounter(raw, header.fileId)->failures, 3u);

    // another file id: no record is valid
    header.fileId.fill(0x99);
    EXPECT_FALSE(format::readCounter(raw, header.fileId).has_value());
}

TEST(SealedFormat, CounterSeqWraps) {
    sealed::Header header = sample();
    std::vector<std::uint8_t> raw;

    header.counter = {0, 1}; // the previous record is 0xffffffff
    raw = format::serialize(header);
    EXPECT_EQ(format::readCounter(raw, header.fileId)->seq, 0u);
    EXPECT_EQ(format::readCounter(raw, header.fileId)->failures, 1u);
}

/* ------------------------------- body ------------------------------- */

TEST(SealedFormat, Padme) {
    EXPECT_EQ(format::padme(0), sealed::PADDING_MIN);
    EXPECT_EQ(format::padme(8), sealed::PADDING_MIN);
    EXPECT_EQ(format::padme(sealed::PADDING_MIN), sealed::PADDING_MIN);
    EXPECT_EQ(format::padme(sealed::PADDING_MIN + 1), sealed::PADDING_MIN + 32 * 1024);
    for (const std::uint64_t size: std::vector<std::uint64_t>{1234567, 9999999, 123456789, sealed::IMAGE_MAX + 8}) {
        const std::uint64_t padded = format::padme(size);

        EXPECT_GE(padded, size);
        EXPECT_LE(padded - size, size * 12 / 100);
        EXPECT_EQ(format::padme(padded), padded);
    }
}
