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
##  @file Handoff.cpp

File Description:
##  Tests of the second launch: the lock, the record, the proof and the contact with a running copy
\**************************************************************/

#define _Platform
#include <utils/utils.hpp>
#include "xnote/core/app/Handoff.hpp"
#include "xnote/server/Server.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <httplib.h>
#include <fstream>
#include <thread>
#include <string>
#include <chrono>

#ifndef _WIN32
    #include <sys/stat.h>
#endif

using xnote::core::Claim;
using xnote::core::Handoff;

static const std::chrono::milliseconds WAIT_SHORT = std::chrono::milliseconds(300);

/* ---------- key, proof, record ---------- */

TEST(Handoff, TheKeyNamesTheInstallInSixteenHexCharacters) {
    const std::string key = Handoff::keyOf("/tmp/xnote-example/bases");

    EXPECT_EQ(key.size(), 16u);
    EXPECT_EQ(key.find_first_not_of("0123456789abcdef"), std::string::npos);
    EXPECT_EQ(key, Handoff::keyOf("/tmp/xnote-example/bases"));
    EXPECT_NE(key, Handoff::keyOf("/tmp/xnote-example/other"));
}

TEST(Handoff, TheProofDependsOnTheTokenOnly) {
    const std::string token(64, 'a');

    EXPECT_EQ(Handoff::proof(token).size(), 64u);
    EXPECT_EQ(Handoff::proof(token), Handoff::proof(token));
    EXPECT_NE(Handoff::proof(token), Handoff::proof(std::string(64, 'b')));
    EXPECT_NE(Handoff::proof(token), token); // never the token itself
}

TEST(Handoff, ARecordIsParsed) {
    const std::string text = "port=4321\ntoken=" + std::string(64, 'c') + "\npid=77\n";
    const std::optional<xnote::core::HandoffRecord> record = Handoff::parse(text);

    ASSERT_TRUE(record.has_value());
    EXPECT_EQ(record->port, 4321);
    EXPECT_EQ(record->pid, 77);
    EXPECT_EQ(record->token, std::string(64, 'c'));
}

TEST(Handoff, AMalformedRecordIsRefused) {
    const std::string token(64, 'c');

    EXPECT_FALSE(Handoff::parse("").has_value());
    EXPECT_FALSE(Handoff::parse("port=1\npid=1\n").has_value()); // no token
    EXPECT_FALSE(Handoff::parse("port=1\npid=1\ntoken=abc\n").has_value()); // short token
    EXPECT_FALSE(Handoff::parse("port=1\npid=1\ntoken=" + std::string(64, 'g') + "\n").has_value()); // not hex
    EXPECT_FALSE(Handoff::parse("port=0\npid=1\ntoken=" + token + "\n").has_value());
    EXPECT_FALSE(Handoff::parse("port=70000\npid=1\ntoken=" + token + "\n").has_value());
    EXPECT_FALSE(Handoff::parse("port=12x\npid=1\ntoken=" + token + "\n").has_value());
    EXPECT_FALSE(Handoff::parse("port=1\ntoken=" + token + "\n").has_value()); // no pid
    EXPECT_FALSE(Handoff::parse(std::string(300, 'x')).has_value()); // too long to be ours
}

/* ---------- the lock ---------- */

TEST(Handoff, OnlyOneCopyOwnsTheInstall) {
    tests::tools::TempDir folder;
    Handoff first(folder.path(), "aaaaaaaaaaaaaaaa");
    Handoff second(folder.path(), "aaaaaaaaaaaaaaaa");

    EXPECT_EQ(first.claim(), Claim::Owner);
    EXPECT_TRUE(first.owns());
    EXPECT_EQ(first.claim(), Claim::Owner); // idempotent
    EXPECT_EQ(second.claim(), Claim::Taken);
    EXPECT_FALSE(second.owns());
}

TEST(Handoff, AnotherInstallIsAnotherLock) {
    tests::tools::TempDir folder;
    Handoff first(folder.path(), "aaaaaaaaaaaaaaaa");
    Handoff other(folder.path(), "bbbbbbbbbbbbbbbb");

    EXPECT_EQ(first.claim(), Claim::Owner);
    EXPECT_EQ(other.claim(), Claim::Owner);
}

TEST(Handoff, TheLockIsFreedWithTheCopy) {
    tests::tools::TempDir folder;
    Handoff second(folder.path(), "aaaaaaaaaaaaaaaa");

    {
        Handoff first(folder.path(), "aaaaaaaaaaaaaaaa");

        ASSERT_EQ(first.claim(), Claim::Owner);
        ASSERT_TRUE(first.publish(4321));
        EXPECT_TRUE(std::filesystem::exists(folder / "aaaaaaaaaaaaaaaa.run"));
        EXPECT_EQ(second.claim(), Claim::Taken);
    } // a crash frees the same lock: the kernel closes the file
    EXPECT_FALSE(std::filesystem::exists(folder / "aaaaaaaaaaaaaaaa.run")); // the clean end removes the record
    EXPECT_EQ(second.claim(), Claim::Owner);
}

TEST(Handoff, WithoutASafeFolderTheHandoffIsOff) {
    tests::tools::TempDir folder;
    std::ofstream(folder / "file") << "x";
    Handoff handoff(folder / "file" / "inside", "aaaaaaaaaaaaaaaa"); // below a file: no folder can be made
    Handoff nothing({}, "aaaaaaaaaaaaaaaa");

    EXPECT_EQ(handoff.claim(), Claim::Unavailable);
    EXPECT_EQ(nothing.claim(), Claim::Unavailable);
    EXPECT_FALSE(handoff.publish(1)); // not owner: nothing written
}

#ifndef _WIN32
    TEST(Handoff, TheFolderIsClosedToTheOthers) {
        tests::tools::TempDir parent;
        struct stat info{};
        Handoff handoff(parent / "run", "aaaaaaaaaaaaaaaa");

        ASSERT_EQ(handoff.claim(), Claim::Owner);
        ASSERT_EQ(::stat((parent / "run").c_str(), &info), 0);
        EXPECT_EQ(info.st_mode & 077, 0u);
        ASSERT_TRUE(handoff.publish(4321));
        ASSERT_EQ(::stat((parent / "run" / "aaaaaaaaaaaaaaaa.run").c_str(), &info), 0);
        EXPECT_EQ(info.st_mode & 0777, 0600u);
    }

    TEST(Handoff, ALinkInPlaceOfTheFolderIsNeverUsed) {
        tests::tools::TempDir parent;
        std::filesystem::create_directory(parent / "real");
        std::filesystem::create_directory_symlink(parent / "real", parent / "link");
        Handoff handoff(parent / "link", "aaaaaaaaaaaaaaaa");

        EXPECT_EQ(handoff.claim(), Claim::Unavailable);
    }

    TEST(Handoff, ARecordOpenToTheOthersIsNotBelieved) {
        tests::tools::TempDir folder;
        Handoff owner(folder.path(), "aaaaaaaaaaaaaaaa");
        Handoff caller(folder.path(), "aaaaaaaaaaaaaaaa");

        ASSERT_EQ(owner.claim(), Claim::Owner);
        ASSERT_TRUE(owner.publish(4321));
        ASSERT_EQ(::chmod((folder / "aaaaaaaaaaaaaaaa.run").c_str(), 0644), 0);
        EXPECT_FALSE(caller.contact(WAIT_SHORT).reached);
    }
#endif

/* ---------- the contact ---------- */

namespace {

// A real server of the app with the route of the handoff, the way the core wires it
struct Running {
    xnote::server::Server server;
    Handoff* handoff = nullptr;
    bool focused = true;
    int raised = 0;

    explicit Running(Handoff& owner): handoff(&owner)
    {
        this->server.setHandoff([this](const std::string_view token) -> std::optional<std::pair<std::string, bool>> {
            if (!this->handoff->accepts(token)) return std::nullopt;
            this->raised += 1;
            return std::make_pair(Handoff::proof(token), this->focused);
        });
        this->server.start();
    }
};

} // namespace

TEST(Handoff, ASecondLaunchRaisesTheWindowOfTheRunningCopy) {
    tests::tools::TempDir folder;
    Handoff owner(folder.path(), "aaaaaaaaaaaaaaaa");
    Handoff caller(folder.path(), "aaaaaaaaaaaaaaaa");

    ASSERT_EQ(owner.claim(), Claim::Owner);

    Running running(owner);

    ASSERT_TRUE(owner.publish(running.server.getPort()));

    const xnote::core::HandoffAnswer answer = caller.contact(std::chrono::seconds(3));

    EXPECT_TRUE(answer.reached);
    EXPECT_TRUE(answer.focused);
    EXPECT_EQ(answer.pid, utils::platform::getpid());
    EXPECT_EQ(running.raised, 1);
}

TEST(Handoff, ABackendThatCannotRaiseIsSaid) {
    tests::tools::TempDir folder;
    Handoff owner(folder.path(), "aaaaaaaaaaaaaaaa");
    Handoff caller(folder.path(), "aaaaaaaaaaaaaaaa");

    ASSERT_EQ(owner.claim(), Claim::Owner);

    Running running(owner);

    running.focused = false;
    ASSERT_TRUE(owner.publish(running.server.getPort()));

    const xnote::core::HandoffAnswer answer = caller.contact(std::chrono::seconds(3));

    EXPECT_TRUE(answer.reached);
    EXPECT_FALSE(answer.focused);
}

TEST(Handoff, AWrongTokenRaisesNothing) {
    tests::tools::TempDir folder;
    Handoff owner(folder.path(), "aaaaaaaaaaaaaaaa");
    Handoff caller(folder.path(), "aaaaaaaaaaaaaaaa");

    ASSERT_EQ(owner.claim(), Claim::Owner);

    Running running(owner);

    ASSERT_TRUE(owner.publish(running.server.getPort()));
    {
        std::ofstream record(folder / "aaaaaaaaaaaaaaaa.run", std::ios::trunc); // a record written by someone who does not know the token

        record << "port=" << running.server.getPort() << "\ntoken=" << std::string(64, 'f') << "\npid=1\n";
    }
    EXPECT_FALSE(caller.contact(WAIT_SHORT).reached);
    EXPECT_EQ(running.raised, 0);
    EXPECT_FALSE(owner.accepts(std::string(64, 'f')));
    EXPECT_FALSE(owner.accepts(""));
}

TEST(Handoff, AnAnswerWithoutTheProofIsNotTrusted) {
    tests::tools::TempDir folder;
    Handoff owner(folder.path(), "aaaaaaaaaaaaaaaa");
    Handoff caller(folder.path(), "aaaaaaaaaaaaaaaa");
    httplib::Server fake; // whatever else listens on the port written in the record
    int calls = 0;

    ASSERT_EQ(owner.claim(), Claim::Owner);
    fake.Post("/handoff", [&calls](const httplib::Request&, httplib::Response& response) {calls += 1; response.status = 204; response.set_header("X-Xnote-Proof", std::string(64, '0'));});

    const int port = fake.bind_to_any_port("127.0.0.1");

    ASSERT_GT(port, 0);
    std::thread serving([&fake]() {fake.listen_after_bind();});
    fake.wait_until_ready();
    ASSERT_TRUE(owner.publish(static_cast<std::uint16_t>(port)));
    EXPECT_FALSE(caller.contact(WAIT_SHORT).reached);
    EXPECT_GT(calls, 0);
    fake.stop();
    serving.join();
}

TEST(Handoff, NothingListeningMeansNoAnswer) {
    tests::tools::TempDir folder;
    Handoff owner(folder.path(), "aaaaaaaaaaaaaaaa");
    Handoff caller(folder.path(), "aaaaaaaaaaaaaaaa");

    ASSERT_EQ(owner.claim(), Claim::Owner);
    ASSERT_TRUE(owner.publish(1)); // nobody there
    EXPECT_FALSE(caller.contact(WAIT_SHORT).reached);
}

TEST(Handoff, ACopyThatIsStartingIsWaitedFor) {
    tests::tools::TempDir folder;
    Handoff owner(folder.path(), "aaaaaaaaaaaaaaaa");
    Handoff caller(folder.path(), "aaaaaaaaaaaaaaaa");

    ASSERT_EQ(owner.claim(), Claim::Owner);

    Running running(owner);
    std::thread late([&owner, &running]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(400)); // the server listens, the record comes after
        (void)owner.publish(running.server.getPort());
    });
    const xnote::core::HandoffAnswer answer = caller.contact(std::chrono::seconds(5));

    late.join();
    EXPECT_TRUE(answer.reached);
}
