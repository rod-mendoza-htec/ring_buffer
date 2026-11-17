#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include "../include/ring_buffer.h"

RingResult ring_buffer_create(RingBuffer* ring, size_t capacity){
    if(ring == NULL){
        return RING_ERROR_NULL;
    }

    ring->data = NULL;
    ring->head = 0;
    ring->tail = 0;
    ring->used = 0;
    ring->capacity = 0;

    if (capacity==0) {
        return RING_ERROR_ALLOCATION;
    }

    ring->data = malloc(capacity*sizeof(uint8_t));
    
    if(ring->data == NULL){
        return RING_ERROR_ALLOCATION;
    }
    ring->capacity = capacity;
    return RING_OK;
    
    
}
void ring_buffer_destroy(RingBuffer* ring){
    if(ring != NULL){
        free(ring->data);
        ring->data = NULL;
        ring->head = 0;
        ring->tail = 0;
        ring->used = 0;
        ring->capacity = 0;
    }
    
}
RingResult ring_buffer_validate(const RingBuffer* ring){
    if (ring == NULL || ring->data == NULL || ring->capacity == 0){
        return RING_ERROR_NULL;
    }

    if (ring->head >= ring->capacity ||
        ring->tail >= ring->capacity ||
        ring->used > ring->capacity){

            return RING_ERROR_CORRUPT;
        }
       
    return RING_OK;
}
RingResult ring_buffer_push_byte(RingBuffer* ring, uint8_t value){
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return result;
    }
    if(ring->used >= ring->capacity){
        return RING_ERROR_FULL;
    }
    uint8_t* x = ring->data + ring->tail;
    *x = value;
    ring->tail = (ring->tail + 1) % ring->capacity;
    ring->used++;
    return RING_OK;

}
RingResult ring_buffer_pop_byte(RingBuffer* ring, uint8_t* value){
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return result;
    }
    if(ring->used == 0){
        return RING_ERROR_EMPTY;
    }
    if (value == NULL){
        return RING_ERROR_NULL;
    }
    uint8_t* x = ring->data + ring->head;
    *value = *x;
    ring->head = (ring->head + 1) % ring->capacity;
    ring->used--;
    return RING_OK;
}
RingResult ring_buffer_peek_byte(const RingBuffer* ring, uint8_t* value){
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return result;
    }
    if(ring->used == 0){
        return RING_ERROR_EMPTY;
    }
    if (value == NULL){
        return RING_ERROR_NULL;
    }
    const uint8_t* x = ring->data + ring->head;
    *value = *x;
    return RING_OK;
}

size_t ring_buffer_size(const RingBuffer* ring){
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return 0;
    }
    return ring->used;
}
size_t ring_buffer_capacity(const RingBuffer* ring){
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return 0;
    }
    return ring->capacity;

}
size_t ring_buffer_free_space(const RingBuffer* ring){
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return 0;
    }
    return ring->capacity - ring->used;

}