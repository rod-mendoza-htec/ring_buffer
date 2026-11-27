# Day 6 — Variable-Sized Event Records
Build an event recorder on top of the byte ring. Each event contains a fixed-size header followed by a variable-size binary payload. Headers and payloads may wrap around the physical end of the buffer.

## Compilation
```bash
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug -DRING_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
```

## Tests
```bash
ctest --test-dir build-sanitize --output-on-failure
```
## EventBuffer
- `RingBuffer storage`: Buffer that contains events header and payload.
- `size_t event_count`: Amount of events stored in the buffer.

## EventHeader

- `uint64_t timestamp`
- `uint16_t type`
- `EventSeverity severity`
- `uint32_t payload_size`

## Header Encoding
The header size is set to 15 bytes. All fields are encoded using little-endian.

| Field | Offset (Bytes) | Size (Bytes) |
| :--- | :---: | ---: |
| `timestamp` | 0 | 8 |
| `type` | 8 | 2 |
| `severity` | 10 | 1 |
| `payload_size` | 11 | 4 |

## Severity

- EVENT_DEBUG
- EVENT_INFO
- EVENT_WARNING
- EVENT_ERROR

## Index
- `head`: index of the oldest element in the buffer. This is the element removed when a pop occurs.
- `tail`: index where a new element (push) will be stored.

## Invariants

- `used <= ring->capacity`; there won't be more elements stored than its capacity.
- `head < ring->capacity`: read index always points to a valid position.
- `tail < ring->capacity`: write index always points to a valid position.

## Questions

1. **Why is copying sizeof(EventHeader) bytes not a portable serialization format?**
- Because the result of sizeof(EventHeader) may differ depending on the compiler or platform that is being used.
2. **How do you prevent a partially written event from becoming visible?**
- Validate that the buffer has enough space for the header and payload. If it doesn't, do not write anything into the buffer.
3. **Why does pop leave an event queued when the destination is too small?**
- Whenever a pop occurs, the header is checked before removing any data. If the destination is too small, it returns an error and does not modify the ring.
4. **What validation is required before trusting payload_size from stored bytes?**
- Check that the header is complete and all fields are valid. There should also be enough space for the header, at least 15 bytes.

5. **What is the difference between structure alignment and serialized alignment?**
- Structure alignment is controlled by the compiler and how it manages memory, while serialized alignment is defined by the selected encoding, the offsets, and the endianness.