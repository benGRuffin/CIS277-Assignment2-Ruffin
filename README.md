# CIS-277 Assignment 2: Network Packet Arrival Queue

## Student

Benjamin Ruffin

## Design

The program holds incoming network packets until they are processed,
oldest first.

```text
receive:      allocate a block -> copy the bytes in -> enqueue a descriptor
processNext:  dequeue the oldest descriptor -> copy the bytes out -> release the block
```

| File | Purpose |
|------|---------|
| `Queue.h` | Generic fixed-capacity FIFO queue |
| `PacketQueue.h`, `PacketQueue.cpp` | Receives and processes packets using one pool and one queue |
| `Stack.h`, `MemoryPool.h`, `MemoryPool.cpp` | Block pool from Assignment 1, unchanged |
| `main.cpp` | Demonstration |
| `tests/student_tests.cpp` | Separate test program |

### Circular-array indices

`Queue<T>` stores its elements in a `std::vector<T>` that is sized once in
the constructor and never grows. Two numbers describe its state:

- `front_` is the index of the oldest element.
- `size_` is the number of stored elements.

Everything else is calculated from those two:

| Operation | Index rule |
|-----------|------------|
| `enqueue` | write to `(front_ + size_) % capacity`, then add 1 to `size_` |
| `dequeue` | read `front_`, set `front_` to `(front_ + 1) % capacity`, then subtract 1 from `size_` |
| `front` | read `front_` and change nothing |

Storing `size_` also separates empty from full. With only a front and a
back index, the two would be equal in both cases. Here empty is
`size_ == 0` and full is `size_ == capacity`.

### Who is responsible for what

- **`MemoryPool`** owns the packet bytes. It hands out free blocks and
  takes them back. It does not know about packet IDs or arrival order.
- **`Queue<PacketDescriptor>`** owns the order. Each descriptor holds an
  ID, a pointer to a block, and a length. It does not hold a copy of the
  bytes.
- **`PacketQueue`** connects the two. It checks each arrival, copies bytes
  in and out, and releases a block only after its descriptor has left the
  queue. The pool and queue are private.

The queue has one slot per pool block, so they fill up at the same time.
`receive` checks for a free slot and a free block before changing
anything, which means a rejected packet never needs to be undone.

## How to Compile

Run these from the repository root with a C++23-capable `g++`.

Demonstration:

```
g++ -std=c++23 -Wall -Wextra -pedantic main.cpp PacketQueue.cpp MemoryPool.cpp -o packet_queue
```

Tests:

```
g++ -std=c++23 -Wall -Wextra -pedantic -I. tests/student_tests.cpp PacketQueue.cpp MemoryPool.cpp -o student_tests
```

## How to Run

```
./packet_queue
./student_tests
```

In PowerShell, use `.\packet_queue.exe` and `.\student_tests.exe`.

## Tests and Results

Compiled with GCC 13.1.0 on Windows 11 with no warnings.

### `tests/student_tests.cpp`: 25 of 25 passed

The program prints the expected and actual value of every check and
returns a nonzero exit code if any check fails.

**`Queue<std::string>`, capacity 3**

| Case | Expected | Actual | Result |
|------|----------|--------|--------|
| New queue | size 0, empty, not full | size 0, empty, not full | PASS |
| After A, B | size 2, not empty, not full | size 2, not empty, not full | PASS |
| After A, B, C | size 3, full | size 3, full | PASS |
| Enqueue D when full | `false`, size still 3 | `false`, size still 3 | PASS |
| Dequeue, then enqueue D (wraps) | A, then `true` | A, then `true` | PASS |
| Drain after wrapping | B C D, size 0 | B C D, size 0 | PASS |
| `dequeue` when empty | `false`, output unchanged | `false`, output unchanged | PASS |
| `front` when empty | `false`, output unchanged | `false`, output unchanged | PASS |

**`Queue<int>`, capacity 4 and capacity 1**

| Case | Expected | Actual | Result |
|------|----------|--------|--------|
| `front` twice on 10, 20 | 10 and 10, size still 2 | 10 and 10, size still 2 | PASS |
| Drain after `front` | 10 20 | 10 20 | PASS |
| 1000 values through 4 slots | in order, ending 997 998 999 | in order, ending 997 998 999 | PASS |
| Capacity 1, filled and emptied 3 times | second enqueue fails each time; 1, 2, 3 come out | second enqueue fails each time; 1, 2, 3 come out | PASS |

**`PacketQueue` and `MemoryPool`**

| Case | Expected | Actual | Result |
|------|----------|--------|--------|
| Receive 1, 2, 3, process one, receive 4, drain | 1, then 2 3 4 | 1, then 2 3 4 | PASS |
| Pool reuses the last released block first | same pointer | same pointer | PASS |
| Null `bytes` | `false`, pending 0, available 2 | `false`, pending 0, available 2 | PASS |
| Length 0 | `false`, pending 0, available 2 | `false`, pending 0, available 2 | PASS |
| Length `blockSize + 1` | `false`, pending 0, available 2 | `false`, pending 0, available 2 | PASS |
| Length 1 | `true`, pending 1, available 1 | `true`, pending 1, available 1 | PASS |
| Length exactly `blockSize` | `true`, pending 2, available 0 | `true`, pending 2, available 0 | PASS |
| Receive when full | `false`, pending 2, available 0 | `false`, pending 2, available 0 | PASS |
| Lengths of the stored packets | 1 and 8 bytes | 1 and 8 bytes | PASS |
| `processNext` when empty | `false`, `id` and `bytes` unchanged | `false`, `id` and `bytes` unchanged | PASS |
| All byte values `0x00` to `0xFF` | identical bytes | identical bytes | PASS |
| Output after its block is overwritten | output unchanged | output unchanged | PASS |
| 500 packets through 3 blocks | correct order and bytes | correct order and bytes | PASS |

### Demonstration (`main.cpp`)

Uses 4 blocks of 8 bytes.

| Step | Expected | Actual |
|------|----------|--------|
| Receive 101, 102, 103 | pending 3, available 1 | pending 3, available 1 |
| Process one | 101 with bytes `00 FF 00 7F FF` | 101 with bytes `00 FF 00 7F FF` |
| Receive 104 and 105 | pending 4, available 0 | pending 4, available 0 |
| Receive 106 when full | rejected, pending 4, available 0 | rejected, pending 4, available 0 |
| Drain | 102, 103, 104, 105 | 102, 103, 104, 105 |
| Process when empty | `false`, ID still 777, bytes still `AB CD` | `false`, ID still 777, bytes still `AB CD` |

## Analysis Questions

**1. Why must packet service be FIFO even though free-block reuse is LIFO?**

They order different things. Waiting packets are not interchangeable: each
one arrived at a certain time, and the one that has waited longest should
go next. With LIFO service, every new arrival would jump ahead of the
older packets, and under steady traffic the oldest one might never be
processed.

Free blocks are interchangeable. They are all the same size and none of
them holds a packet that still matters, so no block is treated unfairly by
being reused later. LIFO is a good choice there because it is O(1) and
the block that was just released is likely to still be in the CPU cache.

In the demonstration, packet 104 is stored in the block that 101 just
released, but it is still processed after 102 and 103. The block decides
where the bytes are stored, and the queue decides when they are processed.

**2. How does your circular array wrap without shifting all waiting packets?**

The elements stay where they are and the indices move. `dequeue` moves
`front_` forward by one, and `enqueue` writes to
`(front_ + size_) % capacity`. The `%` turns an index that runs past the
end back into 0, so slots freed at the start of the array are used again.

With capacity 3:

| Step | Slot 0 | Slot 1 | Slot 2 | `front_` | `size_` |
|------|--------|--------|--------|----------|---------|
| Enqueue A, B, C | A | B | C | 0 | 3 |
| Dequeue A | (free) | B | C | 1 | 2 |
| Enqueue D at (1 + 2) % 3 = 0 | D | B | C | 1 | 3 |

Reading from `front_` and wrapping gives slots 1, 2, 0, which is B, C, D.

**3. What happens at queue overflow and underflow, and why must those attempts leave state unchanged?**

*Overflow:* `enqueue` returns `false` when the queue is full, and
`receive` returns `false` when there is no free slot or block. If a full
`enqueue` wrote anyway, the next slot would be `front_` itself, so it
would overwrite the oldest waiting packet. That packet's block could then
never be released, because the only pointer to it would be gone.

*Underflow:* `dequeue`, `front`, and `processNext` return `false` when
nothing is waiting. If `dequeue` carried on, `size_` is unsigned, so
subtracting 1 from 0 would give a huge number, and the caller would
receive old data as if it were a real packet.

Leaving the state unchanged means `false` has one clear meaning: nothing
happened. The caller can drop the packet or try again later, and the
waiting packets, the counts, and the caller's own variables are all still
correct.

**4. What are the time complexities of queue operations and of `receive`/`processNext` when the packet has `length` bytes?**

| Operation | Time |
|-----------|------|
| `enqueue`, `dequeue`, `front` | O(1), not counting the cost of copying a `T` |
| `empty`, `full`, `size`, `capacity` | O(1) |
| Successful `receive` | O(`length`) |
| Successful `processNext` | O(`length`) |
| Rejected `receive` or `processNext` | O(1) |

The queue operations calculate one index and access one slot, no matter
how many elements are stored. In this program they copy a descriptor,
which is always the same small size even when the packet is large.

`receive` and `processNext` also copy the packet itself, one byte at a
time, so their cost grows with `length`. Taking or returning a pool block
is O(1). The cost does not depend on how many packets are waiting.

**5. Why must `processNext` copy bytes out before returning the block to the pool?**

Once the block is released, the pool is free to give it away. Because
reuse is LIFO, it is the very next block that `allocate` returns, so the
next `receive` would write a new packet over the old bytes. A copy made
after that point could contain the wrong packet's data.

Copying first gives the caller its own bytes, which stay correct whatever
happens to the block. The test "Output after its block is overwritten"
checks this with a one-block pool, where the second packet has to
overwrite the first one's block.

## AI Use

Yes, AI was used. Claude Code (Anthropic's AI coding assistant) wrote the
new Assignment 2 code (`Queue.h`, `PacketQueue.h`, `PacketQueue.cpp`, and
`main.cpp`), the tests, and this README from the assignment instructions.
`Stack.h`, `MemoryPool.h`, and `MemoryPool.cpp` were copied from
Assignment 1 without changes.

The result was checked by compiling with `-Wall -Wextra -pedantic` and no
warnings, running the demonstration, and running the 25 checks in
`tests/student_tests.cpp`. The tests were also run against five
deliberately broken versions of the code, such as one with no wraparound
and one that never released blocks, and they caught all five.
