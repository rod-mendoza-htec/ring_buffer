#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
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

RingResult ring_buffer_write(RingBuffer* ring, const void* source, size_t count){
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return result;
    }
    if (count == 0){
        return RING_OK;
    }
    if (source == NULL){
        return RING_ERROR_NULL;
    }
    if(count > ring_buffer_free_space(ring)){
        return RING_ERROR_FULL;
    }
    const uint8_t* src = source;
    uint8_t* x = ring->data + ring->tail;
    size_t s = ring->capacity - ring->tail;

    if (s >= count){
        memcpy(x, src, count);
    }else{
        memcpy(x, src, s);
        memcpy(ring->data, src+s, count-s);
    }
    ring->used = ring->used + count;
    ring->tail = (ring->tail + count) % ring->capacity;

    return RING_OK;
}
RingResult ring_buffer_read(RingBuffer* ring, void* destination, size_t requested, size_t* bytes_read){
    if (bytes_read == NULL) return RING_ERROR_NULL;
    *bytes_read = 0;
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return result;
    }
    if (destination == NULL && requested > 0){
        return RING_ERROR_NULL;
    }
    if (requested == 0 || ring->used == 0){
        return RING_OK;
    }

    uint8_t* dst = destination;
    size_t read = (requested < ring->used) ? requested : ring->used;
    size_t s = ring->capacity - ring->head;

    if(s >= read){
        memcpy(dst, ring->data + ring->head, read);
    }else{
        memcpy(dst, ring->data + ring->head, s);
        memcpy(dst + s, ring->data, read - s);
    }
    ring->head = (ring->head + read) % ring->capacity;
    ring->used = ring->used - read;
    *bytes_read = read;

    return RING_OK;
}
RingResult ring_buffer_peek(const RingBuffer* ring, void* destination, size_t requested, size_t* bytes_read){
    if (bytes_read == NULL) return RING_ERROR_NULL;
    *bytes_read = 0;
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return result;
    }
    if (destination == NULL && requested > 0){
        return RING_ERROR_NULL;
    }
    if (requested == 0 || ring->used == 0){
        return RING_OK;
    }

    uint8_t* dst = destination;
    size_t read = (requested < ring->used) ? requested : ring->used;
    size_t s = ring->capacity - ring->head;

    if(s >= read){
        memcpy(dst, ring->data + ring->head, read);
    }else{
        memcpy(dst, ring->data + ring->head, s);
        memcpy(dst + s, ring->data, read - s);
    }
    *bytes_read = read;

    return RING_OK;
}

RingResult ring_buffer_discard(RingBuffer* ring, size_t count){
    RingResult result = ring_buffer_validate(ring);
    if (result != RING_OK){
        return result;
    }
    if (ring->used < count){
        return RING_ERROR_EMPTY;
    }
    
    ring->head = (ring->head + count) % ring->capacity;
    ring->used = ring->used - count;

    return RING_OK;

}
void ring_buffer_clear(RingBuffer* ring){
    if(ring != NULL){
        ring->head = 0;
        ring->tail = 0;
        ring->used = 0;
    }
}