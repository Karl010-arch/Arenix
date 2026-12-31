# Design and study guide

## 1. Memory allocation
Normal heap allocation supports allocating and freeing objects at arbitrary
times. This flexibility may require metadata, bookkeeping, size-class
selection and fragmentation handling. A region allocator sacrifices arbitrary
individual frees in exchange for a simpler allocation path.

## 2. Bump pointer
A region is divided into backing blocks. Each block tracks an offset (cursor)
and capacity. To allocate N bytes with alignment A:
1. Validate that N is positive and A is a permitted power of two.
2. Locate an aligned position inside remaining space using std::align.
3. Check capacity and update accounting.
4. Return the aligned address and advance the cursor.
5. If there is no room, move to the next retained block or allocate another.

Allocation is O(1) on the fitting active-block path. Growth can incur a heap
allocation and vector metadata reallocation; moving past retained blocks
may cost O(number of inspected blocks). Payload addresses stay stable because
the block objects own individually allocated storage.

## 3. Alignment and cache locality
If a record starts at offset 4 and needs 64-byte alignment, the next valid
position is offset 64 relative to a 64-byte-aligned base. The 60 gap bytes
are alignment padding. Keeping frequently accessed records compact can improve
spatial locality. Frequently revisiting the same data can improve temporal
locality. Alignment may prevent a 64-byte record from straddling 64-byte
boundaries if the hardware uses that cache-line size; it does not guarantee
a cache hit. Overalignment also increases space consumption.

## 4. Reset and release
reset() rewinds all block cursors, invalidates pointers and retains blocks.
It costs O(number of blocks). It does not zero memory or call object destructors.
release() invalidates pointers, destroys blocks and returns them to the C++
underlying allocator, also O(number of blocks). Arena's destructor releases
storage with RAII. Lifetime-peak requested bytes survive reset and release.

## 5. Accounting
reserved = total backing block capacity.
requested = sum of requested payload sizes in this region lifetime since reset.
padding = sum of consumed alignment gaps.
consumed = requested + padding.
unused = reserved - consumed (includes skipped tails).
allocations = number of successful requests since reset.
peak_requested = lifetime high-water mark.

## 6. Tests
- Alignment across powers of two up to 4096
- Non-overlapping allocations under random sizes and alignments
- Stable old pointers as blocks grow
- Reset address reuse and accounting
- Release and subsequent allocation
- Statistics after deliberate alignment padding
- Rejection of zero bytes and invalid alignment
- Oversized request
- Typed placement construction
- Overflow protection

## 7. Suggested upgrades
- Scoped regions and checkpoints with clear lifetime semantics
- A std::pmr::memory_resource adapter for compatible container workloads
- Per-thread arenas and false-sharing tests
- Configurable block growth policies and memory limit
- Linux perf hardware-counter measurements where supported
- Compare against a suitable monotonic buffer resource, not only new/delete
- AddressSanitizer / UndefinedBehaviorSanitizer builds on a supported platform

## 8. Questions to explain
1. Why is bump allocation often faster than arbitrary heap allocation?
2. Why does the allocator need alignment?
3. Why is per-object free not supported?
4. Why can the old pointers not be used after reset?
5. What is spatial locality and why does sequential traversal matter?
6. Why is this benchmark not proof of cache misses or a universal performance improvement?
7. Why are nontrivially destructible objects excluded?
