#include "unity.h"
#include "ring_buffer.h"
#include <stddef.h>
#include <stdint.h>

static RingBuffer ring;

void setUp(void)
{
    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_create(&ring, 8));
}

void tearDown(void)
{
    ring_buffer_destroy(&ring);
}

void test_push_after_full_pop_wraps_tail_and_preserves_fifo(void)
{
    for (uint8_t value = 0; value < 8; value++) {
        TEST_ASSERT_EQUAL(RING_OK, ring_buffer_push_byte(&ring, value));
    }

    uint8_t value = 0;
    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_pop_byte(&ring, &value));
    TEST_ASSERT_EQUAL_UINT8(0, value);

    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_push_byte(&ring, 0xAA));

    const uint8_t expected[] = {1, 2, 3, 4, 5, 6, 7, 0xAA};
    uint8_t actual[sizeof expected];
    size_t bytes_read = 0;

    TEST_ASSERT_EQUAL(RING_OK,
                      ring_buffer_read(&ring, actual, sizeof actual, &bytes_read));
    TEST_ASSERT_EQUAL(sizeof expected, bytes_read);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, actual, sizeof expected);
}

void test_destroy_rejects_later_ring_api_operations(void)
{
    uint8_t value = 0x5A;
    uint8_t *saved_backing = ring.data;
    TEST_ASSERT_NOT_NULL(saved_backing);

    ring_buffer_destroy(&ring);

    TEST_ASSERT_NULL(ring.data);
    TEST_ASSERT_EQUAL(0, ring.capacity);
    TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_push_byte(&ring, value));
    TEST_ASSERT_EQUAL(RING_ERROR_NULL, ring_buffer_pop_byte(&ring, &value));
}

void test_destroy_can_be_called_twice_without_double_free(void)
{
    ring_buffer_destroy(&ring);
    TEST_ASSERT_NULL(ring.data);

    ring_buffer_destroy(&ring);
    TEST_ASSERT_NULL(ring.data);
    TEST_ASSERT_EQUAL(0, ring.capacity);
}

void test_empty_pop_does_not_expose_uninitialized_data(void)
{
    uint8_t value = 0xA5;

    TEST_ASSERT_EQUAL(RING_ERROR_EMPTY, ring_buffer_pop_byte(&ring, &value));
    TEST_ASSERT_EQUAL_UINT8(0xA5, value);
    TEST_ASSERT_EQUAL(0, ring_buffer_size(&ring));
}

void test_read_across_wraparound_uses_valid_transfer_length(void)
{
    const uint8_t initial[] = {0, 1, 2, 3, 4, 5, 6, 7};
    uint8_t discarded[7];
    size_t bytes_read = 0;

    TEST_ASSERT_EQUAL(RING_OK,
                      ring_buffer_write(&ring, initial, sizeof initial));
    TEST_ASSERT_EQUAL(RING_OK,
                      ring_buffer_read(&ring, discarded, sizeof discarded,
                                       &bytes_read));
    TEST_ASSERT_EQUAL(sizeof discarded, bytes_read);
    TEST_ASSERT_EQUAL(RING_OK, ring_buffer_push_byte(&ring, 0xAA));

    uint8_t actual[2];
    const uint8_t expected[] = {7, 0xAA};
    bytes_read = 0;
    TEST_ASSERT_EQUAL(RING_OK,
                      ring_buffer_read(&ring, actual, sizeof actual,
                                       &bytes_read));
    TEST_ASSERT_EQUAL(sizeof expected, bytes_read);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, actual, sizeof expected);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_push_after_full_pop_wraps_tail_and_preserves_fifo);
    RUN_TEST(test_destroy_rejects_later_ring_api_operations);
    RUN_TEST(test_destroy_can_be_called_twice_without_double_free);
    RUN_TEST(test_empty_pop_does_not_expose_uninitialized_data);
    RUN_TEST(test_read_across_wraparound_uses_valid_transfer_length);
    return UNITY_END();
}