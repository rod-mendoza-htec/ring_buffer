#ifndef EVENT_FILE_H
#define EVENT_FILE_H

#include <stddef.h>
#include <stdint.h>
#include "int_ring.h"
#include "ring_buffer.h"
#include "event_buffer.h"


RingResult event_buffer_save(
    const EventBuffer* buffer,
    const char* path
);

RingResult event_buffer_load(
    EventBuffer* destination,const char* path
);
#endif