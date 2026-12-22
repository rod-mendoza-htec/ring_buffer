#include "event_buffer.hpp"
#include <charconv>
#include <cstdint>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>

namespace {

template <typename Integer>
bool parse_decimal(const std::string& text, Integer& value) {
    if (text.empty()) {
        return false;
    }

    const char* const end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value, 10);
    return result.ec == std::errc{} && result.ptr == end;
}

bool is_continuation_byte(unsigned char byte) {
    return byte >= 0x80U && byte <= 0xBFU;
}

bool is_valid_utf8(const std::string& text) {
    std::size_t index = 0;
    while (index < text.size()) {
        const auto first = static_cast<unsigned char>(text[index]);
        if (first <= 0x7FU) {
            ++index;
        } else if (first >= 0xC2U && first <= 0xDFU) {
            if (index + 1 >= text.size() ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 1]))) {
                return false;
            }
            index += 2;
        } else if (first == 0xE0U) {
            if (index + 2 >= text.size()) {
                return false;
            }
            const auto second = static_cast<unsigned char>(text[index + 1]);
            const auto third = static_cast<unsigned char>(text[index + 2]);
            if (second < 0xA0U || second > 0xBFU || !is_continuation_byte(third)) {
                return false;
            }
            index += 3;
        } else if ((first >= 0xE1U && first <= 0xECU) ||
                   (first >= 0xEEU && first <= 0xEFU)) {
            if (index + 2 >= text.size() ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 1])) ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 2]))) {
                return false;
            }
            index += 3;
        } else if (first == 0xEDU) {
            if (index + 2 >= text.size()) {
                return false;
            }
            const auto second = static_cast<unsigned char>(text[index + 1]);
            const auto third = static_cast<unsigned char>(text[index + 2]);
            if (second < 0x80U || second > 0x9FU || !is_continuation_byte(third)) {
                return false;
            }
            index += 3;
        } else if (first == 0xF0U) {
            if (index + 3 >= text.size()) {
                return false;
            }
            const auto second = static_cast<unsigned char>(text[index + 1]);
            if (second < 0x90U || second > 0xBFU ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 2])) ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 3]))) {
                return false;
            }
            index += 4;
        } else if (first >= 0xF1U && first <= 0xF3U) {
            if (index + 3 >= text.size() ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 1])) ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 2])) ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 3]))) {
                return false;
            }
            index += 4;
        } else if (first == 0xF4U) {
            if (index + 3 >= text.size()) {
                return false;
            }
            const auto second = static_cast<unsigned char>(text[index + 1]);
            if (second < 0x80U || second > 0x8FU ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 2])) ||
                !is_continuation_byte(static_cast<unsigned char>(text[index + 3]))) {
                return false;
            }
            index += 4;
        } else {
            return false;
        }
    }
    return true;
}

bool parse_event_line(const std::string& line, ring::Event& event, std::string& error) {
    std::istringstream input(line);
    std::string timestamp_text;
    std::string severity_text;
    std::string type_text;
    if (!(input >> timestamp_text >> severity_text >> type_text)) {
        error = "expected '<timestamp> <severity> <type> <message>'";
        return false;
    }

    std::uint64_t timestamp = 0;
    if (!parse_decimal(timestamp_text, timestamp)) {
        error = "timestamp must be an unsigned 64-bit decimal integer";
        return false;
    }

    std::uint16_t type = 0;
    if (!parse_decimal(type_text, type)) {
        error = "type must be an unsigned 16-bit decimal integer";
        return false;
    }

    ring::Severity severity;
    if (severity_text == "debug") {
        severity = ring::Severity::Debug;
    } else if (severity_text == "info") {
        severity = ring::Severity::Info;
    } else if (severity_text == "warning") {
        severity = ring::Severity::Warning;
    } else if (severity_text == "error") {
        severity = ring::Severity::Error;
    } else {
        error = "severity must be debug, info, warning, or error";
        return false;
    }

    std::string message;
    std::getline(input, message);
    if (!message.empty() && (message.front() == ' ' || message.front() == '\t')) {
        message.erase(0, 1);
    }
    if (!is_valid_utf8(message)) {
        error = "message must be valid UTF-8";
        return false;
    }

    std::vector<std::uint8_t> payload;
    payload.reserve(message.size());
    for (char byte : message) {
        payload.push_back(static_cast<std::uint8_t>(static_cast<unsigned char>(byte)));
    }

    event = ring::Event{timestamp, type, severity, std::move(payload)};
    return true;
}

const char* severity_name(ring::Severity severity) {
    switch (severity) {
        case ring::Severity::Debug:
            return "debug";
        case ring::Severity::Info:
            return "info";
        case ring::Severity::Warning:
            return "warning";
        case ring::Severity::Error:
            return "error";
    }
    return nullptr;
}

}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "A command is required. Run 'eventrec help' for usage.\n";
        return 1;
    }

    std::string command = argv[1];

    if (command == "record") {
        if (argc != 8 || std::string(argv[2]) != "--capacity" ||
            std::string(argv[4]) != "--policy" || std::string(argv[6]) != "--output" ||
            std::string(argv[7]).empty()) {
            std::cerr << "Usage: eventrec record --capacity <bytes> --policy <reject|drop> --output <file>\n";
            return 1;
        }

        std::uint64_t capacity_value = 0;
        if (!parse_decimal(std::string(argv[3]), capacity_value) || capacity_value == 0) {
            std::cerr << "Capacity must be a positive decimal integer.\n";
            return 1;
        }
        const std::size_t capacity = static_cast<std::size_t>(capacity_value);
        if (static_cast<std::uint64_t>(capacity) != capacity_value) {
            std::cerr << "Capacity exceeds the supported size range.\n";
            return 1;
        }

        EventOverflowPolicy policy;
        if (std::string(argv[5]) == "reject") {
            policy = EVENT_REJECT_NEW;
        } else if (std::string(argv[5]) == "drop") {
            policy = EVENT_DROP_OLDEST;
        } else {
            std::cerr << "Policy must be reject or drop.\n";
            return 1;
        }

        try {
            ring::EventBuffer buffer(capacity, policy);
            std::string line;
            std::size_t line_number = 0;
            while (std::getline(std::cin, line)) {
                ++line_number;
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }

                ring::Event event{};
                std::string parse_error;
                if (!parse_event_line(line, event, parse_error)) {
                    std::cerr << "Line " << line_number << ": " << parse_error << ".\n";
                    return 1;
                }
                try {
                    buffer.push(event);
                } catch (const ring::Error& error) {
                    std::cerr << "Line " << line_number << ": could not record event: "
                              << error.what() << '\n';
                    return 1;
                }
            }
            if (std::cin.bad()) {
                std::cerr << "Failed while reading events from standard input.\n";
                return 1;
            }

            buffer.save(argv[7]);
            const std::uint64_t dropped = buffer.stats().events_dropped;
            if (dropped != 0) {
                std::cerr << "Dropped " << dropped << " oldest event(s).\n";
            }
        } catch (const ring::Error& error) {
            std::cerr << "Could not record events: " << error.what() << '\n';
            return 1;
        }

    } else if (command == "dump") {
        if (argc != 3) {
            std::cerr << "Usage: eventrec dump <file>\n";
            return 1;
        }

        try {
            ring::EventBuffer buffer = ring::EventBuffer::load(argv[2]);
            while (std::optional<ring::Event> event = buffer.pop()) {
                std::string message;
                if (!event->payload.empty()) {
                    message.assign(
                        reinterpret_cast<const char*>(event->payload.data()),
                        event->payload.size()
                    );
                }
                if (!is_valid_utf8(message) || message.find('\n') != std::string::npos) {
                    std::cerr << "Event payload cannot be represented as one UTF-8 text line.\n";
                    return 1;
                }

                const char* const severity = severity_name(event->severity);
                if (severity == nullptr) {
                    std::cerr << "File contains an invalid event severity.\n";
                    return 1;
                }

                std::cout << event->timestamp << ' '
                          << severity << ' '
                          << event->type << ' '
                          << message << '\n';
                if (!std::cout) {
                    std::cerr << "Failed while writing events to standard output.\n";
                    return 1;
                }
            }
        } catch (const ring::Error& error) {
            std::cerr << "Could not read event file '" << argv[2]
                      << "': " << error.what() << '\n';
            return 1;
        }
    } else if (command == "stats") {
        if (argc != 3) {
            std::cerr << "Usage: eventrec stats <file>\n";
            return 1;
        }

        try {
            const ring::EventBuffer buffer = ring::EventBuffer::load(argv[2]);
            const std::size_t capacity = buffer.capacity();
            const std::size_t used_bytes = buffer.used_bytes();
            const std::size_t free_bytes = capacity - used_bytes;

            const char* policy_name = nullptr;
            switch (buffer.policy()) {
                case EVENT_REJECT_NEW:
                    policy_name = "reject";
                    break;
                case EVENT_DROP_OLDEST:
                    policy_name = "drop";
                    break;
                default:
                    std::cerr << "The file contains an invalid overflow policy.\n";
                    return 1;
            }

            std::cout << "capacity: " << capacity << '\n'
                      << "event count: " << buffer.size() << '\n'
                      << "used bytes: " << used_bytes << '\n'
                      << "free bytes: " << free_bytes << '\n'
                      << "policy: " << policy_name << '\n';
        } catch (const ring::Error& error) {
            std::cerr << "Could not read event file '" << argv[2]
                      << "': " << error.what() << '\n';
            return 1;
        }
    } else if (command == "verify") {
        if (argc != 3) {
            std::cerr << "Usage: eventrec verify <file>\n";
            return 1;
        }

        try {
            const ring::EventBuffer buffer = ring::EventBuffer::load(argv[2]);
            std::cout << "Valid file.\n";
            if (!std::cout) {
                std::cerr << "Failed while writing verification result.\n";
                return 1;
            }
        } catch (const ring::Error& error) {
            std::cerr << "Invalid event file '" << argv[2]
                      << "': " << error.what() << '\n';
            return 1;
        }
    } else if ((command == "help" || command == "--help") && argc >= 2) {
        std::cout   <<   "Use:\n"
                    <<   "eventrec record --capacity <bytes> --policy <reject|drop> --output <file>\n"
                    <<   "eventrec dump <file>\n"
                    <<   "eventrec stats <file>\n"
                    <<   "eventrec verify <file>\n"
                    <<   "eventrec help\n"
                    <<   "eventrec --help\n\n"

                    <<   "Text Format:\n"
                    <<   "    <timestamp> <severity> <type> <message>\n"
                    <<   "    severity: debug, info, warning o error\n";

    } else {
        std::cerr << "Wrong Command or Argument.\n";
        return 1;
    }

    return 0;
}