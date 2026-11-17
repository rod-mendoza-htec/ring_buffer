# Day 3 — Dynamically Allocated Byte Ring
Replace the fixed integer array with dynamically allocated byte storage

## Compilation
```bash
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug -DRING_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
```

## Tests
```bash
ctest --test-dir build-sanitize --output-on-failure
```

## Index
- `head`: index of the oldest element in the buffer. This is the element removed when a pop occurs.
- `tail`: index where a new element (push) will be stored.

## Invariants

- `used <= ring->capacity`; there won't be more elements stored than its capacity.
- `head < ring->capacity`: read index always points to a valid position
- `tail < ring->capacity`: write index always points to a valid position

## Questions

1. **Which object owns the allocation returned during creation?**
- The instance of RingBuffer owns it through the data pointer.
2. **Why must destruction reset the pointer and metadata fields?**
- In order to avoid dangling pointers being used and making repeated destruction safe

3. **Why is uint8_t* appropriate for byte-oriented storage?**
- Because it is an 8-bit type, so each element can store any value from 0x00 to 0xFF
4. **What could happen if the structure were copied by value and both
copies were destroyed?**
- Both copies, that are pointing to the same allocation, could free the allocation, causing undefined behavior
5. **Why must wrap-around occur before pointer dereferencing?**
- Because the index must be a valid position before dereferencing. Otherwise, the code could access memory outside of the ring.