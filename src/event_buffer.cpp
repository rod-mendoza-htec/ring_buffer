#include "../include/event_buffer.hpp"
#include <utility>

namespace ring {

    Error::Error(RingResult result, const std::string& message)
        : std::runtime_error(message),
        result_(result) {}

    RingResult Error::result() const noexcept {
        return result_;
    }

    EventBuffer::EventBuffer(std::size_t capacity, EventOverflowPolicy policy){
        buffer_ = ::EventBuffer{};
        RingResult result = event_buffer_create(&buffer_, capacity, policy);

        if (result != RING_OK) {
            throw Error(result, "event_buffer_create failed");
        }
    }
    EventBuffer::~EventBuffer() {  
        event_buffer_destroy(&buffer_); 
    }

    EventBuffer::EventBuffer(EventBuffer&& other) noexcept
        : buffer_(other.buffer_) {
        other.buffer_ = ::EventBuffer{};
    }
    EventBuffer& EventBuffer::operator=(EventBuffer&& other) noexcept {
        if (this != &other) {
            event_buffer_destroy(&buffer_);
            buffer_ = other.buffer_;
            other.buffer_ = ::EventBuffer{};
        }
        return *this;
    }

    void EventBuffer::push(const Event& event){
        EventSeverity severity;
        switch(event.severity){
            case(Severity::Debug):
                severity = EVENT_DEBUG;
                break;
            case(Severity::Info):
                severity = EVENT_INFO;
                break;
            case(Severity::Warning):
                severity = EVENT_WARNING;
                break;
            case(Severity::Error):
                severity = EVENT_ERROR;
                break;
            default: 
                throw Error(RING_ERROR_MALFORMED, "Invalid Severity");
        }
        if (event.payload.size() > UINT32_MAX) {
            throw Error(RING_ERROR_TOO_LARGE, "Payload too large");
        }

        const void* payload = event.payload.empty() ? nullptr : event.payload.data();
        RingResult result = event_buffer_push(&buffer_, event.timestamp, event.type, severity, payload, static_cast<uint32_t>(event.payload.size()));

        if (result != RING_OK){
            throw Error(result, "event_buffer_push failed");
        }
    }
    std::optional<Event> EventBuffer::pop(){

        EventHeader header;
        RingResult result = event_buffer_peek_header(&buffer_, &header);
        if (result == RING_ERROR_EMPTY){
            return std::nullopt;
        }
        if (result != RING_OK) {
            throw Error(result, "event_buffer_peek_header failed");
        }
        
        std::vector<std::uint8_t> payload(header.payload_size);

        result = event_buffer_pop(
            &buffer_,
            &header,
            payload.empty() ? nullptr : payload.data(),
            payload.size()
        );
        
        if (result != RING_OK){
            throw Error(result, "event_buffer_pop failed");
        }
        
        Severity severity;
        switch(header.severity){
            case(EVENT_DEBUG):
                severity = Severity::Debug;
                break;
            case(EVENT_INFO):
                severity = Severity::Info;
                break;
            case(EVENT_WARNING):
                severity = Severity::Warning;
                break;
            case(EVENT_ERROR):
                severity = Severity::Error;
                break;
            default: 
                throw Error(RING_ERROR_MALFORMED, "Invalid Severity");
        }

        return Event{
            header.timestamp,
            header.type,
            severity,
            std::move(payload)
        };

    }
    std::optional<Event> EventBuffer::peek() const{
        EventHeader header;
        RingResult result = event_buffer_peek_header(&buffer_, &header);
        if (result == RING_ERROR_EMPTY){
            return std::nullopt;
        }
        if (result != RING_OK) {
            throw Error(result, "event_buffer_peek_header failed");
        }
        
        std::vector<std::uint8_t> payload(EVENT_SIZE + header.payload_size);

        size_t read;
        result = ring_buffer_peek(
            &buffer_.storage,
            payload.empty() ? nullptr : payload.data(),
            EVENT_SIZE + header.payload_size,
            &read
        );
        if (result == RING_ERROR_EMPTY){
            return std::nullopt;
        }
        if (result != RING_OK){
            throw Error(result, "ring_buffer_peek failed");
        }
        if (read != EVENT_SIZE + header.payload_size){
            throw Error(RING_ERROR_CORRUPT, "ring_buffer_peek failed");

        }
        
        Severity severity;
        switch(header.severity){
            case(EVENT_DEBUG):
                severity = Severity::Debug;
                break;
            case(EVENT_INFO):
                severity = Severity::Info;
                break;
            case(EVENT_WARNING):
                severity = Severity::Warning;
                break;
            case(EVENT_ERROR):
                severity = Severity::Error;
                break;
            default: 
                throw Error(RING_ERROR_MALFORMED, "Invalid Severity");
        }

        payload.erase(payload.begin(), payload.begin() + EVENT_SIZE);
        return Event{
            header.timestamp,
            header.type,
            severity,
            std::move(payload)
        };

    }

    std::size_t EventBuffer::size() const noexcept{
        return event_buffer_count(&buffer_);
    }
    std::size_t EventBuffer::capacity() const noexcept{
        return ring_buffer_capacity(&buffer_.storage);
    }
    std::size_t EventBuffer::used_bytes() const noexcept{
        return ring_buffer_size(&buffer_.storage);
    }
    EventOverflowPolicy EventBuffer::policy() const noexcept{
        return buffer_.policy;
    }
    bool EventBuffer::empty() const noexcept{
        return buffer_.storage.used == 0;
    }

    EventBufferStats EventBuffer::stats() const noexcept{
        return *event_buffer_stats(&buffer_);
    }

    void EventBuffer::save(const std::filesystem::path& path) const{

        std::string path_str = path.string(); 
        const char* c_path = path_str.c_str(); 

        RingResult result = event_buffer_save(&buffer_, c_path);
        if (result != RING_OK){
            throw Error(result, "save failed");
        }

    }
    EventBuffer EventBuffer::load(const std::filesystem::path& path){
        std::string path_str = path.string(); 
        const char* c_path = path_str.c_str(); 


        EventBuffer event(1, EVENT_REJECT_NEW);
        
        RingResult result = event_buffer_load(&event.buffer_, c_path);
        if (result != RING_OK){
            throw Error(result, "load failed");
        }
        return event;
    }

}