#include "unity.h"
#include "int_ring.h"
#include "ring_buffer.h"
#include "event_buffer.h"
#include "event_file.h"
#include <stdio.h>
#include <sys/stat.h>

EventBuffer buffer_A;
EventBuffer buffer_B;
static const size_t small_payload_capacity = 5;
static const uint8_t payload[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09};
static const uint8_t big_payload[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F};



void setUp(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&buffer_A, (EVENT_SIZE + sizeof(payload))*2, EVENT_DROP_OLDEST));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&buffer_B, (EVENT_SIZE + sizeof(payload))*2, EVENT_DROP_OLDEST));

}
void tearDown(void){
    event_buffer_destroy(&buffer_A);
    event_buffer_destroy(&buffer_B);
    remove("save_buffer");

}

static void compareBuffer(const EventBuffer* A, const EventBuffer* B){
    TEST_ASSERT_EQUAL(A->event_count, B->event_count);
    TEST_ASSERT_EQUAL(A->policy, B->policy);
    TEST_ASSERT_EQUAL(A->storage.capacity, B->storage.capacity);
    TEST_ASSERT_EQUAL(A->storage.used, B->storage.used);

    RingBuffer ring_a = A->storage;
    RingBuffer ring_b = B->storage;
    for (size_t i = 0; i < A->storage.used; i++) {
        uint8_t byte_a;
        uint8_t byte_b;
        size_t bytes_read_a;
        size_t bytes_read_b;

        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_read(&ring_a, &byte_a, 1, &bytes_read_a));
        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_read(&ring_b, &byte_b, 1, &bytes_read_b));
        TEST_ASSERT_EQUAL(1, bytes_read_a);
        TEST_ASSERT_EQUAL(1, bytes_read_b);
        TEST_ASSERT_EQUAL_UINT8(byte_a, byte_b);
    }
}

static int calculate_checksum(FILE *f, uint32_t *checksum, long *file_size){
    if (fseek(f, 0, SEEK_END) != 0){
        return 0;
    }
    *file_size = ftell(f);
    if (*file_size < 4 || fseek(f, 0, SEEK_SET) != 0){
        return 0;
    }
    uint32_t hash = 2166136261u;
    for (long i = 0; i < *file_size - 4; i++){
        int byte = fgetc(f);
        if (byte == EOF){
            return 0;
        }
        hash ^= (uint8_t)byte;
        hash *= 16777619u;
    }
    *checksum = hash;
    return 1;
}

static int write_checksum(FILE *f){
    uint32_t hash;
    long file_size;
    if (fflush(f) != 0 || !calculate_checksum(f, &hash, &file_size)){
        return 0;
    }

    uint8_t checksum[4];
    for (size_t i = 0; i < sizeof(checksum); i++){
        checksum[i] = (uint8_t)(hash >> (8 * i));
    }
    return fseek(f, file_size - 4, SEEK_SET) == 0 &&
           fwrite(checksum, 1, sizeof(checksum), f) == sizeof(checksum);
}

static int change_byte_and_update_checksum(const char* path, long offset, uint8_t value){
    FILE *f = fopen(path, "r+b");
    if (f == NULL){
        return 0;
    }
    if (fseek(f, offset, SEEK_SET) != 0 || fputc(value, f) == EOF || fflush(f) != 0){
        fclose(f);
        return 0;
    }
    if (!write_checksum(f)){
        fclose(f);
        return 0;
    }
    return fclose(f) == 0;
}

void test_empty_round_trip(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&buffer_A, &buffer_B);
}

void test_several_events_round_trip(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&buffer_A, &buffer_B);
}

void test_wrapped_physical_round_trip(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567892, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&buffer_A, &buffer_B);
} 

void test_reject_new_policy(void){
    EventBuffer local_A;
    EventBuffer local_B;

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_A, (EVENT_SIZE + sizeof(payload))*2, EVENT_REJECT_NEW));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_B, (EVENT_SIZE + sizeof(payload))*2, EVENT_REJECT_NEW));
    
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_A, 1234567890, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_A, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));

    TEST_ASSERT_EQUAL(RING_ERROR_FULL, event_buffer_push(&local_A, 1234567892, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&local_A, "save_buffer"));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_load(&local_B, "save_buffer"));
    compareBuffer(&local_A, &local_B);

    event_buffer_destroy(&local_A);
    event_buffer_destroy(&local_B);
}

void test_drop_oldest_policy(void){
    EventBuffer local_A;
    EventBuffer local_B;

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_A, (EVENT_SIZE + sizeof(payload))*2, EVENT_DROP_OLDEST));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&local_B, (EVENT_SIZE + sizeof(payload))*2, EVENT_DROP_OLDEST));
    
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_A, 1234567890, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_A, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&local_A, 1234567892, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&local_A, "save_buffer"));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_load(&local_B, "save_buffer"));
    compareBuffer(&local_A, &local_B);
    
    event_buffer_destroy(&local_A);
    event_buffer_destroy(&local_B);
}

void test_wrong_magic(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567892, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 0, 'M'));

    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));
}

void test_unsupported_version(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567892, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 8, 2));

    TEST_ASSERT_EQUAL(RING_ERROR_UNSUPPORTED_VERSION, event_buffer_load(&buffer_B, "save_buffer"));
}

void test_truncated_metadata(void){
    FILE *f = fopen("save_buffer", "wb");
    uint8_t partial_header[27] = {0};

    TEST_ASSERT_EQUAL(sizeof(partial_header), fwrite(partial_header, 1, sizeof(partial_header), f));
    TEST_ASSERT_EQUAL(0, fclose(f));

    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));
}

void test_truncated_header(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    FILE *source = fopen("save_buffer", "rb");

    uint8_t partial_header[35];
    size_t bytes_read = fread(partial_header, 1, sizeof(partial_header), source);
    TEST_ASSERT_EQUAL(0, fclose(source));
    TEST_ASSERT_EQUAL(sizeof(partial_header), bytes_read);

    FILE *truncated = fopen("save_buffer_truncated", "w+b");

    uint8_t checksum_placeholder[4] = {0};
    size_t bytes_written = fwrite(partial_header, 1, sizeof(partial_header), truncated);
    size_t placeholder_written = fwrite(checksum_placeholder, 1, sizeof(checksum_placeholder), truncated);
    int checksum_ok = write_checksum(truncated);

    TEST_ASSERT_EQUAL(sizeof(partial_header), bytes_written);
    TEST_ASSERT_EQUAL(sizeof(checksum_placeholder), placeholder_written);
    TEST_ASSERT_TRUE(checksum_ok);
    TEST_ASSERT_EQUAL(0, fclose(truncated));

    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer_truncated"));
    TEST_ASSERT_EQUAL(0, remove("save_buffer_truncated"));
}

void test_truncated_payload(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    FILE *source = fopen("save_buffer", "rb");

    uint8_t partial_payload[28+15+5];
    size_t bytes_read = fread(partial_payload, 1, sizeof(partial_payload), source);
    TEST_ASSERT_EQUAL(0, fclose(source));
    TEST_ASSERT_EQUAL(sizeof(partial_payload), bytes_read);

    FILE *truncated = fopen("save_buffer_truncated", "w+b");

    uint8_t checksum_placeholder[4] = {0};
    size_t bytes_written = fwrite(partial_payload, 1, sizeof(partial_payload), truncated);
    size_t placeholder_written = fwrite(checksum_placeholder, 1, sizeof(checksum_placeholder), truncated);
    int checksum_ok = write_checksum(truncated);

    TEST_ASSERT_EQUAL(sizeof(partial_payload), bytes_written);
    TEST_ASSERT_EQUAL(sizeof(checksum_placeholder), placeholder_written);
    TEST_ASSERT_TRUE(checksum_ok);
    TEST_ASSERT_EQUAL(0, fclose(truncated));
    
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer_truncated"));
    TEST_ASSERT_EQUAL(0, remove("save_buffer_truncated"));
}

void test_invalid_severity(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 38, 0xFF));

    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));
}

void test_invalid_payload_size(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 39, 0xFF));

    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));

}

void test_capacity_beyond_limiit(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 16, 0x01));

    TEST_ASSERT_EQUAL(RING_ERROR_TOO_LARGE, event_buffer_load(&buffer_B, "save_buffer"));


}

void test_event_count_inconsistent(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    
    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 21, 0x01));

    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));

}

void test_bad_checksum(void){
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    

    FILE *f = fopen("save_buffer", "r+b");
    int old = fgetc(f);
    rewind(f);
    if (fputc(old ^ 1, f) == EOF || fflush(f) != 0){
        fclose(f);
    }
    
    TEST_ASSERT_EQUAL(0, fclose(f));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));

}



void test_trailing_garbage(void){

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    FILE *source = fopen("save_buffer", "rb");

    uint8_t prefix[28+15];
    size_t bytes_read = fread(prefix, 1, sizeof(prefix), source);
    TEST_ASSERT_EQUAL(0, fclose(source));
    TEST_ASSERT_EQUAL(sizeof(prefix), bytes_read);

    FILE *truncated = fopen("save_buffer_truncated", "w+b");

    uint8_t checksum_placeholder[4] = {0};
    uint8_t garbage = 0xFF;

    size_t bytes_written = fwrite(prefix, 1, sizeof(prefix), truncated);
    size_t garbage_written = fwrite(&garbage, 1, sizeof(garbage), truncated);
    size_t placeholder_written = fwrite(checksum_placeholder, 1, sizeof(checksum_placeholder), truncated);
    int checksum_ok = write_checksum(truncated);

    TEST_ASSERT_EQUAL(sizeof(prefix), bytes_written);
    TEST_ASSERT_EQUAL(sizeof(garbage), garbage_written);

    TEST_ASSERT_EQUAL(sizeof(checksum_placeholder), placeholder_written);
    TEST_ASSERT_TRUE(checksum_ok);
    TEST_ASSERT_EQUAL(0, fclose(truncated));

    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer_truncated"));
    TEST_ASSERT_EQUAL(0, remove("save_buffer_truncated"));
}

void test_missing_file(void){
    remove("save_buffer");

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, 0));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567891, 42, EVENT_INFO, payload, sizeof(payload)));


    TEST_ASSERT_EQUAL(RING_ERROR_IO, event_buffer_load(&buffer_B, "save_buffer"));
    
    TEST_ASSERT_NOT_EQUAL(buffer_A.storage.used, buffer_B.storage.used); 
}

void test_unwritable_file(void){
  
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));

    chmod("save_buffer", 0444);

    TEST_ASSERT_EQUAL(RING_ERROR_IO, event_buffer_save(&buffer_A, "save_buffer"));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_load(&buffer_B, "save_buffer"));
    
    compareBuffer(&buffer_A, &buffer_B);
}

void test_destination_unchanged(void){
    EventBuffer expected;
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_create(&expected, buffer_B.storage.capacity, buffer_B.policy));


    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_A, 1234567891, 42, EVENT_INFO, payload, 0));

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&buffer_B, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_push(&expected, 1234567890, 42, EVENT_INFO, payload, sizeof(payload)));


    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 0, 'M'));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&expected, &buffer_B);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 8, 2));
    TEST_ASSERT_EQUAL(RING_ERROR_UNSUPPORTED_VERSION, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&expected, &buffer_B);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 38, 0xFF));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&expected, &buffer_B);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 39, 0xFF));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&expected, &buffer_B);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 16, 0x01));
    TEST_ASSERT_EQUAL(RING_ERROR_TOO_LARGE, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&expected, &buffer_B);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    TEST_ASSERT_TRUE(change_byte_and_update_checksum("save_buffer", 21, 0x01));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&expected, &buffer_B);

    remove("save_buffer");
    TEST_ASSERT_EQUAL(RING_ERROR_IO, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&expected, &buffer_B);

    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    FILE *f = fopen("save_buffer", "r+b");
    int old = fgetc(f);
    rewind(f);
    if (fputc(old ^ 1, f) == EOF || fflush(f) != 0){
        fclose(f);
    }
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer"));
    compareBuffer(&expected, &buffer_B);


    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    FILE *source = fopen("save_buffer", "rb");
    uint8_t partial_payload[28+15+5];
    size_t bytes_read = fread(partial_payload, 1, sizeof(partial_payload), source);
    TEST_ASSERT_EQUAL(0, fclose(source));
    TEST_ASSERT_EQUAL(sizeof(partial_payload), bytes_read);
    FILE *truncated = fopen("save_buffer_truncated", "w+b");
    uint8_t checksum_placeholder[4] = {0};
    size_t bytes_written = fwrite(partial_payload, 1, sizeof(partial_payload), truncated);
    size_t placeholder_written = fwrite(checksum_placeholder, 1, sizeof(checksum_placeholder), truncated);
    int checksum_ok = write_checksum(truncated);
    TEST_ASSERT_EQUAL(sizeof(partial_payload), bytes_written);
    TEST_ASSERT_EQUAL(sizeof(checksum_placeholder), placeholder_written);
    TEST_ASSERT_TRUE(checksum_ok);
    TEST_ASSERT_EQUAL(0, fclose(truncated));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer_truncated"));
    TEST_ASSERT_EQUAL(0, remove("save_buffer_truncated"));
    compareBuffer(&expected, &buffer_B);
    
    TEST_ASSERT_EQUAL(RING_OK, event_buffer_save(&buffer_A, "save_buffer"));
    source = fopen("save_buffer", "rb");
    uint8_t prefix[28+15];
    bytes_read = fread(prefix, 1, sizeof(prefix), source);
    TEST_ASSERT_EQUAL(0, fclose(source));
    TEST_ASSERT_EQUAL(sizeof(prefix), bytes_read);
    truncated = fopen("save_buffer_truncated", "w+b");
    uint8_t garbage = 0xFF;
    bytes_written = fwrite(prefix, 1, sizeof(prefix), truncated);
    size_t garbage_written = fwrite(&garbage, 1, sizeof(garbage), truncated);
    placeholder_written = fwrite(checksum_placeholder, 1, sizeof(checksum_placeholder), truncated);
    checksum_ok = write_checksum(truncated);
    TEST_ASSERT_EQUAL(sizeof(prefix), bytes_written);
    TEST_ASSERT_EQUAL(sizeof(garbage), garbage_written);
    TEST_ASSERT_EQUAL(sizeof(checksum_placeholder), placeholder_written);
    TEST_ASSERT_TRUE(checksum_ok);
    TEST_ASSERT_EQUAL(0, fclose(truncated));
    TEST_ASSERT_EQUAL(RING_ERROR_MALFORMED, event_buffer_load(&buffer_B, "save_buffer_truncated"));
    TEST_ASSERT_EQUAL(0, remove("save_buffer_truncated"));
    compareBuffer(&expected, &buffer_B);

    event_buffer_destroy(&expected);
}


int main(void){
    UNITY_BEGIN();
    RUN_TEST(test_empty_round_trip);
    RUN_TEST(test_several_events_round_trip);
    RUN_TEST(test_wrapped_physical_round_trip);
    RUN_TEST(test_reject_new_policy);
    RUN_TEST(test_drop_oldest_policy);
    RUN_TEST(test_wrong_magic);
    RUN_TEST(test_unsupported_version);

    RUN_TEST(test_truncated_metadata);
    RUN_TEST(test_truncated_header);
    RUN_TEST(test_truncated_payload);
    RUN_TEST(test_invalid_severity);
    RUN_TEST(test_invalid_payload_size);
    RUN_TEST(test_capacity_beyond_limiit);
    RUN_TEST(test_event_count_inconsistent);
    RUN_TEST(test_bad_checksum);
    RUN_TEST(test_trailing_garbage);
    RUN_TEST(test_missing_file);
    RUN_TEST(test_unwritable_file);
    RUN_TEST(test_destination_unchanged);

    return UNITY_END();
}

