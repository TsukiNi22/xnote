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
##  @file EventHub.cpp

File Description:
##  Unit tests of the event streams: queue, broadcast, limit, close
\**************************************************************/

#include "xnote/server/EventStream.hpp"
#include "xnote/server/EventHub.hpp"
#include <gtest/gtest.h>
#include <chrono>
#include <thread>
#include <string>

/* ------------------------------- EventStream ------------------------------- */

TEST(EventStream, WaitTimesOutEmpty) {
    xnote::server::EventStream stream;
    std::string out = "x";

    EXPECT_TRUE(stream.wait(std::chrono::milliseconds(20), out));
    EXPECT_TRUE(out.empty());
}

TEST(EventStream, FramesAreJoinedInOrder) {
    xnote::server::EventStream stream;
    std::string out;

    stream.push("a");
    stream.push("b");
    EXPECT_TRUE(stream.wait(std::chrono::milliseconds(20), out));
    EXPECT_EQ(out, "ab");
}

TEST(EventStream, WaitWakesOnPush) {
    xnote::server::EventStream stream;
    std::string out;
    std::thread pusher([&stream]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        stream.push("late");
    });

    EXPECT_TRUE(stream.wait(std::chrono::milliseconds(3000), out));
    EXPECT_EQ(out, "late");
    pusher.join();
}

TEST(EventStream, CloseEndsTheWait) {
    xnote::server::EventStream stream;
    std::string out;
    std::thread closer([&stream]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        stream.close();
    });

    EXPECT_FALSE(stream.wait(std::chrono::milliseconds(3000), out));
    closer.join();
}

TEST(EventStream, ClosedStreamDrainsBeforeEnding) {
    xnote::server::EventStream stream;
    std::string out;

    stream.push("last");
    stream.close();
    EXPECT_TRUE(stream.wait(std::chrono::milliseconds(20), out));
    EXPECT_EQ(out, "last");
    EXPECT_FALSE(stream.wait(std::chrono::milliseconds(20), out));
}

TEST(EventStream, SlowReaderIsBounded) {
    xnote::server::EventStream stream;
    std::string out;

    for (int i = 0; i < 100000; ++i)
        stream.push(std::string(100, 'x'));
    EXPECT_TRUE(stream.wait(std::chrono::milliseconds(20), out));
    EXPECT_LT(out.size(), 100000U * 100U); // the queue dropped frames instead of growing without limit
}

/* ------------------------------- EventHub ------------------------------- */

TEST(EventHub, PublishReachesEverySubscriber) {
    xnote::server::EventHub hub(3);
    std::shared_ptr<xnote::server::EventStream> first = hub.subscribe();
    std::shared_ptr<xnote::server::EventStream> second = hub.subscribe();
    std::string a;
    std::string b;

    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(hub.count(), 2U);
    hub.publish("change", R"({"base":"main"})");
    EXPECT_TRUE(first->wait(std::chrono::milliseconds(20), a));
    EXPECT_TRUE(second->wait(std::chrono::milliseconds(20), b));
    EXPECT_EQ(a, "event: change\ndata: {\"base\":\"main\"}\n\n");
    EXPECT_EQ(a, b);
}

TEST(EventHub, FrameKeepsOneDataLine) {
    xnote::server::EventHub hub;
    std::shared_ptr<xnote::server::EventStream> stream = hub.subscribe();
    std::string out;

    hub.publish("t", "{\"a\":\n\"b\"}");
    EXPECT_TRUE(stream->wait(std::chrono::milliseconds(20), out));
    EXPECT_EQ(out, "event: t\ndata: {\"a\": \"b\"}\n\n");
}

TEST(EventHub, LimitOfStreams) {
    xnote::server::EventHub hub(2);
    std::shared_ptr<xnote::server::EventStream> first = hub.subscribe();
    std::shared_ptr<xnote::server::EventStream> second = hub.subscribe();

    EXPECT_NE(first, nullptr);
    EXPECT_NE(second, nullptr);
    EXPECT_EQ(hub.subscribe(), nullptr);
    hub.unsubscribe(first);
    EXPECT_EQ(hub.count(), 1U);
    EXPECT_NE(hub.subscribe(), nullptr);
}

TEST(EventHub, UnsubscribedStreamGetsNothing) {
    xnote::server::EventHub hub;
    std::shared_ptr<xnote::server::EventStream> stream = hub.subscribe();
    std::string out;

    hub.unsubscribe(stream);
    hub.publish("t", "{}");
    EXPECT_TRUE(stream->wait(std::chrono::milliseconds(20), out));
    EXPECT_TRUE(out.empty());
}

TEST(EventHub, CloseEndsTheStreamsAndRefusesNewOnes) {
    xnote::server::EventHub hub;
    std::shared_ptr<xnote::server::EventStream> stream = hub.subscribe();
    std::string out;

    hub.close();
    EXPECT_FALSE(stream->wait(std::chrono::milliseconds(20), out));
    EXPECT_EQ(hub.subscribe(), nullptr);
    hub.open();
    EXPECT_NE(hub.subscribe(), nullptr);
}

TEST(EventHub, PublishFromManyThreads) {
    xnote::server::EventHub hub;
    std::shared_ptr<xnote::server::EventStream> stream = hub.subscribe();
    std::thread threads[4];
    std::string out;
    std::string all;

    for (std::thread& thread: threads)
        thread = std::thread([&hub]() {
            for (int i = 0; i < 50; ++i)
                hub.publish("t", "{}");
        });
    for (std::thread& thread: threads)
        thread.join();
    while (stream->wait(std::chrono::milliseconds(10), out) && !out.empty())
        all += out;
    EXPECT_FALSE(all.empty());
}
