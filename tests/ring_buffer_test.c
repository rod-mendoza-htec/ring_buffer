#include "unity.h"
#include "int_ring.h"
#include "ring_buffer.h"
#include <stdio.h>

RingBuffer ring;
size_t capacities[] = {1, 2, 7, 8, 257};

void setUp(void){
    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&ring, 8));

}
void tearDown(void){
    ring_buffer_destroy(&ring);
}


void test_create_and_destroy(void){
    for (int i = 0; i <= 4; i++){
        RingBuffer test;

        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&test, capacities[i]));
        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_validate(&test));
        TEST_ASSERT_EQUAL(0,test.head);
        TEST_ASSERT_EQUAL(0,test.tail);
        TEST_ASSERT_EQUAL(0,test.used);
        TEST_ASSERT_EQUAL(0,ring_buffer_size(&test));
        TEST_ASSERT_EQUAL(capacities[i],ring_buffer_capacity(&test));
        TEST_ASSERT_EQUAL(capacities[i],ring_buffer_free_space(&test));

        ring_buffer_destroy(&test);
        TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_validate(&test));
        TEST_ASSERT_EQUAL(0,test.head);
        TEST_ASSERT_EQUAL(0,test.tail);
        TEST_ASSERT_EQUAL(0,test.used);
        TEST_ASSERT_EQUAL(0,ring_buffer_size(&test));
        TEST_ASSERT_EQUAL(0,ring_buffer_capacity(&test));
        TEST_ASSERT_EQUAL(0,ring_buffer_free_space(&test));
    }
}

void test_byte_values(void){
    for (int i = 0; i <= 4; i++){
        RingBuffer test;
        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&test, capacities[i]));
        unsigned in = 0;
        unsigned out = 0;
        uint8_t pop;

        while(in <= 0xFF){
            while(in <= 0xFF && ring_buffer_push_byte(&test, (uint8_t)in) == RING_OK){
                in++;
            }

            while(ring_buffer_peek_byte(&test, &pop) == RING_OK){
                TEST_ASSERT_EQUAL(RING_OK,ring_buffer_pop_byte(&test, &pop));
                TEST_ASSERT_EQUAL(out, pop);
                out++;

            }
        }
        TEST_ASSERT_EQUAL(256, out);
        ring_buffer_destroy(&test);
    } 
}

void test_full_empty(void){
    for (int j = 0; j <= 4; j++){
        RingBuffer test;
        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&test, capacities[j]));
        uint8_t x = 0xAA;

        for(size_t i = 0; i < capacities[j]; i++){
            TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&test, x));
        }
        
        TEST_ASSERT_EQUAL(RING_ERROR_FULL,ring_buffer_push_byte(&test, x));
        TEST_ASSERT_EQUAL(capacities[j],ring_buffer_size(&test));
        TEST_ASSERT_EQUAL(0,ring_buffer_free_space(&test));
        
        for(size_t i = 0; i < capacities[j]; i++){
            TEST_ASSERT_EQUAL(RING_OK,ring_buffer_pop_byte(&test, &x));
        }

        TEST_ASSERT_EQUAL(RING_ERROR_EMPTY,ring_buffer_pop_byte(&test, &x));
        TEST_ASSERT_EQUAL(0,ring_buffer_size(&test));
        TEST_ASSERT_EQUAL(capacities[j],ring_buffer_free_space(&test));

        ring_buffer_destroy(&test);
    }
}

void test_wrap_around(void){
    for (int j = 1; j <= 4; j++){
        RingBuffer test;
        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&test, capacities[j]));
        uint8_t x = 0xAA;
        size_t cont_head = 0;
        size_t cont_tail = 0;


        for(size_t i = 0; i < capacities[j]*2; i++){
            TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&test, x));
            cont_tail = (cont_tail+1)%capacities[j];
            TEST_ASSERT_EQUAL(cont_tail, test.tail);
            
            TEST_ASSERT_EQUAL(RING_OK,ring_buffer_pop_byte(&test, &x));
            cont_head = (cont_head+1)%capacities[j];
            TEST_ASSERT_EQUAL(cont_head, test.head);
            
        }
        ring_buffer_destroy(&test);
    }
}

void test_repeated_destruction(void){
    for (int i = 1; i <= 4; i++){
        RingBuffer test;
        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&test, capacities[i]));

        ring_buffer_destroy(&test);

        TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_validate(&test));

        ring_buffer_destroy(&test);

        TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_validate(&test));
        TEST_ASSERT_EQUAL(0, ring_buffer_size(&test));
        TEST_ASSERT_EQUAL(0, ring_buffer_capacity(&test));
        TEST_ASSERT_EQUAL(0, ring_buffer_free_space(&test));
        TEST_ASSERT_EQUAL(0, test.head);
        TEST_ASSERT_EQUAL(0, test.tail);
    }
}

void test_operations_before_creation(void){
    RingBuffer test = {0};
    uint8_t x = 0xAA;
    
    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_validate(&test));
    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_push_byte(&test, x));
    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_pop_byte(&test, &x));
    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_peek_byte(&test, &x));

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&test, 8));
    ring_buffer_destroy(&test);
}

void test_operations_after_destruction(void){
    RingBuffer test = {0};
    uint8_t x = 0xAA;

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&test, 8));

    ring_buffer_destroy(&test);

    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_validate(&test));
    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_push_byte(&test, x));
    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_pop_byte(&test, &x));
    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_peek_byte(&test, &x));
}

void test_zero_capacity(void){
    RingBuffer test;

    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_create(&test, 0));

    ring_buffer_destroy(&test);

    TEST_ASSERT_NULL(test.data);
}

void test_null_arguments(void){
    RingBuffer test;
    uint8_t x = 0xAA;

    TEST_ASSERT_NOT_EQUAL(RING_OK, ring_buffer_create(NULL, 8));

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&test, 8));

    TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_validate(NULL));
    TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_push_byte(NULL, x));
    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_push_byte(&test, x));

    TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_pop_byte(NULL, &x));
    TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_pop_byte(&test, NULL));

    TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_peek_byte(NULL, &x));
    TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_peek_byte(&test, NULL));

    ring_buffer_destroy(&test);
}

void test_query_result(void){
    RingBuffer test;
    uint8_t x = 0xAA;

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&test, 8));

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_validate(&test));

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_push_byte(&test, x));

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_peek_byte(&test, &x));

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_pop_byte(&test, &x));

    ring_buffer_destroy(&test);
}



//DAY 4 TESTS
void test_operation_fits(void){
    uint8_t x = 0xAA;
    uint8_t data[] = {0xBB, 0xCC, 0xDD, 0xEE};
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 4));
    TEST_ASSERT_EQUAL(7, ring_buffer_size(&ring));
    TEST_ASSERT_EQUAL(1, ring_buffer_free_space(&ring));

}

void test_operation_exactly_fits(void){
    uint8_t x = 0xAA;
    uint8_t data[] = {0xBB, 0xCC, 0xDD, 0xEE};
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 4));
    TEST_ASSERT_EQUAL(8, ring_buffer_size(&ring));
    TEST_ASSERT_EQUAL(0, ring_buffer_free_space(&ring));
}

void test_operation_split(void){
    uint8_t x = 0xAA;
    uint8_t data[] = {0xBB, 0xCC, 0xDD, 0xEE};
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_pop_byte(&ring, &x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_pop_byte(&ring, &x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_pop_byte(&ring, &x));


    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_push_byte(&ring, x));

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 4));
    TEST_ASSERT_EQUAL(7, ring_buffer_size(&ring));
    TEST_ASSERT_EQUAL(1, ring_buffer_free_space(&ring));
}

void test_head_tail_full(void){
    uint8_t data[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x11, 0x22};

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 8));

    TEST_ASSERT_EQUAL(8, ring_buffer_size(&ring));
    TEST_ASSERT_EQUAL(0, ring_buffer_free_space(&ring));
    TEST_ASSERT_EQUAL(RING_ERROR_FULL,ring_buffer_write(&ring, &data, 1));
    TEST_ASSERT_EQUAL(ring.head, ring.tail);

}

void test_head_tail_empty(void){
    uint8_t data[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x11, 0x22};
    size_t bytes_read = 0;

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 8));
    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_read(&ring, &data, 8, &bytes_read));

    TEST_ASSERT_EQUAL(0, ring_buffer_size(&ring));
    TEST_ASSERT_EQUAL(8, ring_buffer_free_space(&ring));
    TEST_ASSERT_EQUAL(RING_OK ,ring_buffer_read(&ring, &data, 1, &bytes_read));
    TEST_ASSERT_EQUAL(0, bytes_read);
    TEST_ASSERT_EQUAL(ring.head, ring.tail);
}

void test_zero_bytes(void){
    uint8_t data[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x11, 0x22};
    size_t bytes_read = 0;

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 8));
    TEST_ASSERT_EQUAL(RING_OK ,ring_buffer_read(&ring, &data, 0, &bytes_read));
    TEST_ASSERT_EQUAL(8, ring_buffer_size(&ring));
    TEST_ASSERT_EQUAL(0, bytes_read);
}

void test_byte_too_large(void){
    uint8_t data[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x11, 0x22};

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 3));
    TEST_ASSERT_EQUAL(3, ring_buffer_size(&ring));

    size_t head = ring.head;
    size_t tail = ring.tail;

    TEST_ASSERT_EQUAL(RING_ERROR_FULL, ring_buffer_write(&ring, &data, 6));
    TEST_ASSERT_EQUAL(3, ring_buffer_size(&ring));
    TEST_ASSERT_EQUAL(head, ring.head);
    TEST_ASSERT_EQUAL(tail, ring.tail);
}

void test_request_more_bytes(void){
    uint8_t data[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x11, 0x22};
    size_t bytes_read = 0;

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 3));
    TEST_ASSERT_EQUAL(3, ring_buffer_size(&ring));

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_read(&ring, &data, 6, &bytes_read));
    TEST_ASSERT_EQUAL(3, bytes_read);
}

void test_peek_no_change(void){
    uint8_t data[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x11, 0x22};
    size_t bytes_read = 0;

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 3));
    TEST_ASSERT_EQUAL(3, ring_buffer_size(&ring));

    size_t head = ring.head;
    size_t tail = ring.tail;
    size_t size = ring_buffer_size(&ring);

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_peek(&ring, &data, 3, &bytes_read));
    TEST_ASSERT_EQUAL(head, ring.head);
    TEST_ASSERT_EQUAL(tail, ring.tail);
    TEST_ASSERT_EQUAL(size, ring_buffer_size(&ring));
    TEST_ASSERT_EQUAL(ring_buffer_size(&ring), bytes_read);
}

void test_discard_failure(void){
    uint8_t data[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x11, 0x22};

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 3));
    TEST_ASSERT_EQUAL(3, ring_buffer_size(&ring));

    size_t head = ring.head;
    size_t tail = ring.tail;
    size_t size = ring_buffer_size(&ring);

    TEST_ASSERT_EQUAL(RING_ERROR_EMPTY, ring_buffer_discard(&ring, 4));
    TEST_ASSERT_EQUAL(head, ring.head);
    TEST_ASSERT_EQUAL(tail, ring.tail);
    TEST_ASSERT_EQUAL(size, ring_buffer_size(&ring));
}

void test_binary_input(void){ 
    uint8_t data[] = { 0xAA, 0x00, 0xBB};
    uint8_t dst[3] = {0};
    size_t bytes_read = 0;

    TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 3));

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_read(&ring, &dst, 3, &bytes_read));
    TEST_ASSERT_EQUAL(3, bytes_read);
    TEST_ASSERT_EQUAL(0xAA, dst[0]);
    TEST_ASSERT_EQUAL(0x00, dst[1]);
    TEST_ASSERT_EQUAL(0xBB, dst[2]);
}

void test_alternating_read_write(void){
    uint8_t data[] = {0xAA, 0xBB};
    uint8_t dst[2] = {0};
    size_t bytes_read = 0;

    for(uint16_t i = 0; i < 2000; i++){
        TEST_ASSERT_EQUAL(RING_OK,ring_buffer_write(&ring, &data, 2));
        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_read(&ring, &dst, 2, &bytes_read));
        TEST_ASSERT_EQUAL(2, bytes_read);
        TEST_ASSERT_EQUAL(0xAA, dst[0]);
        TEST_ASSERT_EQUAL(0xBB, dst[1]);
    }

}

int main(void){
    UNITY_BEGIN();
    RUN_TEST(test_create_and_destroy);
    RUN_TEST(test_byte_values);
    RUN_TEST(test_full_empty);
    RUN_TEST(test_wrap_around);
    RUN_TEST(test_repeated_destruction);
    RUN_TEST(test_operations_before_creation);
    RUN_TEST(test_operations_after_destruction);
    RUN_TEST(test_zero_capacity);
    RUN_TEST(test_null_arguments);
    RUN_TEST(test_query_result);
    //Day 4 tests
    RUN_TEST(test_operation_fits);
    RUN_TEST(test_operation_exactly_fits);
    RUN_TEST(test_operation_split);
    RUN_TEST(test_head_tail_full);
    RUN_TEST(test_head_tail_empty);
    RUN_TEST(test_zero_bytes);
    RUN_TEST(test_byte_too_large);
    RUN_TEST(test_request_more_bytes);
    RUN_TEST(test_peek_no_change);
    RUN_TEST(test_discard_failure);
    RUN_TEST(test_binary_input);
    RUN_TEST(test_alternating_read_write);
    return UNITY_END();
}

