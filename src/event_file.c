#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "../include/event_file.h"

static const uint16_t FILE_VERSION = 1;
#define EVENT_FILE_HEADER_SIZE 28L
#define EVENT_FILE_CHECKSUM_SIZE 4L
#define EVENT_FILE_MAX_CAPACITY (64u * 1024u * 1024u)

static RingResult read_exact(FILE *file, void *destination, size_t size) {
    if (fread(destination, sizeof(uint8_t), size, file) == size) {
        return RING_OK;
    }
    return ferror(file) ? RING_ERROR_IO : RING_ERROR_MALFORMED;
}

static RingResult verify_file_checksum(FILE *file, long *file_size_out) {
    if (fseek(file, 0, SEEK_END) != 0) {
        return RING_ERROR_IO;
    }

    long file_size = ftell(file);

    if (file_size < 0) {
        return RING_ERROR_IO;
    }
    if (file_size < EVENT_FILE_HEADER_SIZE + EVENT_FILE_CHECKSUM_SIZE) {
        return RING_ERROR_MALFORMED;
    }
    if (file_size > (long)EVENT_FILE_MAX_CAPACITY +
                        EVENT_FILE_HEADER_SIZE + EVENT_FILE_CHECKSUM_SIZE) {
        return RING_ERROR_TOO_LARGE;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        return RING_ERROR_IO;
    }

    long remaining = file_size - EVENT_FILE_CHECKSUM_SIZE;
    uint32_t hash = 2166136261u;
    uint8_t bytes[512];
    while (remaining > 0) {
        size_t chunk_size = remaining > (long)sizeof(bytes) ? sizeof(bytes) : (size_t)remaining;
        size_t bytes_read = fread(bytes, sizeof(uint8_t), chunk_size, file);
        if (bytes_read != chunk_size) {
            return ferror(file) ? RING_ERROR_IO : RING_ERROR_MALFORMED;
        }

        for (size_t i = 0; i < bytes_read; i++) {
            hash ^= bytes[i];
            hash *= 16777619u;
        }
        remaining -= (long)bytes_read;
    }

    uint8_t checksum_bytes[4];
    if (fread(checksum_bytes, sizeof(uint8_t), sizeof(checksum_bytes), file) != sizeof(checksum_bytes)) {
        return ferror(file) ? RING_ERROR_IO : RING_ERROR_MALFORMED;
    }

    uint32_t stored_checksum = 0;
    for (size_t i = 0; i < sizeof(checksum_bytes); i++) {
        stored_checksum |= (uint32_t)checksum_bytes[i] << (8 * i);
    }

    if (hash != stored_checksum) {
        return RING_ERROR_MALFORMED;
    }
    *file_size_out = file_size;
    return RING_OK;
}

RingResult event_buffer_save(const EventBuffer* buffer, const char* path){

    RingResult result = event_buffer_validate(buffer);
    
    if (result != RING_OK){
        return result;
    }

    if (path == NULL){
        return RING_ERROR_IO;
    }
    FILE *f;
    char *magic = "REBVF001";
    
    f=fopen(path,"wb");

    if (!f){
        return RING_ERROR_IO;
    }

    if (fwrite(magic,sizeof(char),8,f) != 8 ||
        fflush(f) != 0) {
        fclose(f);
        return RING_ERROR_IO;
    }

    uint8_t coded[20];
    
    coded[0] = (uint8_t)(FILE_VERSION & 0xFF);
    coded[1] = (uint8_t)((FILE_VERSION & 0xFF00) >> 8);
    
    coded[2] = buffer->policy;
    coded[3] = (uint8_t)(buffer->policy >> 8);

    for(int i=0 ; i < 8; i++){
        coded[4 + i] = (((uint64_t)ring_buffer_capacity(&buffer->storage))>>i*8) & 0xFF;
    }

    for(int i=0 ; i < 8; i++){
        coded[12 + i] = (((uint64_t)event_buffer_count(buffer))>>i*8) & 0xFF;
    }


    if (fwrite(coded,sizeof(uint8_t),20,f) != 20 ||
        fflush(f) != 0) {
        fclose(f);
        return RING_ERROR_IO;
    }

    size_t used = ring_buffer_size(&buffer->storage);

    if (used != 0){
        uint8_t * data = malloc(used);
        if(data == NULL){
            fclose(f);
            return RING_ERROR_ALLOCATION;
        }
        
        size_t read;

        result = ring_buffer_peek(&buffer->storage, data, used, &read);

        if(result != RING_OK){
            free(data);
            fclose(f);
            return result;
        }else if(read != used){
            free(data);
            fclose(f);
            return RING_ERROR_CORRUPT;
        }

        if (fwrite(data,sizeof(uint8_t),used,f) != used ||
            fflush(f) != 0) {
            fclose(f);
            free(data);
            return RING_ERROR_IO;
        }

        free(data);
    }

    if (fflush(f) != 0) {
        fclose(f);
        return RING_ERROR_IO;
    }

    FILE *reader = fopen(path, "rb");
    if (reader == NULL) {
        fclose(f);
        return RING_ERROR_IO;
    }

    uint32_t hash = 2166136261u;
    uint8_t bytes[512];
    size_t bytes_read;
    while ((bytes_read = fread(bytes, sizeof(uint8_t), sizeof(bytes), reader)) > 0) {
        for (size_t i = 0; i < bytes_read; i++) {
            hash ^= bytes[i];
            hash *= 16777619u;
        }
    }

    if (ferror(reader)) {
        fclose(reader);
        fclose(f);
        return RING_ERROR_IO;
    }
    if (fclose(reader) != 0) {
        fclose(f);
        return RING_ERROR_IO;
    }

    uint8_t checksum_bytes[4];
    for (size_t i = 0; i < sizeof(checksum_bytes); i++) {
        checksum_bytes[i] = (uint8_t)(hash >> (8 * i));
    }
    if (fwrite(checksum_bytes, sizeof(uint8_t), sizeof(checksum_bytes), f) != sizeof(checksum_bytes) ||
        fflush(f) != 0) {
        fclose(f);
        return RING_ERROR_IO;
    }

    if (fclose(f) != 0) {
        return RING_ERROR_IO;
    }
    return RING_OK;
}

RingResult event_buffer_load(EventBuffer* destination, const char* path){
    if (destination == NULL || path == NULL) {
        return RING_ERROR_NULL;
    }

    RingResult result = event_buffer_validate(destination);
    if (result != RING_OK){
        return result;
    }

    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return RING_ERROR_IO;
    }

    long file_size = 0;
    result = verify_file_checksum(f, &file_size);
    if (result != RING_OK) {
        fclose(f);
        return result;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return RING_ERROR_IO;
    }
    
    EventBuffer temp = {0};
    uint8_t file_magic[8];
    result = read_exact(f, file_magic, sizeof(file_magic));
    if (result != RING_OK) {
        goto cleanup;
    }
    if (memcmp(file_magic, "REBVF001", sizeof(file_magic)) != 0) {
        result = RING_ERROR_MALFORMED;
        goto cleanup;
    }

    uint8_t version_bytes[2];
    result = read_exact(f, version_bytes, sizeof(version_bytes));
    if (result != RING_OK) {
        goto cleanup;
    }
    uint16_t version = (uint16_t)((uint16_t)version_bytes[0] | ((uint16_t)version_bytes[1] << 8));
    if (version != FILE_VERSION) {
        result = RING_ERROR_UNSUPPORTED_VERSION;
        goto cleanup;
    }

    uint8_t policy_bytes[2];
    result = read_exact(f, policy_bytes, sizeof(policy_bytes));
    if (result != RING_OK) {
        goto cleanup;
    }
    uint16_t policy =
        policy = (uint16_t)((uint16_t)policy_bytes[0] | ((uint16_t)policy_bytes[1] << 8));
    if (policy != EVENT_REJECT_NEW && policy != EVENT_DROP_OLDEST) {
        result = RING_ERROR_MALFORMED;
        goto cleanup;
    }

    uint8_t capacity_bytes[8];
    result = read_exact(f, capacity_bytes, sizeof(capacity_bytes));
    if (result != RING_OK) {
        goto cleanup;
    }
    uint64_t file_capacity = 0;
    for (size_t i = 0; i < sizeof(capacity_bytes); i++) {
        file_capacity |= (uint64_t)capacity_bytes[i] << (8 * i);
    }
    if (file_capacity == 0) {
        result = RING_ERROR_MALFORMED;
        goto cleanup;
    }
    if (file_capacity > EVENT_FILE_MAX_CAPACITY ||
        file_capacity > (uint64_t)SIZE_MAX) {
        result = RING_ERROR_TOO_LARGE;
        goto cleanup;
    }

    uint8_t event_count_bytes[8];
    result = read_exact(f, event_count_bytes, sizeof(event_count_bytes));
    if (result != RING_OK) {
        goto cleanup;
    }
    uint64_t file_event_count = 0;
    for (size_t i = 0; i < sizeof(event_count_bytes); i++) {
        file_event_count |= (uint64_t)event_count_bytes[i] << (8 * i);
    }
    if (file_event_count > (uint64_t)SIZE_MAX) {
        result = RING_ERROR_TOO_LARGE;
        goto cleanup;
    }

    uint64_t event_data_size =
        (uint64_t)file_size - EVENT_FILE_HEADER_SIZE - EVENT_FILE_CHECKSUM_SIZE;
    if (event_data_size > file_capacity ||
        file_event_count > event_data_size / EVENT_SIZE) {
        result = RING_ERROR_MALFORMED;
        goto cleanup;
    }

    result = event_buffer_create(&temp, (size_t)file_capacity, (EventOverflowPolicy)policy);
    if (result != RING_OK) {
        goto cleanup;
    }
    size_t bytes_remaining = (size_t)event_data_size;
    size_t capacity = (size_t)file_capacity;
    uint8_t payload_chunk[512];

    for (uint64_t event_index = 0; event_index < file_event_count; event_index++) {
        uint8_t encoded_header[EVENT_SIZE];
        if (bytes_remaining < EVENT_SIZE) {
            result = RING_ERROR_MALFORMED;
            goto cleanup;
        }
        result = read_exact(f, encoded_header, sizeof(encoded_header));
        if (result != RING_OK) {
            goto cleanup;
        }
        bytes_remaining -= EVENT_SIZE;

        if (encoded_header[10] > EVENT_ERROR) {
            result = RING_ERROR_MALFORMED;
            goto cleanup;
        }
        uint32_t payload_size = 0;
        for (size_t i = 0; i < 4; i++) {
            payload_size |= (uint32_t)encoded_header[11 + i] << (8 * i);
        }
        size_t bytes_used = ring_buffer_size(&temp.storage);
        if ((size_t)payload_size > bytes_remaining ||
            bytes_used > capacity ||
            EVENT_SIZE > capacity - bytes_used ||
            (size_t)payload_size > capacity - bytes_used - EVENT_SIZE) {
            result = RING_ERROR_MALFORMED;
            goto cleanup;
        }

        result = ring_buffer_write(&temp.storage, encoded_header, sizeof(encoded_header));
        if (result != RING_OK) {
            goto cleanup;
        }

        size_t payload_remaining = payload_size;
        while (payload_remaining > 0) {
            size_t chunk_size = payload_remaining < sizeof(payload_chunk) ? payload_remaining : sizeof(payload_chunk);
            result = read_exact(f, payload_chunk, chunk_size);
            if (result != RING_OK) {
                goto cleanup;
            }
            result = ring_buffer_write(&temp.storage, payload_chunk, chunk_size);
            if (result != RING_OK) {
                goto cleanup;
            }
            payload_remaining -= chunk_size;
            bytes_remaining -= chunk_size;
        }
    }

    if (bytes_remaining != 0) {
        result = RING_ERROR_MALFORMED;
        goto cleanup;
    }

    temp.event_count = (size_t)file_event_count;
    result = event_buffer_reset_stats(&temp);
    if (result != RING_OK) {
        goto cleanup;
    }
    result = event_buffer_validate(&temp);
    if (result != RING_OK) {
        goto cleanup;
    }

    if (fclose(f) != 0) {
        f = NULL;
        result = RING_ERROR_IO;
        goto cleanup;
    }
    f = NULL;

    event_buffer_destroy(destination);
    *destination = temp;
    return RING_OK;

cleanup:
    if (f != NULL && fclose(f) != 0 && result == RING_OK) {
        result = RING_ERROR_IO;
    }
    event_buffer_destroy(&temp);
    return result;
    
}

