#ifndef EVENT_BUFFER_H
#define EVENT_BUFFER_H

#include <stddef.h>
#include <stdint.h>
#include "int_ring.h"
#include "ring_buffer.h"

#define EVENT_SIZE 15U

typedef enum {
    EVENT_DEBUG = 0,
    EVENT_INFO,
    EVENT_WARNING,
    EVENT_ERROR
} EventSeverity;

typedef struct {
    uint64_t timestamp;
    uint16_t type;
    EventSeverity severity;
    uint32_t payload_size;
} EventHeader;

/*
                offset  size
timestamp       0       8
type            8       2
severity        10      1
payload_size    11      4
*/

typedef enum {
    EVENT_REJECT_NEW = 0,
    EVENT_DROP_OLDEST
} EventOverflowPolicy;

typedef struct {
    uint64_t events_written;
    uint64_t events_read;
    uint64_t events_dropped;
    uint64_t bytes_written;
    uint64_t bytes_read;
    size_t high_watermark;
} EventBufferStats;


typedef struct {
    RingBuffer storage;
    size_t event_count;
    EventOverflowPolicy policy;
    EventBufferStats stats;
} EventBuffer;

RingResult event_buffer_create(EventBuffer* buffer, size_t capacity, EventOverflowPolicy policy);
void event_buffer_destroy(EventBuffer* buffer);
RingResult event_buffer_validate(const EventBuffer* buffer);

RingResult event_buffer_push(
EventBuffer* buffer,
uint64_t timestamp,
uint16_t type,
EventSeverity severity,
const void* payload,
uint32_t payload_size
);

RingResult event_buffer_peek_header(
const EventBuffer* buffer,
EventHeader* header
);

RingResult event_buffer_pop(
EventBuffer* buffer,
EventHeader* header,
void* payload,
size_t payload_capacity
);

size_t event_buffer_count(const EventBuffer* buffer);

const EventBufferStats* event_buffer_stats(const EventBuffer* buffer);
RingResult event_buffer_reset_stats(EventBuffer* buffer);
#endif