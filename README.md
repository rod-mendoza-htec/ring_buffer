# Day 7 — Overflow Policies and Runtime Statistics
Add policy-controlled behavior for a full event buffer. The recorder
must either reject a new event or discard complete old events until the
new one fits. It must also report operational statistics without
compromising its invariants.
Policy determines behavior; the underlying byte ring remains the
mechanism.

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

## OverFlow Policies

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

1. **When is dropping old data preferable to rejecting new data?**
- Dropping data is preferable when new data matters more than retaining every event, such as in real-time audio buffers.
2. **Why must an oversized incoming event be rejected before any old event is removed?**
- An oversized event that exceeds the buffer's total capacity cannot fit even after old events are removed, so dropping them would lose data without helping the new event.
3. **Why are internal drops not counted as caller reads?**
- Internal drops are automatic removals, not events returned to the caller. Keeping them separate distinguishes caller reads from policy drops.
4. **How can statistics updates become inconsistent if an operation fails halfway?**
- If the storage is modified but a later step fails before updating the statistics, the reported counters no longer match the buffer's actual state.
5. **What overflow behavior did you choose for counters, and why?**
- The counters saturate at their maximum value to prevent wraparound, which could make larger totals appear small or zero.