# Day 4 — Bulk Reads, Writes, and Wrap-Around
Extend the byte ring with operations that transfer multiple bytes at
once.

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

1. **Why can one logical transfer require two calls to memcpy?**
- Because the transfer can cross the end of the array. When this happens, the first `memcpy` copies from the current `head` for a read, or the current `tail` for a write, to the end. The second `memcpy` copies the remaining bytes from the beginning of the array.
2. **How do you calculate the length of the first physical region?**
- The length of the first physical region is the smaller of `count` and `capacity - tail` for a write, or `capacity - head` for a read.

3. **Why were all-or-nothing writes selected for this API?**
- In order to ensure that a failed write does not partially modify the buffer
4. **What is the difference between logical order and physical layout?**
- The logical order is the FIFO sequence, controlled by the `head` and `tail` of the buffer, while the physical buffer is where the bytes are stored in the array.
5. **Under what conditions can head == tail, and how does used disambiguate them?**
- Whenever the buffer is empty or full, `head == tail`. If `used == capacity`, the buffer is full. On the other hand, if `used == 0`, the buffer is empty.