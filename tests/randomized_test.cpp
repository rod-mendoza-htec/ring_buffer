#include <gtest/gtest.h>

#include "event_buffer.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <deque>
#include <iostream>
#include <optional>
#include <random>
#include <string>
#include <utility>

namespace {

constexpr std::uint64_t kSeed = 0xD10A2026ULL;
constexpr std::size_t kOperationsPerConfiguration = 20000;

class TemporaryFile {
public:
    TemporaryFile() {
        const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
                ("event-buffer-random-" + std::to_string(ticks) + ".bin");
    }

    ~TemporaryFile() {
        std::remove(path_.string().c_str());
    }

    const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

std::size_t encoded_size(const ring::Event& event) {
    return static_cast<std::size_t>(EVENT_SIZE) + event.payload.size();
}

std::size_t used_bytes(const std::deque<ring::Event>& events) {
    std::size_t total = 0;
    for (const ring::Event& event : events) {
        total += encoded_size(event);
    }
    return total;
}

bool same_event(const ring::Event& actual, const ring::Event& expected) {
    return actual.timestamp == expected.timestamp &&
           actual.type == expected.type &&
           actual.severity == expected.severity &&
           actual.payload == expected.payload;
}

bool matches_state(
    const ring::EventBuffer& buffer,
    const std::deque<ring::Event>& expected,
    std::size_t capacity,
    EventOverflowPolicy policy
) {
    if (buffer.capacity() != capacity ||
        buffer.policy() != policy ||
        buffer.size() != expected.size() ||
        buffer.used_bytes() != used_bytes(expected) ||
        buffer.empty() != expected.empty()) {
        return false;
    }
    const std::optional<ring::Event> actual_front = buffer.peek();
    return actual_front.has_value() == !expected.empty() &&
           (expected.empty() || same_event(*actual_front, expected.front()));
}

ring::Event random_event(std::mt19937_64& random) {
    ring::Event event{
        random(),
        static_cast<std::uint16_t>(random() % 65536U),
        static_cast<ring::Severity>(random() % 4U),
        {}
    };
    const std::size_t payload_size = static_cast<std::size_t>(random() % 33U);
    event.payload.reserve(payload_size);
    for (std::size_t i = 0; i < payload_size; ++i) {
        event.payload.push_back(static_cast<std::uint8_t>(random() % 256U));
    }
    return event;
}

}

TEST(RandomizedEventBuffer, MatchesDequeReference) {
    std::mt19937_64 random(kSeed);
    constexpr std::array<std::size_t, 3> capacities{64, 128, 256};
    constexpr std::array<EventOverflowPolicy, 2> policies{
        EVENT_REJECT_NEW,
        EVENT_DROP_OLDEST
    };
    constexpr std::size_t operation_count =
        capacities.size() * policies.size() * kOperationsPerConfiguration;
    std::size_t operation_number = 0;

    std::cout << "Randomized test seed: " << kSeed
              << ", operations: " << operation_count << '\n';

    for (const std::size_t capacity : capacities) {
        for (const EventOverflowPolicy policy : policies) {
            ring::EventBuffer buffer(capacity, policy);
            std::deque<ring::Event> expected;
            std::deque<ring::Event> saved_events;
            TemporaryFile file;
            buffer.save(file.path());

            for (std::size_t i = 0; i < kOperationsPerConfiguration; ++i) {
                ++operation_number;
                SCOPED_TRACE(::testing::Message()
                             << "seed=" << kSeed
                             << " operation=" << operation_number
                             << " capacity=" << capacity
                             << " policy=" << static_cast<int>(policy));

                switch (random() % 5U) {
                    case 0: {
                        ring::Event event = random_event(random);
                        const std::size_t event_size = encoded_size(event);
                        std::size_t model_used = used_bytes(expected);
                        if (policy == EVENT_REJECT_NEW &&
                            event_size > capacity - model_used) {
                            bool rejected = false;
                            try {
                                buffer.push(event);
                            } catch (const ring::Error& error) {
                                rejected = true;
                                ASSERT_EQ(error.result(), RING_ERROR_FULL);
                            }
                            ASSERT_TRUE(rejected);
                        } else {
                            if (policy == EVENT_DROP_OLDEST) {
                                while (event_size > capacity - model_used) {
                                    model_used -= encoded_size(expected.front());
                                    expected.pop_front();
                                }
                            }
                            ASSERT_NO_THROW(buffer.push(event));
                            expected.push_back(std::move(event));
                        }
                        break;
                    }
                    case 1: {
                        const std::optional<ring::Event> actual = buffer.peek();
                        ASSERT_EQ(actual.has_value(), !expected.empty());
                        if (!expected.empty()) {
                            ASSERT_TRUE(same_event(*actual, expected.front()));
                        }
                        break;
                    }
                    case 2: {
                        const std::optional<ring::Event> actual = buffer.pop();
                        ASSERT_EQ(actual.has_value(), !expected.empty());
                        if (!expected.empty()) {
                            ASSERT_TRUE(same_event(*actual, expected.front()));
                            expected.pop_front();
                        }
                        break;
                    }
                    case 3:
                        ASSERT_NO_THROW(buffer.save(file.path()));
                        saved_events = expected;
                        break;
                    case 4:
                        ASSERT_NO_THROW(buffer = ring::EventBuffer::load(file.path()));
                        expected = saved_events;
                        break;
                    default:
                        FAIL() << "Unexpected operation";
                }

                ASSERT_TRUE(matches_state(buffer, expected, capacity, policy));
            }
        }
    }
}