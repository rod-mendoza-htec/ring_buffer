# Day 8 — Persistence and Untrusted-Data Validation

Save the event buffer to a binary file and restore it later. The loader
validates every file as untrusted input and leaves the destination unchanged
if loading fails. Events are saved in logical FIFO order, independent of the
ring's physical layout.

## Compilation
```bash
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug -DRING_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
```

## Tests
```bash
ctest --test-dir build-sanitize --output-on-failure
```

## File Format

Version 1 stores a fixed magic value, the format version, overflow policy,
buffer capacity, event count, FIFO-ordered encoded events, and a checksum.
Integer fields use little-endian encoding. The loader limits buffer capacity
to 64 MiB.

See [docs/file-format.md](docs/file-format.md) for the complete layout,
checksum details, and design rationale.

## EventBuffer
- `RingBuffer storage`: Buffer that contains events header and payload.
- `size_t event_count`: Amount of events stored in the buffer.
- `EventOverflowPolicy policy`: Policy that determines behavior.
- `EventBufferStats stats`: Operational statistics.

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

## Overflow Policies

- EVENT_REJECT_NEW 
- EVENT_DROP_OLDEST

## Index
- `head`: index of the oldest element in the buffer. This is the element removed when a pop occurs.
- `tail`: index where a new element (push) will be stored.

## Invariants

- `used <= ring->capacity`; there won't be more elements stored than its capacity.
- `head < ring->capacity`: read index always points to a valid position.
- `tail < ring->capacity`: write index always points to a valid position.

## Questions

1. **Why save logical FIFO order instead of raw backing-storage bytes?**
- The buffer allows wraparound. Saving logical FIFO preserves the sequence of events, even if the physical disposition changes.
2. **Why must arithmetic be validated before allocation?**
- Any malicious size can produce an overflow, causing an undersized allocation and out-of-bounds writes.
3. **Why should loading use temporary state rather than modifying the destination incrementally?**
- An error may occur at any time, only when all the data is validated is safe to modify the destination. This prevents writing partial data due to an error.
4. **What corruption can the checksum detect, and what security properties does it not provide?**
- Checksum can detect accidental changes to the covered data. It does not encrypt or authenticate the file. An attacker can alter the data.
5. **How could a future format version remain backward compatible?**
- Including a format version and keep readers for older versions, so newer software can still load old files.
