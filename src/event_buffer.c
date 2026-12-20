#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "../include/event_buffer.h"

static uint64_t saturating_add_u64(uint64_t value, uint64_t increment) {
    if (increment > UINT64_MAX - value) {
        return UINT64_MAX;
    }
    return value + increment;
}

RingResult event_buffer_create(EventBuffer* buffer, size_t capacity, EventOverflowPolicy policy){
    if(buffer==NULL){
        return RING_ERROR_NULL;
    }

    if(policy != EVENT_REJECT_NEW && policy != EVENT_DROP_OLDEST){
        return RING_ERROR_MALFORMED;
    }
    buffer->policy = policy;
    buffer->event_count = 0;
    buffer->stats.events_written = 0;
    buffer->stats.events_read = 0;
    buffer->stats.events_dropped = 0;
    buffer->stats.bytes_written = 0;
    buffer->stats.bytes_read = 0;
    buffer->stats.high_watermark = 0;

    return ring_buffer_create(&buffer->storage, capacity);
}
void event_buffer_destroy(EventBuffer* buffer){
    if(buffer!=NULL){
        buffer->event_count = 0;
        buffer->stats.events_written = 0;
        buffer->stats.events_read = 0;
        buffer->stats.events_dropped = 0;
        buffer->stats.bytes_written = 0;
        buffer->stats.bytes_read = 0;
        buffer->stats.high_watermark = 0;
        buffer->policy = EVENT_REJECT_NEW;
        ring_buffer_destroy(&buffer->storage);
    }
}

RingResult event_buffer_validate(const EventBuffer* buffer){
    if(buffer==NULL){
        return RING_ERROR_NULL;
    }
    RingResult result = ring_buffer_validate(&buffer->storage);
    if (result != RING_OK){
        return result;
    }
    if((buffer->event_count == 0) != (ring_buffer_size(&buffer->storage) == 0)){
        return RING_ERROR_CORRUPT;
    }
    if(buffer->policy != EVENT_REJECT_NEW && buffer->policy != EVENT_DROP_OLDEST){
        return RING_ERROR_MALFORMED;
    }
    if(buffer->stats.high_watermark > ring_buffer_capacity(&buffer->storage) || buffer->stats.high_watermark < ring_buffer_size(&buffer->storage)){
        return RING_ERROR_CORRUPT;
    }
    return RING_OK;
}

RingResult event_buffer_push(
EventBuffer* buffer,
uint64_t timestamp,
uint16_t type,
EventSeverity severity,
const void* payload,
uint32_t payload_size
){
    RingResult result = event_buffer_validate(buffer);
    
    if (result != RING_OK){
        return result;
    }
    if(payload == NULL && payload_size != 0){
        return RING_ERROR_NULL;
    }
    if ((int)severity<EVENT_DEBUG || severity>EVENT_ERROR){
        return RING_ERROR_MALFORMED;
    }

    size_t capacity = ring_buffer_capacity(&buffer->storage);
    if(capacity < EVENT_SIZE || (size_t)payload_size > capacity - EVENT_SIZE){
        return RING_ERROR_TOO_LARGE;
    }

    size_t event_size = (size_t)EVENT_SIZE + (size_t)payload_size;

    uint8_t* coded;

    if(event_size > ring_buffer_free_space(&buffer->storage)){
        if(buffer->policy == EVENT_REJECT_NEW){
            return RING_ERROR_FULL;
        }else{
            size_t bytes_to_drop = 0;
            size_t events_to_drop = 0;
            EventBuffer scan = *buffer;

            while (event_size > ring_buffer_free_space(&scan.storage)) {
                EventHeader oldest;
                result = event_buffer_peek_header(&scan, &oldest);
                if (result != RING_OK) {
                    return result;
                }

                size_t record_size = (size_t)EVENT_SIZE + oldest.payload_size;
                result = ring_buffer_discard(&scan.storage, record_size);
                if (result != RING_OK) {
                    return result;
                }

                scan.event_count--;
                bytes_to_drop += record_size;
                events_to_drop++;
            }

            coded = malloc(event_size);
            if(coded == NULL){
                return RING_ERROR_ALLOCATION;
            }
            
            result = ring_buffer_discard(&buffer->storage, bytes_to_drop);
            if (result != RING_OK) {
                    free(coded);
                    return result;
                }
            
            buffer->event_count-=events_to_drop;
            buffer->stats.events_dropped = saturating_add_u64(buffer->stats.events_dropped, (uint64_t)events_to_drop);

            
        }
    }else{
        coded = malloc(event_size);
        if(coded == NULL){
            return RING_ERROR_ALLOCATION;
        }
    }


    
    

    for(size_t i = 0; i < 8; i++){
            coded[i] = timestamp & 0xFF;
            timestamp >>= 8;
    }
    for(size_t i = 0; i < 2; i++){
        coded[8 + i] = (uint8_t)(type >> (8 * i));
    }
    coded[10] = (uint8_t)severity;
    for(size_t i = 0; i < 4; i++){
        coded[11 + i] = (uint8_t)(payload_size >> (8 * i));
    }
    if (payload_size > 0){
        memcpy(coded + EVENT_SIZE, payload, payload_size);
    }   

    result = ring_buffer_write(&buffer->storage, coded, event_size);

    free(coded);

    if(result != RING_OK){
        return result;
    }
    
    buffer->event_count++;
    buffer->stats.events_written = saturating_add_u64(buffer->stats.events_written, 1);
    buffer->stats.bytes_written = saturating_add_u64(buffer->stats.bytes_written, (uint64_t)event_size);


    size_t used = ring_buffer_size(&buffer->storage);
    if (used > buffer->stats.high_watermark) {
        buffer->stats.high_watermark = used;
    }

    
    return RING_OK;
}
RingResult event_buffer_peek_header( const EventBuffer* buffer, EventHeader* header){
    RingResult result = event_buffer_validate(buffer);
    if (result != RING_OK){
        return result;
    }
    if(header == NULL){
        return RING_ERROR_NULL;
    }
    if(ring_buffer_size(&buffer->storage) == 0){
        return RING_ERROR_EMPTY;
    }
    if(ring_buffer_size(&buffer->storage) < EVENT_SIZE){
        return RING_ERROR_MALFORMED;
    }

    size_t bytes;
    uint8_t data[EVENT_SIZE];

    
    result = ring_buffer_peek(&buffer->storage, data, EVENT_SIZE, &bytes);

    if (result != RING_OK){
        return result;
    }
    if(bytes != EVENT_SIZE){
        return RING_ERROR_MALFORMED;
    }

    uint64_t timestamp = 0;
    uint16_t type = 0;
    EventSeverity severity = EVENT_INFO;
    uint32_t payload_size = 0;

    for(size_t i = 0; i < 8; i++){
        timestamp |= ((uint64_t)data[i]) << (8 * i);
    }

    for(size_t i = 0; i < 2; i++){
        type = (uint16_t)(type | (((uint16_t)(uint8_t)data[8 + i]) << (8 * i)));
    }
    severity = (EventSeverity)data[10];

    for(size_t i = 0; i < 4; i++){
        payload_size |= ((uint32_t)data[11 + i]) << (8 * i);
    }

    if ((int)severity<EVENT_DEBUG || severity>EVENT_ERROR){
        return RING_ERROR_MALFORMED;
    }
   
    size_t stored_size = ring_buffer_size(&buffer->storage);

    if (payload_size > stored_size - EVENT_SIZE) {
        return RING_ERROR_MALFORMED;
    }

    header->timestamp = timestamp;
    header->type = type;
    header->severity = severity;    
    header->payload_size = payload_size;


    return RING_OK;
}

RingResult event_buffer_pop(EventBuffer* buffer, EventHeader* header, void* payload, size_t payload_capacity){

    RingResult result = event_buffer_validate(buffer);
    if (result != RING_OK){
        return result;
    }
    if(header == NULL){
        return RING_ERROR_NULL;
    }
    if(ring_buffer_size(&buffer->storage) == 0){
        return RING_ERROR_EMPTY;
    }
    if(ring_buffer_size(&buffer->storage) < EVENT_SIZE){
        return RING_ERROR_MALFORMED;
    }

    result = event_buffer_peek_header(buffer, header);

    if (result != RING_OK){
        return result;
    }

    if(payload_capacity < header->payload_size){
        return RING_ERROR_OUTPUT_TOO_SMALL;
    }
    if(payload == NULL && header->payload_size > 0){
        return RING_ERROR_NULL;
    }

    size_t bytes;
    size_t total_size = (size_t)EVENT_SIZE + (size_t)header->payload_size;
    uint8_t *data = malloc(total_size);

    if(data == NULL){
        return RING_ERROR_ALLOCATION;
    }

    result = ring_buffer_read(&buffer->storage, data, total_size, &bytes);

    if (result != RING_OK){
        free(data);
        return result;
    }
    if(bytes != total_size){
        free(data);
        return RING_ERROR_CORRUPT;
    }
   
    for(size_t i = 0; i < header->payload_size; i++){
        ((uint8_t*)payload)[i] = data[EVENT_SIZE + i];
    }

    buffer->event_count--;

    buffer->stats.events_read = saturating_add_u64(buffer->stats.events_read, 1);
    buffer->stats.bytes_read = saturating_add_u64(buffer->stats.bytes_read, (uint64_t)total_size);

    free(data);
    return RING_OK;

}

size_t event_buffer_count(const EventBuffer* buffer){
    if (buffer == NULL) {
        return 0;
    }
    return buffer->event_count;
}


const EventBufferStats* event_buffer_stats(const EventBuffer* buffer){
    return &buffer->stats;
}
RingResult event_buffer_reset_stats(EventBuffer* buffer){  
    buffer->stats.events_written = 0;
    buffer->stats.events_read = 0;
    buffer->stats.events_dropped = 0;
    buffer->stats.bytes_written = 0;
    buffer->stats.bytes_read = 0;
    buffer->stats.high_watermark = ring_buffer_size(&buffer->storage);  
    return RING_OK;
}