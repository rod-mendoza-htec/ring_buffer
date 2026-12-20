#ifndef RING_EVENT_BUFFER_HPP
#define RING_EVENT_BUFFER_HPP

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" {
#include "event_buffer.h"
#include "event_file.h"
#include "int_ring.h"
}

namespace ring {

enum class Severity : std::uint16_t {
    Debug,
    Info,
    Warning,
    Error
};

struct Event {
    std::uint64_t timestamp;
    std::uint16_t type;
    Severity severity;
    std::vector<std::uint8_t> payload;
};

class Error : public std::runtime_error {
public:
    Error(RingResult result, const std::string& message);

    RingResult result() const noexcept;

private:
    RingResult result_;
};

class EventBuffer {
public:
    EventBuffer(std::size_t capacity, EventOverflowPolicy policy);
    ~EventBuffer();

    EventBuffer(const EventBuffer&) = delete;
    EventBuffer& operator=(const EventBuffer&) = delete;

    EventBuffer(EventBuffer&& other) noexcept;
    EventBuffer& operator=(EventBuffer&& other) noexcept;

    void push(const Event& event);
    std::optional<Event> pop();
    std::optional<Event> peek() const;

    std::size_t size() const noexcept;
    std::size_t capacity() const noexcept;
    std::size_t used_bytes() const noexcept;
    EventOverflowPolicy policy() const noexcept;
    bool empty() const noexcept;

    EventBufferStats stats() const noexcept;

    void save(const std::filesystem::path& path) const;
    static EventBuffer load(const std::filesystem::path& path);

private:
    ::EventBuffer buffer_;
};

}

#endif