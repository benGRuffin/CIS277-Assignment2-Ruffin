#include "PacketQueue.h"

#include <algorithm>

PacketQueue::PacketQueue(std::size_t blockSize, std::size_t blockCount)
    : pool_(blockSize, blockCount),
      waiting_(blockCount)
{
}

bool PacketQueue::receive(std::size_t id, const unsigned char* bytes, std::size_t length)
{
    // Check everything that can fail before touching the pool or queue,
    // so a rejected packet leaves both exactly as they were.
    if (bytes == nullptr || length == 0 || length > pool_.blockSize())
    {
        return false;
    }
    if (waiting_.full() || pool_.availableBlocks() == 0)
    {
        return false;
    }

    PacketDescriptor packet;
    packet.id = id;
    packet.block = static_cast<unsigned char*>(pool_.allocate());
    packet.length = length;

    // Copy by count, not as a C string, so 0x00 bytes are kept.
    std::copy_n(bytes, length, packet.block);

    return waiting_.enqueue(packet);
}

bool PacketQueue::processNext(std::size_t& id, std::vector<unsigned char>& bytes)
{
    PacketDescriptor packet;
    if (!waiting_.dequeue(packet))
    {
        return false;
    }

    // Copy the bytes out before releasing the block. Once it is back in
    // the pool, the next receive() may overwrite it.
    bytes.assign(packet.block, packet.block + packet.length);
    id = packet.id;

    return pool_.deallocate(packet.block);
}

std::size_t PacketQueue::pending() const
{
    return waiting_.size();
}

std::size_t PacketQueue::availableBlocks() const
{
    return pool_.availableBlocks();
}
