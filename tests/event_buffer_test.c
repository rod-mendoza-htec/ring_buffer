#include "unity.h"
#include "int_ring.h"
#include "ring_buffer.h"
#include "event_buffer.h"
#include <stdio.h>

EventBuffer buffer;
EventBuffer buffer_drop;
static const uint32_t small_payload_capacity = 5;
static const uint8_t payload[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09};
static const uint8_t big_payload[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F};



void setUp(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&buffer, 2*(EVENT_SIZE + small_payload_capacity), EVENT_REJECT_NEW));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&buffer_drop, 2*(EVENT_SIZE + small_payload_capacity), EVENT_DROP_OLDEST));

}
void tearDown(void){
    event_buffer_destroy(&buffer);
    event_buffer_destroy(&buffer_drop);

}


void test_zero_length_payload(void){
    EventHeader header;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_validate(&buffer));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, NULL, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_peek_header(&buffer, &header));
    TEST_ASSERT_EQUAL(1234567890, header.timestamp);
    TEST_ASSERT_EQUAL(42, header.type);
    TEST_ASSERT_EQUAL(EVENT_INFO, header.severity);
    TEST_ASSERT_EQUAL(0, header.payload_size);
    
}

void test_payload_zero_bytes(void){
    uint8_t local_payload[] = {0x00, 0x00, 0x00, 0x00, 0x00};
    uint8_t payload_out[small_payload_capacity];
    EventHeader header;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_validate(&buffer));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, local_payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer, &header, payload_out, small_payload_capacity));
    TEST_ASSERT_EQUAL(1234567890, header.timestamp);
    TEST_ASSERT_EQUAL(42, header.type);
    TEST_ASSERT_EQUAL(EVENT_INFO, header.severity);
    TEST_ASSERT_EQUAL(5, header.payload_size);        
    for(size_t i = 0; i < small_payload_capacity; i++){
        TEST_ASSERT_EQUAL(local_payload[i], payload_out[i]);
    }
}

void test_header_contiguous(void){
    uint8_t payload_out[small_payload_capacity];
    EventHeader header;
    EventHeader header_out;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_validate(&buffer));
    TEST_ASSERT_EQUAL(0, buffer.storage.head);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer, &header, payload_out, 0));
    TEST_ASSERT_EQUAL(EVENT_SIZE, buffer.storage.head);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567891, 42, EVENT_INFO, payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_peek_header(&buffer, &header_out));
    TEST_ASSERT_EQUAL(1234567891, header_out.timestamp);
    TEST_ASSERT_EQUAL(42, header_out.type);
    TEST_ASSERT_EQUAL(EVENT_INFO, header_out.severity);
    TEST_ASSERT_EQUAL(small_payload_capacity, header_out.payload_size);
    TEST_ASSERT_TRUE(buffer.storage.head + EVENT_SIZE <= buffer.storage.capacity);
}

void test_header_split(void){
    uint8_t payload_out[small_payload_capacity];
    EventHeader header;
    EventHeader header_out;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_validate(&buffer));
    TEST_ASSERT_EQUAL(0, buffer.storage.head);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer, &header, payload_out, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567891, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer, &header, payload_out, 0));

    TEST_ASSERT_EQUAL(buffer.storage.head, buffer.storage.tail);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567892, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_TRUE(buffer.storage.head > buffer.storage.tail);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_peek_header(&buffer, &header_out));
    TEST_ASSERT_EQUAL(1234567892, header_out.timestamp);
    TEST_ASSERT_EQUAL(42, header_out.type);
    TEST_ASSERT_EQUAL(EVENT_INFO, header_out.severity);
    TEST_ASSERT_EQUAL(0, header_out.payload_size);

}

void test_payload_split(void){
    uint8_t payload_out[sizeof(payload)];
    EventHeader header;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_validate(&buffer));
    TEST_ASSERT_EQUAL(0, buffer.storage.head);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, payload, sizeof(payload) / 2));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer, &header, payload_out, sizeof(payload_out) / 2));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));

    TEST_ASSERT_TRUE(buffer.storage.head + EVENT_SIZE < buffer.storage.capacity);
    TEST_ASSERT_TRUE(buffer.storage.head + EVENT_SIZE + sizeof(payload) > buffer.storage.capacity);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer, &header, payload_out, sizeof(payload_out)));

    for(size_t i = 0; i < sizeof(payload); i++){
        TEST_ASSERT_EQUAL(payload[i], payload_out[i]);
    }

}

void test_header_payload_wrap_around(void){
    EventBuffer local_buffer;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_buffer, 25, EVENT_REJECT_NEW));

    uint8_t payload_out[sizeof(payload)];
    EventHeader header;
    EventHeader header_out;

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(local_buffer.storage.head, 15);
    TEST_ASSERT_EQUAL(local_buffer.storage.tail, 5);
    TEST_ASSERT_TRUE(local_buffer.storage.head + EVENT_SIZE > local_buffer.storage.capacity);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, 0));
    TEST_ASSERT_EQUAL(local_buffer.storage.head, local_buffer.storage.tail);
    
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 1234567890, 42, EVENT_INFO, payload, 7));
    TEST_ASSERT_EQUAL(local_buffer.storage.head, 5);
    TEST_ASSERT_EQUAL(local_buffer.storage.tail, 2);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_peek_header(&local_buffer, &header_out));
    TEST_ASSERT_EQUAL(7, header_out.payload_size);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, 7));
    for (size_t i = 0; i < 7; i++){
        TEST_ASSERT_EQUAL(payload[i], payload_out[i]);
    }

    event_buffer_destroy(&local_buffer);
}

void test_exact_capacity_event(void){
    EventBuffer local_buffer;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_buffer, 25, EVENT_REJECT_NEW));

    uint8_t payload_out[sizeof(payload)];
    EventHeader header_out;

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));
    TEST_ASSERT_EQUAL(local_buffer.storage.head, local_buffer.storage.tail);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_peek_header(&local_buffer, &header_out));
    TEST_ASSERT_EQUAL(local_buffer.storage.capacity, ring_buffer_size(&local_buffer.storage)); 
    TEST_ASSERT_EQUAL(local_buffer.storage.capacity, header_out.payload_size + EVENT_SIZE);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header_out, payload_out, sizeof(payload_out)));
    TEST_ASSERT_EQUAL(10, header_out.payload_size);  
    for (size_t i = 0; i < sizeof(payload); i++){
        TEST_ASSERT_EQUAL(payload[i], payload_out[i]);
    }
    
    event_buffer_destroy(&local_buffer);
}

void test_byte_too_large(void){
    EventBuffer local_buffer;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_buffer, 20, EVENT_REJECT_NEW));

    TEST_ASSERT_EQUAL(RING_ERROR_TOO_LARGE, event_buffer_push(&local_buffer, 1234567890, 42, EVENT_INFO, payload, 6));
    TEST_ASSERT_EQUAL(0, local_buffer.storage.head);
    TEST_ASSERT_EQUAL(0, local_buffer.storage.tail);
    TEST_ASSERT_EQUAL(0, event_buffer_count(&local_buffer));
    TEST_ASSERT_EQUAL(0, ring_buffer_size(&local_buffer.storage));

    event_buffer_destroy(&local_buffer);

}

void test_insufficient_free_space(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_validate(&buffer));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));

    size_t event_count = event_buffer_count(&buffer);
    size_t size = ring_buffer_size(&buffer.storage);

    TEST_ASSERT_EQUAL(RING_ERROR_FULL, event_buffer_push(&buffer, 1234567891, 43, EVENT_WARNING, payload, sizeof(payload)));

    TEST_ASSERT_TRUE(ring_buffer_free_space(&buffer.storage) < EVENT_SIZE + sizeof(payload));

    TEST_ASSERT_EQUAL(event_count, event_buffer_count(&buffer));
    TEST_ASSERT_EQUAL(size, ring_buffer_size(&buffer.storage));
}


void test_output_buffer_too_small(void){

    uint8_t payload_out[sizeof(payload) / 2];
    EventHeader header;

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));
    size_t event_count = event_buffer_count(&buffer);
    size_t size = ring_buffer_size(&buffer.storage);
    TEST_ASSERT_EQUAL(RING_ERROR_OUTPUT_TOO_SMALL, event_buffer_pop(&buffer, &header, payload_out, sizeof(payload_out)));

    TEST_ASSERT_EQUAL(event_count, event_buffer_count(&buffer));
    TEST_ASSERT_EQUAL(size, ring_buffer_size(&buffer.storage));

    TEST_ASSERT_EQUAL(10, header.payload_size);


}

void test_multiple_type_severity(void){
    EventBuffer local_buffer;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_buffer, 6*(EVENT_SIZE + small_payload_capacity), EVENT_REJECT_NEW));

    uint8_t payload_out[small_payload_capacity];
    EventHeader header;

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 0, 0x1, EVENT_DEBUG, payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 1, 0x1, EVENT_INFO, payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 2, 0x1, EVENT_WARNING, payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 3, 0x1, EVENT_ERROR, payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 4, 0xAA, EVENT_ERROR, payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 5, 0xFF, EVENT_ERROR, payload, small_payload_capacity));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, small_payload_capacity));

    TEST_ASSERT_EQUAL(EVENT_DEBUG, header.severity);
    TEST_ASSERT_EQUAL(0x1, header.type);
    TEST_ASSERT_EQUAL(0, header.timestamp);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, small_payload_capacity));
    TEST_ASSERT_EQUAL(EVENT_INFO, header.severity);
    TEST_ASSERT_EQUAL(0x1, header.type);
    TEST_ASSERT_EQUAL(1, header.timestamp);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, small_payload_capacity));
    TEST_ASSERT_EQUAL(EVENT_WARNING, header.severity);
    TEST_ASSERT_EQUAL(0x1, header.type);
    TEST_ASSERT_EQUAL(2, header.timestamp);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, small_payload_capacity));
    TEST_ASSERT_EQUAL(EVENT_ERROR, header.severity);
    TEST_ASSERT_EQUAL(0x1, header.type);
    TEST_ASSERT_EQUAL(3, header.timestamp);
    
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, small_payload_capacity));
    TEST_ASSERT_EQUAL(EVENT_ERROR, header.severity);
    TEST_ASSERT_EQUAL(0xAA, header.type);
    TEST_ASSERT_EQUAL(4, header.timestamp);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, small_payload_capacity));
    TEST_ASSERT_EQUAL(EVENT_ERROR, header.severity);
    TEST_ASSERT_EQUAL(0xFF, header.type);
    TEST_ASSERT_EQUAL(5, header.timestamp);
  

    event_buffer_destroy(&local_buffer);
}


static RingResult inject_raw_event(EventBuffer* event_buffer, const uint8_t* bytes, size_t size){
    RingResult result = ring_buffer_write(&event_buffer->storage, bytes, size);
    if (result != RING_OK) {
        return result;
    }

    if (size > 0) {
        event_buffer->event_count++;
    }
    event_buffer->stats.high_watermark = ring_buffer_size(&event_buffer->storage);
    return RING_OK;
}

void test_malformed_truncated_header(void){
    EventBuffer local_buffer1;
    EventBuffer local_buffer2;
    uint8_t data[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x0F};
    EventHeader header;

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_buffer1, 20, EVENT_REJECT_NEW));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_buffer2, 20, EVENT_REJECT_NEW));

    TEST_ASSERT_EQUAL(RING_OK, inject_raw_event(&local_buffer1, data, 15));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_peek_header(&local_buffer1, &header));
    TEST_ASSERT_EQUAL(1, local_buffer1.event_count);
    TEST_ASSERT_EQUAL(15, ring_buffer_size(&local_buffer1.storage));
    
    
    TEST_ASSERT_EQUAL(RING_OK, inject_raw_event(&local_buffer2, data, 14));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_peek_header(&local_buffer2, &header));
    TEST_ASSERT_EQUAL(1, local_buffer2.event_count);
    TEST_ASSERT_EQUAL(14, ring_buffer_size(&local_buffer2.storage));

    event_buffer_destroy(&local_buffer1);
    event_buffer_destroy(&local_buffer2);

}

//TEST DAY 7

void test_reject_new_enough_space(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_validate(&buffer));
    TEST_ASSERT_EQUAL(0, buffer.storage.head);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567891, 42, EVENT_INFO, payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_ERROR_FULL, event_buffer_push(&buffer, 1234567892, 42, EVENT_INFO, payload, small_payload_capacity));
    
    TEST_ASSERT_EQUAL(2, buffer.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer.stats.events_dropped);
    TEST_ASSERT_EQUAL((EVENT_SIZE + small_payload_capacity)*2, buffer.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer.stats.bytes_read);
    TEST_ASSERT_EQUAL(40, buffer.stats.high_watermark);
}

void test_reject_new_one_byte(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer, 1234567890, 42, EVENT_INFO, payload, small_payload_capacity));

    TEST_ASSERT_EQUAL(20, ring_buffer_free_space(&buffer.storage));

    size_t used_before = ring_buffer_size(&buffer.storage);
    size_t count_before = event_buffer_count(&buffer);

    TEST_ASSERT_EQUAL(RING_ERROR_FULL, event_buffer_push(&buffer, 1234567891, 42, EVENT_INFO, payload, small_payload_capacity + 1));

    TEST_ASSERT_EQUAL(used_before, ring_buffer_size(&buffer.storage));
    TEST_ASSERT_EQUAL(count_before, event_buffer_count(&buffer));
    TEST_ASSERT_EQUAL(1, buffer.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer.stats.events_dropped);
    TEST_ASSERT_EQUAL(EVENT_SIZE + small_payload_capacity, buffer.stats.bytes_written);
    TEST_ASSERT_EQUAL(EVENT_SIZE + small_payload_capacity, buffer.stats.high_watermark);
}

void test_drop_oldest_one_event(void){    
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_validate(&buffer_drop));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, small_payload_capacity));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567891, 42, EVENT_INFO, payload, small_payload_capacity-1));
    TEST_ASSERT_EQUAL(1, ring_buffer_free_space(&buffer_drop.storage));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567892, 42, EVENT_INFO, payload, small_payload_capacity));

    TEST_ASSERT_EQUAL(3, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL((EVENT_SIZE + small_payload_capacity)*3 - 1, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(39, buffer_drop.stats.high_watermark);
}

void test_drop_oldest_several_events(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_validate(&buffer_drop));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567891, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567892, 42, EVENT_INFO, big_payload, 20));

    TEST_ASSERT_EQUAL(3, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(2, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(EVENT_SIZE*3 + 20, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(35, buffer_drop.stats.high_watermark);

}

void test_FIFO_ordering(void){
    EventHeader header;
    uint8_t payload_out[sizeof(payload)];
    

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(0, buffer_drop.storage.head);
    TEST_ASSERT_EQUAL(EVENT_SIZE, buffer_drop.storage.tail);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, 0));

    TEST_ASSERT_EQUAL(1234567890, header.timestamp);

    
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567891, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(EVENT_SIZE, buffer_drop.storage.head);
    TEST_ASSERT_EQUAL(EVENT_SIZE*2, buffer_drop.storage.tail);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, 0));

    TEST_ASSERT_EQUAL(1234567891, header.timestamp);


    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567892, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(EVENT_SIZE*2, buffer_drop.storage.head);
    TEST_ASSERT_EQUAL(EVENT_SIZE*3 - ring_buffer_capacity(&buffer_drop.storage), buffer_drop.storage.tail);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, 0));

    TEST_ASSERT_EQUAL(1234567892, header.timestamp);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567893, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(EVENT_SIZE*3 - ring_buffer_capacity(&buffer_drop.storage), buffer_drop.storage.head);
    TEST_ASSERT_EQUAL(EVENT_SIZE*4 - ring_buffer_capacity(&buffer_drop.storage), buffer_drop.storage.tail);
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, 0));

    TEST_ASSERT_EQUAL(1234567893, header.timestamp);


}

void test_oversized_event(void){
    TEST_ASSERT_EQUAL(RING_ERROR_TOO_LARGE, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, big_payload, sizeof(big_payload)));

    TEST_ASSERT_EQUAL(RING_ERROR_TOO_LARGE, event_buffer_push(&buffer, 1234567891, 42, EVENT_INFO, big_payload, sizeof(big_payload)));
    
    TEST_ASSERT_EQUAL(ring_buffer_capacity(&buffer_drop.storage), ring_buffer_free_space(&buffer_drop.storage));
    
    TEST_ASSERT_EQUAL(ring_buffer_capacity(&buffer.storage), ring_buffer_free_space(&buffer.storage));

    
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.high_watermark);

    TEST_ASSERT_EQUAL(0, buffer.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer.stats.events_dropped);
    TEST_ASSERT_EQUAL(0, buffer.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer.stats.bytes_read);
    TEST_ASSERT_EQUAL(0, buffer.stats.high_watermark);

}

void test_statistics(void){
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.high_watermark);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567891, 42, EVENT_INFO, payload, 0));
    
    TEST_ASSERT_EQUAL(2, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 2, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 2, buffer_drop.stats.high_watermark);

    EventHeader header;
    uint8_t payload_out[sizeof(payload)];
    
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, 0));
    
    TEST_ASSERT_EQUAL(2, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 2, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(EVENT_SIZE, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 2, buffer_drop.stats.high_watermark);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));
    
    TEST_ASSERT_EQUAL(4, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 4 + sizeof(payload), buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(EVENT_SIZE, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(ring_buffer_capacity(&buffer_drop.storage), buffer_drop.stats.high_watermark);
  

    TEST_ASSERT_EQUAL(RING_ERROR_TOO_LARGE, event_buffer_push(&buffer_drop, 1234567892, 42, EVENT_INFO, big_payload, sizeof(big_payload)));
    
    TEST_ASSERT_EQUAL(4, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 4 + sizeof(payload), buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(EVENT_SIZE, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(ring_buffer_capacity(&buffer_drop.storage), buffer_drop.stats.high_watermark);
  
}

void test_high_watermark(void){
    EventBuffer local_buffer;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_buffer, 6*(EVENT_SIZE + small_payload_capacity), EVENT_DROP_OLDEST));

    uint8_t payload_out[small_payload_capacity];
    EventHeader header;

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 1234567891, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_buffer, 1234567892, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(ring_buffer_size(&local_buffer.storage), local_buffer.stats.high_watermark);
    size_t watermark = local_buffer.stats.high_watermark;

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&local_buffer, &header, payload_out, 0));

    TEST_ASSERT_NOT_EQUAL(ring_buffer_size(&local_buffer.storage), local_buffer.stats.high_watermark);
    TEST_ASSERT_EQUAL(watermark, local_buffer.stats.high_watermark);

    event_buffer_destroy(&local_buffer);    
}

void test_statistics_reset_empty(){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567891, 42, EVENT_INFO, payload, 0));
    EventHeader header;
    uint8_t payload_out[sizeof(payload)];
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));
    TEST_ASSERT_EQUAL(RING_ERROR_TOO_LARGE, event_buffer_push(&buffer_drop, 1234567892, 42, EVENT_INFO, big_payload, sizeof(big_payload)));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, sizeof(payload)));

    TEST_ASSERT_EQUAL(0, ring_buffer_size(&buffer_drop.storage));

    TEST_ASSERT_EQUAL(4, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(3, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 4 + sizeof(payload), buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 3 + sizeof(payload), buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(ring_buffer_capacity(&buffer_drop.storage), buffer_drop.stats.high_watermark);
  
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_reset_stats(&buffer_drop));

    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(ring_buffer_size(&buffer_drop.storage), buffer_drop.stats.high_watermark);
  
}

void test_statistics_reset_non_empty(){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567891, 42, EVENT_INFO, payload, 0));
    EventHeader header;
    uint8_t payload_out[sizeof(payload)];
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));
    TEST_ASSERT_EQUAL(RING_ERROR_TOO_LARGE, event_buffer_push(&buffer_drop, 1234567892, 42, EVENT_INFO, big_payload, sizeof(big_payload)));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_pop(&buffer_drop, &header, payload_out, 0));

    TEST_ASSERT_NOT_EQUAL(0, ring_buffer_size(&buffer_drop.storage));

    TEST_ASSERT_EQUAL(4, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(2, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 4 + sizeof(payload), buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(EVENT_SIZE * 2 , buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(ring_buffer_capacity(&buffer_drop.storage), buffer_drop.stats.high_watermark);
  
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_reset_stats(&buffer_drop));

    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(ring_buffer_size(&buffer_drop.storage), buffer_drop.stats.high_watermark);
}

void test_oldest_malformed(void){
    uint8_t data[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x0F};

    TEST_ASSERT_EQUAL(RING_OK, inject_raw_event(&buffer_drop, data, 15));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));

    size_t event_count = buffer_drop.event_count;
    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(15, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(ring_buffer_size(&buffer_drop.storage), buffer_drop.stats.high_watermark);

    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_push(&buffer_drop, 1234567890, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(1, buffer_drop.stats.events_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_read);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.events_dropped);
    TEST_ASSERT_EQUAL(15, buffer_drop.stats.bytes_written);
    TEST_ASSERT_EQUAL(0, buffer_drop.stats.bytes_read);
    TEST_ASSERT_EQUAL(ring_buffer_size(&buffer_drop.storage), buffer_drop.stats.high_watermark);
    TEST_ASSERT_EQUAL(event_count, buffer_drop.event_count);
}

void test_invalid_policy(void){
    EventBuffer local_buffer1;
    EventBuffer local_buffer2;
    EventBuffer local_buffer3;
    EventBuffer local_buffer4;


    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_create(&local_buffer1, 20, (EventOverflowPolicy)(0xFF)));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_buffer2, 20, (EventOverflowPolicy)(0x00)));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_buffer3, 20, (EventOverflowPolicy)(0x01)));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_create(&local_buffer4, 20, (EventOverflowPolicy)(0x02)));

    event_buffer_destroy(&local_buffer2);
    event_buffer_destroy(&local_buffer3);
}

int main(void){
    UNITY_BEGIN();
    RUN_TEST(test_zero_length_payload);
    RUN_TEST(test_payload_zero_bytes);
    RUN_TEST(test_header_contiguous);
    RUN_TEST(test_header_split);
    RUN_TEST(test_payload_split);
    RUN_TEST(test_header_payload_wrap_around);
    RUN_TEST(test_exact_capacity_event);
    RUN_TEST(test_byte_too_large);
    RUN_TEST(test_insufficient_free_space);
    RUN_TEST(test_output_buffer_too_small);
    RUN_TEST(test_multiple_type_severity);
    RUN_TEST(test_malformed_truncated_header);

    RUN_TEST(test_reject_new_enough_space);
    RUN_TEST(test_reject_new_one_byte);
    RUN_TEST(test_drop_oldest_one_event);
    RUN_TEST(test_drop_oldest_several_events);
    RUN_TEST(test_FIFO_ordering);
    RUN_TEST(test_oversized_event);
    RUN_TEST(test_statistics);
    RUN_TEST(test_high_watermark);
    RUN_TEST(test_statistics_reset_empty);
    RUN_TEST(test_statistics_reset_non_empty);
    RUN_TEST(test_oldest_malformed);
    RUN_TEST(test_invalid_policy);

    return UNITY_END();
}

