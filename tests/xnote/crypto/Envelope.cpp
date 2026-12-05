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
##  @file Envelope.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/EnvelopeWriter.hpp"
#include "xnote/crypto/EnvelopeReader.hpp"
#include "xnote/crypto/CryptoFixture.hpp"
#include "xnote/crypto/CryptoType.hpp"
#include "xnote/crypto/Envelope.hpp"
#include "xnote/crypto/Random.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <span>

using utils::exception::ExternalCode;
using xnote::crypto::EnvelopeWriter;
using xnote::crypto::EnvelopeReader;
using xnote::crypto::SecureBuffer;
using xnote::crypto::CHUNK_SIZE;
using xnote::crypto::RECORD_SIZE;
using xnote::crypto::STREAM_ID_SIZE;
using tests::crypto::expectCode;
namespace envelope = xnote::crypto::envelope;

/* ------------------------------- fixture ------------------------------- */

namespace {

const std::vector<std::uint8_t> AAD = {'h', 'e', 'a', 'd', 'e', 'r'};
constexpr std::size_t OVERHEAD = xnote::crypto::NONCE_SIZE + xnote::crypto::TAG_SIZE;

std::vector<std::uint8_t> pattern(const std::size_t size)
{
    std::vector<std::uint8_t> bytes(size);

    for (std::size_t i = 0; i < size; i++)
        bytes[i] = static_cast<std::uint8_t>((i * 31) ^ (i >> 11));
    return bytes;
}

// Pieces of sizes 1, 7, 4093, 65537, 1, 7... over the whole span
template<typename Fn>
void in_pieces(const std::span<const std::uint8_t> bytes, Fn fn)
{
    static constexpr std::size_t SIZES[] = {1, 7, 4093, 65537};
    std::size_t done = 0;

    for (std::size_t i = 0; done < bytes.size(); i++) {
        const std::size_t take = std::min(SIZES[i % 4], bytes.size() - done);

        fn(bytes.subspan(done, take));
        done += take;
    }
}

class EnvelopeTest: public ::testing::Test {
    protected:
        SecureBuffer _key = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);

        std::vector<std::uint8_t> open(const std::span<const std::uint8_t> sealed, const std::span<const std::uint8_t> aad = AAD) {return tests::crypto::bytes(envelope::open(this->_key, sealed, aad));};

        void refused(const std::span<const std::uint8_t> sealed, const ExternalCode code)
        {
            expectCode([&] {(void)envelope::open(this->_key, sealed, AAD);}, code);
        };
};

}

/* -------------------------------- sizes -------------------------------- */

TEST_F(EnvelopeTest, EdgeSizesRoundTrip) {
    for (const std::size_t size: {std::size_t{0}, std::size_t{1}, CHUNK_SIZE - 1, CHUNK_SIZE, CHUNK_SIZE + 1, 2 * CHUNK_SIZE + 5}) {
        const std::vector<std::uint8_t> plain = pattern(size);
        const std::vector<std::uint8_t> sealed = envelope::seal(this->_key, plain, AAD);

        EXPECT_EQ(sealed.size(), envelope::sealedSize(size)) << size;
        EXPECT_EQ(envelope::plainSize(sealed.size()), size) << size;
        EXPECT_EQ(this->open(sealed), plain) << size;
    }
}

TEST_F(EnvelopeTest, SizesOfTheFormat) {
    EXPECT_EQ(envelope::sealedSize(0), STREAM_ID_SIZE + OVERHEAD);
    EXPECT_EQ(envelope::sealedSize(CHUNK_SIZE), STREAM_ID_SIZE + RECORD_SIZE);
    EXPECT_EQ(envelope::sealedSize(CHUNK_SIZE + 1), STREAM_ID_SIZE + RECORD_SIZE + OVERHEAD + 1);
    EXPECT_EQ(envelope::plainSize(STREAM_ID_SIZE + 2 * RECORD_SIZE), 2 * CHUNK_SIZE);
    expectCode([] {(void)envelope::plainSize(STREAM_ID_SIZE + OVERHEAD - 1);}, ExternalCode::CryptoTruncated);
    expectCode([] {(void)envelope::plainSize(STREAM_ID_SIZE + RECORD_SIZE + OVERHEAD - 1);}, ExternalCode::CryptoTruncated);
    expectCode([] {(void)envelope::sealedSize(UINT64_MAX);}, ExternalCode::CryptoInvalidSize);
}

/* ------------------------------ streaming ------------------------------ */

TEST_F(EnvelopeTest, OddPiecesBothWays) {
    const std::vector<std::uint8_t> plain = pattern(2 * CHUNK_SIZE + 12345);
    std::vector<std::uint8_t> sealed;
    std::vector<std::uint8_t> opened;
    EnvelopeWriter writer(this->_key, AAD, [&](const std::span<const std::uint8_t> bytes) {sealed.insert(sealed.end(), bytes.begin(), bytes.end());});
    EnvelopeReader reader(this->_key, AAD, [&](const std::span<const std::uint8_t> bytes) {opened.insert(opened.end(), bytes.begin(), bytes.end());});

    in_pieces(plain, [&](const std::span<const std::uint8_t> piece) {writer.write(piece);});
    writer.finish();
    EXPECT_TRUE(writer.isFinished());
    EXPECT_EQ(writer.getWritten(), plain.size());
    ASSERT_EQ(sealed.size(), envelope::sealedSize(plain.size()));
    in_pieces(sealed, [&](const std::span<const std::uint8_t> piece) {reader.read(piece);});
    reader.finish();
    EXPECT_TRUE(reader.isFinished());
    EXPECT_EQ(reader.getRead(), plain.size());
    EXPECT_EQ(opened, plain);
}

TEST_F(EnvelopeTest, WriterHoldsOneChunkAtMost) {
    const std::vector<std::uint8_t> plain = pattern(CHUNK_SIZE + 1);
    std::size_t out = 0;
    EnvelopeWriter writer(this->_key, AAD, [&](const std::span<const std::uint8_t> bytes) {out += bytes.size();});

    writer.write(std::span(plain).first(CHUNK_SIZE));
    EXPECT_EQ(out, 0u); // a full chunk waits: the last flag is not known yet
    writer.write(std::span(plain).last(1));
    EXPECT_EQ(out, STREAM_ID_SIZE + RECORD_SIZE);
    writer.finish();
    EXPECT_EQ(out, envelope::sealedSize(plain.size()));
}

TEST_F(EnvelopeTest, ReaderSendsOnlyCheckedRecords) {
    const std::vector<std::uint8_t> sealed = envelope::seal(this->_key, pattern(CHUNK_SIZE + 10), AAD);
    std::size_t got = 0;
    EnvelopeReader reader(this->_key, AAD, [&](const std::span<const std::uint8_t> bytes) {got += bytes.size();});

    reader.read(std::span(sealed).first(STREAM_ID_SIZE + RECORD_SIZE));
    EXPECT_EQ(got, 0u); // a full record waits for the next byte
    reader.read(std::span(sealed).subspan(STREAM_ID_SIZE + RECORD_SIZE, 1));
    EXPECT_EQ(got, CHUNK_SIZE);
    reader.read(std::span(sealed).subspan(STREAM_ID_SIZE + RECORD_SIZE + 1));
    reader.finish();
    EXPECT_EQ(got, CHUNK_SIZE + 10);
}

TEST_F(EnvelopeTest, StreamStates) {
    EnvelopeWriter writer(this->_key, AAD, [](const std::span<const std::uint8_t> bytes) {(void)bytes;});
    EnvelopeReader reader(this->_key, AAD, [](const std::span<const std::uint8_t> bytes) {(void)bytes;});
    const std::vector<std::uint8_t> sealed = envelope::seal(this->_key, pattern(5), AAD);

    writer.finish();
    expectCode([&] {writer.write(pattern(1));}, ExternalCode::CryptoInvalidState);
    expectCode([&] {writer.finish();}, ExternalCode::CryptoInvalidState);
    reader.read(std::span(sealed).first(10));
    expectCode([&] {reader.finish();}, ExternalCode::CryptoTruncated); // the stream id is not even complete
    expectCode([&] {reader.read(sealed);}, ExternalCode::CryptoInvalidState);
    expectCode([&] {EnvelopeWriter bad(SecureBuffer(16), AAD, nullptr);}, ExternalCode::CryptoInvalidKey);
    expectCode([&] {EnvelopeReader bad(SecureBuffer(), AAD, nullptr);}, ExternalCode::CryptoInvalidKey);
}

/* ------------------------------- attacks ------------------------------- */

TEST_F(EnvelopeTest, TamperedByteInEachPart) {
    const std::vector<std::uint8_t> sealed = envelope::seal(this->_key, pattern(CHUNK_SIZE + 100), AAD);
    const std::size_t second = STREAM_ID_SIZE + RECORD_SIZE;

    // stream id, nonce, cipher and tag of record 0, then of the last record
    for (const std::size_t at: {std::size_t{0}, STREAM_ID_SIZE + 3, STREAM_ID_SIZE + 500, second - 1, second + 2, second + 20, sealed.size() - 1}) {
        std::vector<std::uint8_t> bad = sealed;

        bad[at] ^= 0x80;
        this->refused(bad, ExternalCode::CryptoAuthFailed);
    }
}

TEST_F(EnvelopeTest, WrongKeyOrAad) {
    const std::vector<std::uint8_t> sealed = envelope::seal(this->_key, pattern(300), AAD);
    const SecureBuffer other = xnote::crypto::random::secret(xnote::crypto::KEY_SIZE);

    expectCode([&] {(void)envelope::open(other, sealed, AAD);}, ExternalCode::CryptoAuthFailed);
    expectCode([&] {(void)this->open(sealed, {});}, ExternalCode::CryptoAuthFailed);
}

TEST_F(EnvelopeTest, TruncatedAtARecord) {
    const std::vector<std::uint8_t> sealed = envelope::seal(this->_key, pattern(2 * CHUNK_SIZE + 5), AAD);

    // The full records left are opened as the last one: their AAD said "not last"
    this->refused(std::span(sealed).first(STREAM_ID_SIZE + 2 * RECORD_SIZE), ExternalCode::CryptoAuthFailed);
    this->refused(std::span(sealed).first(STREAM_ID_SIZE + RECORD_SIZE), ExternalCode::CryptoAuthFailed);
    this->refused(std::span(sealed).first(STREAM_ID_SIZE), ExternalCode::CryptoTruncated);
    this->refused(std::span(sealed).first(5), ExternalCode::CryptoTruncated);
    this->refused({}, ExternalCode::CryptoTruncated);
}

TEST_F(EnvelopeTest, TruncatedInsideARecord) {
    const std::vector<std::uint8_t> sealed = envelope::seal(this->_key, pattern(CHUNK_SIZE + 5000), AAD);

    this->refused(std::span(sealed).first(sealed.size() - 1), ExternalCode::CryptoAuthFailed);
    this->refused(std::span(sealed).first(STREAM_ID_SIZE + RECORD_SIZE - 1), ExternalCode::CryptoAuthFailed);
    this->refused(std::span(sealed).first(STREAM_ID_SIZE + RECORD_SIZE + OVERHEAD - 1), ExternalCode::CryptoTruncated);
}

TEST_F(EnvelopeTest, ExtraBytesAfterTheEnd) {
    std::vector<std::uint8_t> sealed = envelope::seal(this->_key, pattern(CHUNK_SIZE), AAD);

    sealed.push_back(0);
    this->refused(sealed, ExternalCode::CryptoTruncated);
    sealed.resize(sealed.size() + OVERHEAD, 0);
    this->refused(sealed, ExternalCode::CryptoAuthFailed);
}

TEST_F(EnvelopeTest, ReorderedRecords) {
    std::vector<std::uint8_t> sealed = envelope::seal(this->_key, pattern(2 * CHUNK_SIZE + 5), AAD);
    const auto first = sealed.begin() + static_cast<std::ptrdiff_t>(STREAM_ID_SIZE);

    std::swap_ranges(first, first + static_cast<std::ptrdiff_t>(RECORD_SIZE), first + static_cast<std::ptrdiff_t>(RECORD_SIZE));
    this->refused(sealed, ExternalCode::CryptoAuthFailed);
}

TEST_F(EnvelopeTest, RecordOfAnotherStream) {
    const std::vector<std::uint8_t> plain = pattern(CHUNK_SIZE + 7);
    std::vector<std::uint8_t> a = envelope::seal(this->_key, plain, AAD);
    const std::vector<std::uint8_t> b = envelope::seal(this->_key, plain, AAD); // same key, same aad, same text
    std::vector<std::uint8_t> id_swapped = a;

    // Record 0 of b in a: same index, other stream id
    std::copy(b.begin() + static_cast<std::ptrdiff_t>(STREAM_ID_SIZE), b.begin() + static_cast<std::ptrdiff_t>(STREAM_ID_SIZE + RECORD_SIZE), a.begin() + static_cast<std::ptrdiff_t>(STREAM_ID_SIZE));
    this->refused(a, ExternalCode::CryptoAuthFailed);
    // Stream id of b over the records of a
    std::copy(b.begin(), b.begin() + static_cast<std::ptrdiff_t>(STREAM_ID_SIZE), id_swapped.begin());
    this->refused(id_swapped, ExternalCode::CryptoAuthFailed);
}

TEST_F(EnvelopeTest, ReaderStopsAfterAFailure) {
    std::vector<std::uint8_t> sealed = envelope::seal(this->_key, pattern(2 * CHUNK_SIZE + 5), AAD);
    EnvelopeReader reader(this->_key, AAD, [](const std::span<const std::uint8_t> bytes) {(void)bytes;});

    sealed[STREAM_ID_SIZE + 100] ^= 1;
    expectCode([&] {reader.read(sealed);}, ExternalCode::CryptoAuthFailed);
    expectCode([&] {reader.read(pattern(1));}, ExternalCode::CryptoInvalidState);
    expectCode([&] {reader.finish();}, ExternalCode::CryptoInvalidState);
}
