// My own checks for Queue<T> and PacketQueue. Each check compares an
// expected string with the actual one and prints both.

#include <cstddef>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "MemoryPool.h"
#include "PacketQueue.h"
#include "Queue.h"

using Bytes = std::vector<unsigned char>;

int passed = 0;
int failed = 0;

void check(const std::string& label, const std::string& expected, const std::string& actual)
{
    bool ok = expected == actual;
    ++(ok ? passed : failed);
    std::cout << (ok ? "PASS  " : "FAIL  ") << label << "\n"
              << "        expected: " << expected << "\n"
              << "        actual:   " << actual << "\n";
}

std::string yesNo(bool value)
{
    return value ? "true" : "false";
}

// Removes everything from the queue and lists it in the order it came out.
template <typename T>
std::string drain(Queue<T>& queue)
{
    std::ostringstream out;
    T value{};
    while (queue.dequeue(value))
    {
        out << value << ' ';
    }
    out << "| size " << queue.size();
    return out.str();
}

template <typename T>
std::string state(const Queue<T>& queue)
{
    std::ostringstream out;
    out << "size " << queue.size() << "/" << queue.capacity()
        << " empty " << yesNo(queue.empty()) << " full " << yesNo(queue.full());
    return out.str();
}

std::string counts(const PacketQueue& packets)
{
    std::ostringstream out;
    out << "pending " << packets.pending() << " available " << packets.availableBlocks();
    return out.str();
}

// Processes every waiting packet and lists the IDs in order.
std::string drainIds(PacketQueue& packets)
{
    std::ostringstream out;
    std::size_t id = 0;
    Bytes bytes;
    while (packets.processNext(id, bytes))
    {
        out << id << ' ';
    }
    out << "| " << counts(packets);
    return out.str();
}

void testQueueStrings()
{
    // The capacity-3 example from the assignment.
    Queue<std::string> queue(3);
    check("string queue: new queue", "size 0/3 empty true full false", state(queue));

    queue.enqueue("A");
    queue.enqueue("B");
    check("string queue: partly full", "size 2/3 empty false full false", state(queue));

    queue.enqueue("C");
    check("string queue: full", "size 3/3 empty false full true", state(queue));

    bool added = queue.enqueue("D");
    check("string queue: enqueue when full", "false, size 3/3 empty false full true",
          yesNo(added) + ", " + state(queue));

    std::string value;
    queue.dequeue(value);
    added = queue.enqueue("D");
    check("string queue: dequeue A, then D wraps", "A, true", value + ", " + yesNo(added));
    check("string queue: order after wrapping", "B C D | size 0", drain(queue));

    value = "untouched";
    bool removed = queue.dequeue(value);
    check("string queue: dequeue when empty", "false, untouched, size 0/3 empty true full false",
          yesNo(removed) + ", " + value + ", " + state(queue));

    bool peeked = queue.front(value);
    check("string queue: front when empty", "false, untouched", yesNo(peeked) + ", " + value);
}

void testQueueInts()
{
    Queue<int> queue(4);
    queue.enqueue(10);
    queue.enqueue(20);

    int first = 0;
    int second = 0;
    queue.front(first);
    queue.front(second);
    check("int queue: front twice does not remove", "10 10, size 2/4 empty false full false",
          std::to_string(first) + " " + std::to_string(second) + ", " + state(queue));
    check("int queue: still in order after front", "10 20 | size 0", drain(queue));

    // Keep 3 of the 4 slots in use while 1000 values pass through, so
    // both ends wrap many times.
    int nextIn = 0;
    int nextOut = 0;
    bool inOrder = true;
    while (nextIn < 3)
    {
        queue.enqueue(nextIn++);
    }
    while (nextIn < 1000)
    {
        int value = -1;
        inOrder = queue.dequeue(value) && value == nextOut++ && inOrder;
        inOrder = queue.enqueue(nextIn++) && inOrder;
    }
    check("int queue: 1000 values through 4 slots", "in order true, 997 998 999 | size 0",
          "in order " + yesNo(inOrder) + ", " + drain(queue));

    Queue<int> one(1);
    std::string log;
    for (int i = 1; i <= 3; ++i)
    {
        int value = 0;
        bool added = one.enqueue(i);
        bool addedAgain = one.enqueue(99);
        one.dequeue(value);
        log += yesNo(added) + " " + yesNo(addedAgain) + " " + std::to_string(value) + "; ";
    }
    check("int queue: capacity 1 fills and empties 3 times",
          "true false 1; true false 2; true false 3; size 0/1 empty true full false",
          log + state(one));
}

void testPacketOrder()
{
    const unsigned char byte = 0x11;
    PacketQueue packets(16, 3);
    packets.receive(1, &byte, 1);
    packets.receive(2, &byte, 1);
    packets.receive(3, &byte, 1);

    std::size_t id = 0;
    Bytes bytes;
    packets.processNext(id, bytes);
    packets.receive(4, &byte, 1);
    check("packets: FIFO after a block is reused", "1 then 2 3 4 | pending 0 available 3",
          std::to_string(id) + " then " + drainIds(packets));

    // Shows the reuse itself, which PacketQueue does not expose.
    MemoryPool pool(16, 3);
    pool.allocate();
    void* released = pool.allocate();
    pool.deallocate(released);
    check("pool: last released block is reused first", "true", yesNo(pool.allocate() == released));
}

void testPacketLimits()
{
    const std::size_t blockSize = 8;
    const Bytes big(blockSize + 1, 0x5A);
    PacketQueue packets(blockSize, 2);

    // One call per statement: C++ does not fix the order in which the
    // two sides of + are evaluated, and these calls must run in order.
    bool added = packets.receive(1, nullptr, 4);
    check("packets: reject null bytes", "false, pending 0 available 2",
          yesNo(added) + ", " + counts(packets));

    added = packets.receive(2, big.data(), 0);
    check("packets: reject length 0", "false, pending 0 available 2",
          yesNo(added) + ", " + counts(packets));

    added = packets.receive(3, big.data(), blockSize + 1);
    check("packets: reject length blockSize + 1", "false, pending 0 available 2",
          yesNo(added) + ", " + counts(packets));

    added = packets.receive(4, big.data(), 1);
    check("packets: accept length 1", "true, pending 1 available 1",
          yesNo(added) + ", " + counts(packets));

    added = packets.receive(5, big.data(), blockSize);
    check("packets: accept length blockSize", "true, pending 2 available 0",
          yesNo(added) + ", " + counts(packets));

    added = packets.receive(6, big.data(), 1);
    check("packets: reject when full", "false, pending 2 available 0",
          yesNo(added) + ", " + counts(packets));

    std::size_t id = 0;
    Bytes bytes;
    packets.processNext(id, bytes);
    std::string log = std::to_string(id) + " has " + std::to_string(bytes.size());
    packets.processNext(id, bytes);
    log += ", " + std::to_string(id) + " has " + std::to_string(bytes.size());
    check("packets: stored lengths come back exactly", "4 has 1, 5 has 8, pending 0 available 2",
          log + ", " + counts(packets));

    id = 777;
    bytes = {0xAB, 0xCD};
    bool processed = packets.processNext(id, bytes);
    check("packets: processNext when empty", "false, id 777, bytes unchanged true, pending 0 available 2",
          yesNo(processed) + ", id " + std::to_string(id) + ", bytes unchanged "
              + yesNo(bytes == Bytes{0xAB, 0xCD}) + ", " + counts(packets));
}

void testPacketBytes()
{
    // Every possible byte value, starting with 0x00 and ending with 0xFF.
    Bytes sent;
    for (int i = 0; i < 256; ++i)
    {
        sent.push_back(static_cast<unsigned char>(i));
    }
    const Bytes original = sent;

    PacketQueue packets(256, 1);
    packets.receive(1, sent.data(), sent.size());
    sent.assign(sent.size(), 0xEE);  // the queue must have its own copy

    std::size_t id = 0;
    Bytes first;
    packets.processNext(id, first);
    check("packets: all 256 byte values survive", "true", yesNo(first == original));

    // With one block, packet 2 must overwrite the block packet 1 used.
    packets.receive(2, sent.data(), sent.size());
    check("packets: output is safe after its block is reused", "true", yesNo(first == original));
}

void testManyPackets()
{
    // 500 packets through 3 blocks with changing lengths and contents.
    PacketQueue packets(8, 3);
    std::size_t nextIn = 0;
    std::size_t nextOut = 0;
    bool correct = true;

    while (nextOut < 500)
    {
        while (nextIn < 500 && packets.availableBlocks() > 0)
        {
            Bytes payload(nextIn % 8 + 1, static_cast<unsigned char>(nextIn));
            correct = packets.receive(nextIn, payload.data(), payload.size()) && correct;
            ++nextIn;
        }

        std::size_t id = 0;
        Bytes bytes;
        correct = packets.processNext(id, bytes) && correct;
        correct = id == nextOut
               && bytes == Bytes(nextOut % 8 + 1, static_cast<unsigned char>(nextOut))
               && correct;
        ++nextOut;
    }
    check("packets: 500 packets through 3 blocks", "correct true, pending 0 available 3",
          "correct " + yesNo(correct) + ", " + counts(packets));
}

int main()
{
    testQueueStrings();
    testQueueInts();
    testPacketOrder();
    testPacketLimits();
    testPacketBytes();
    testManyPackets();

    std::cout << "\n" << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
