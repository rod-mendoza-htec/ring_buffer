#include <gtest/gtest.h>

#include <type_traits>
#include <utility>
#include <filesystem>
#include <vector>

#include "event_buffer.hpp"

static_assert(!std::is_copy_constructible_v<ring::EventBuffer>);
static_assert(!std::is_copy_assignable_v<ring::EventBuffer>);
static_assert(std::is_move_constructible_v<ring::EventBuffer>);

TEST(EventBufferTest, ConstructionAndAutomaticDestruction) {
    ring::EventBuffer buffer(128, EVENT_REJECT_NEW);
    EXPECT_TRUE(buffer.empty());

}

TEST(EventBufferTest, MoveConstruction) {
    ring::EventBuffer origin(128, EVENT_REJECT_NEW);
    const ring::Event event{
        123,
        7,
        ring::Severity::Warning,
        {0x00, 0xFF}
    };
    origin.push(event);

    ring::EventBuffer dest(std::move(origin));
    EXPECT_EQ(dest.size(), 1);
    EXPECT_EQ(dest.capacity(), 128);

    const std::optional<ring::Event> moved_event = dest.peek();
    ASSERT_TRUE(moved_event.has_value());
    EXPECT_EQ(moved_event->timestamp, event.timestamp);
    EXPECT_EQ(moved_event->type, event.type);
    EXPECT_EQ(moved_event->severity, event.severity);
    EXPECT_EQ(moved_event->payload, event.payload);
}

TEST(EventBufferTest, MoveAssignment) {
    ring::EventBuffer origin(128, EVENT_REJECT_NEW);
    const ring::Event event{
        123,
        1,
        ring::Severity::Warning,
        {0x00, 0xFF}
    };
    origin.push(event);

    ring::EventBuffer dest(64, EVENT_DROP_OLDEST);
    const ring::Event event2{
        999,
        2,
        ring::Severity::Debug,
        {0xAA, 0xBB, 0xCC}
    };

    dest.push(event2);

    EXPECT_EQ(dest.capacity(), 64);

    dest = std::move(origin);

    EXPECT_EQ(dest.capacity(), 128);

    const std::optional<ring::Event> moved_event = dest.peek();
    ASSERT_TRUE(moved_event.has_value());
    EXPECT_EQ(moved_event->timestamp, event.timestamp);
    EXPECT_EQ(moved_event->type, event.type);
    EXPECT_EQ(moved_event->severity, event.severity);
    EXPECT_EQ(moved_event->payload, event.payload);
}

TEST(EventBufferTest, SelfMoveAssignment) {
    ring::EventBuffer origin(128, EVENT_REJECT_NEW);
    const ring::Event event{
        123,
        1,
        ring::Severity::Warning,
        {0x00, 0xFF}
    };
    origin.push(event);

    EXPECT_EQ(origin.capacity(), 128);

    auto* self = &origin;
    origin = std::move(*self);

    EXPECT_EQ(origin.capacity(), 128);

    const std::optional<ring::Event> moved_event = origin.peek();
    ASSERT_TRUE(moved_event.has_value());
    EXPECT_EQ(moved_event->timestamp, event.timestamp);
    EXPECT_EQ(moved_event->type, event.type);
    EXPECT_EQ(moved_event->severity, event.severity);
    EXPECT_EQ(moved_event->payload, event.payload);

}

TEST(EventBufferTest, MovedDestruction) {
    ring::EventBuffer origin(128, EVENT_REJECT_NEW);
    const ring::Event event{
        123,
        7,
        ring::Severity::Warning,
        {0x00, 0xFF}
    };
    origin.push(event);

    {
        ring::EventBuffer dest(std::move(origin));
        EXPECT_EQ(dest.size(), 1);
        EXPECT_EQ(dest.capacity(), 128);

        const std::optional<ring::Event> moved_event = dest.peek();
        ASSERT_TRUE(moved_event.has_value());
        EXPECT_EQ(moved_event->timestamp, event.timestamp);
        EXPECT_EQ(moved_event->type, event.type);
        EXPECT_EQ(moved_event->severity, event.severity);
        EXPECT_EQ(moved_event->payload, event.payload);
    }
}

TEST(EventBufferTest, EmptyAndBinaryPayloads) {
    ring::EventBuffer buffer(128, EVENT_REJECT_NEW);
    EXPECT_EQ(buffer.pop(), std::nullopt);
    EXPECT_EQ(buffer.peek(), std::nullopt);

    const ring::Event event{
        123,
        7,
        ring::Severity::Warning,
        {0x00, 0x00}
    };
    buffer.push(event);
    
    std::optional<ring::Event> out = buffer.peek();
    
    ASSERT_TRUE(out.has_value());
    EXPECT_EQ(out->timestamp, event.timestamp);
    EXPECT_EQ(out->type, event.type);
    EXPECT_EQ(out->severity, event.severity);
    EXPECT_EQ(out->payload, event.payload);

    out = buffer.pop();
    ASSERT_TRUE(out.has_value());
    EXPECT_EQ(out->timestamp, event.timestamp);
    EXPECT_EQ(out->type, event.type);
    EXPECT_EQ(out->severity, event.severity);
    EXPECT_EQ(out->payload, event.payload);
    
    const ring::Event event2{
        124,
        7,
        ring::Severity::Debug,
        {0xFF, 0xFF}
    };
    
    buffer.push(event2);

    std::optional<ring::Event> out_2 = buffer.peek();

    ASSERT_TRUE(out_2.has_value());
    EXPECT_EQ(out_2->timestamp, event2.timestamp);
    EXPECT_EQ(out_2->type, event2.type);
    EXPECT_EQ(out_2->severity, event2.severity);
    EXPECT_EQ(out_2->payload, event2.payload);

    out_2 = buffer.pop();
    ASSERT_TRUE(out_2.has_value());
    EXPECT_EQ(out_2->timestamp, event2.timestamp);
    EXPECT_EQ(out_2->type, event2.type);
    EXPECT_EQ(out_2->severity, event2.severity);
    EXPECT_EQ(out_2->payload, event2.payload);

}   

TEST(EventBufferTest, InvalidSeverityIsRejected) {
    ring::EventBuffer buffer(128, EVENT_REJECT_NEW);
    const ring::Event event{
        123,
        1,
        static_cast<ring::Severity>(99),
        {}
    };

    try {
        buffer.push(event);
        FAIL() << "Expected ring::Error";
    } catch (const ring::Error& error) {
        EXPECT_EQ(error.result(), RING_ERROR_MALFORMED);
        EXPECT_STREQ(error.what(), "Invalid Severity");
    }
}

TEST(EventBufferTest, WrapperPersistence) {
    ring::EventBuffer origin(128, EVENT_REJECT_NEW);
    const ring::Event event{
        123,
        1,
        ring::Severity::Warning,
        {0x00, 0xFF}
    };
    origin.push(event);

    const ring::Event event2{
        124,
        9,
        ring::Severity::Debug,
        {0xAA, 0xBB}
    };
    origin.push(event2);

    origin.save("save_buffer");

    ring::EventBuffer dest(ring::EventBuffer::load("save_buffer"));

    std::optional<ring::Event> out = dest.pop();
    ASSERT_TRUE(out.has_value());
    EXPECT_EQ(out->timestamp, event.timestamp);
    EXPECT_EQ(out->type, event.type);
    EXPECT_EQ(out->severity, event.severity);
    EXPECT_EQ(out->payload, event.payload);

    out = dest.pop();
    ASSERT_TRUE(out.has_value());
    EXPECT_EQ(out->timestamp, event2.timestamp);
    EXPECT_EQ(out->type, event2.type);
    EXPECT_EQ(out->severity, event2.severity);
    EXPECT_EQ(out->payload, event2.payload);

    std::filesystem::remove("save_buffer");

}

TEST(EventBufferTest, ObjectsEnteringAndLeaving) {
    ring::EventBuffer outer(128, EVENT_REJECT_NEW);
    EXPECT_TRUE(outer.empty());

    {
        std::vector<ring::EventBuffer> buffers;
        buffers.reserve(50);

        for (std::size_t i = 0; i < 50; ++i) {
            const EventOverflowPolicy policy =
                (i % 2 == 0) ? EVENT_REJECT_NEW : EVENT_DROP_OLDEST;
            buffers.emplace_back(128, policy);
            EXPECT_TRUE(buffers.back().empty());
        }
    }
}
