#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef struct {
    uint8_t* data;
    size_t capacity;
    size_t head;
    size_t tail;
    size_t used;
} BugRing;

typedef enum {
    RING_OK = 0,
    RING_ERROR_NULL,
    RING_ERROR_EMPTY,
    RING_ERROR_FULL,
    RING_ERROR_CORRUPT,
    RING_ERROR_ALLOCATION,
    RING_ERROR_TOO_LARGE
} RingResult;


RingResult ring_buffer_create(BugRing* ring, size_t capacity){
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
void ring_buffer_destroy(BugRing* ring){
    if(ring != NULL){
        free(ring->data);
        ring->data = NULL;
        ring->head = 0;
        ring->tail = 0;
        ring->used = 0;
        ring->capacity = 0;
    }
    
}
RingResult ring_buffer_push_byte(BugRing* ring, uint8_t value){
    if(ring->used >= ring->capacity){
        return RING_ERROR_FULL;
    }
    uint8_t* x = ring->data + ring->tail;
    *x = value;
    ring->tail++;
    //BUG
    if(ring->tail > ring->capacity){
        ring->tail = 0;
    }
    ring->used++;
    return RING_OK;

}
RingResult ring_buffer_pop_byte(BugRing* ring, uint8_t* value){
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

int main(void){
    BugRing ring;
    ring_buffer_create(&ring, 8);
    
    for(uint8_t i = 0; i < 8; i++){
        ring_buffer_push_byte(&ring, i);
    }
    
    uint8_t x;
    ring_buffer_pop_byte(&ring, &x);

    ring_buffer_push_byte(&ring, 0xAA);
    ring_buffer_destroy(&ring);
    return 0;
}