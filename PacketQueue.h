#ifndef PACKET_QUEUE_H
#define PACKET_QUEUE_H

#include <cstddef>
#include <vector>

#include "MemoryPool.h"
#include "Queue.h"

// Describes one waiting packet. It points at the packet's block in the
// MemoryPool and does not hold a second copy of the bytes.
struct PacketDescriptor
{
    std::size_t id = 0;
    unsigned char* block = nullptr;
    std::size_t length = 0;
};

// Holds incoming packets until they are processed, oldest first.
//
// The MemoryPool supplies and recycles the blocks that store packet
// bytes (LIFO reuse). The Queue stores the descriptors and is the only
// thing that decides the order packets are processed in (FIFO).
class PacketQueue
{
public:
    // Creates a pool of blockCount blocks of blockSize bytes each, and a
    // queue with one slot per block.
    PacketQueue(std::size_t blockSize, std::size_t blockCount);

    // Copies length bytes into a pool block and queues the packet.
    // Returns false and changes nothing if bytes is null, length is zero
    // or larger than one block, or no slot or block is free. O(length).
    bool receive(std::size_t id, const unsigned char* bytes, std::size_t length);

    // Copies the oldest packet into id and bytes, then releases its
    // block. Returns false and leaves id and bytes unchanged if no packet
    // is waiting. O(length of that packet).
    bool processNext(std::size_t& id, std::vector<unsigned char>& bytes);

    // Number of packets waiting to be processed. O(1).
    std::size_t pending() const;

    // Number of free blocks in the pool. O(1).
    std::size_t availableBlocks() const;

private:
    MemoryPool pool_;
    Queue<PacketDescriptor> waiting_;
};

#endif // PACKET_QUEUE_H
