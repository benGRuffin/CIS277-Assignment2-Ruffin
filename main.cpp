#include <cstddef>
#include <iomanip>
#include <iostream>
#include <vector>

#include "PacketQueue.h"

using Bytes = std::vector<unsigned char>;

void printBytes(const Bytes& bytes)
{
    std::cout << std::hex << std::uppercase << std::setfill('0');
    for (unsigned char byte : bytes)
    {
        std::cout << ' ' << std::setw(2) << static_cast<int>(byte);
    }
    std::cout << std::dec << std::setfill(' ');
}

void printCounts(const PacketQueue& packets)
{
    std::cout << "    pending = " << packets.pending()
              << ", available blocks = " << packets.availableBlocks() << "\n";
}

void receivePacket(PacketQueue& packets, std::size_t id, const Bytes& payload)
{
    bool accepted = packets.receive(id, payload.data(), payload.size());
    std::cout << "  receive packet " << id << " [";
    printBytes(payload);
    std::cout << " ] -> " << (accepted ? "accepted" : "REJECTED") << "\n";
    printCounts(packets);
}

// Processes one packet and compares it with what was sent.
void processPacket(PacketQueue& packets, std::size_t expectedId, const Bytes& expectedBytes)
{
    std::size_t id = 0;
    Bytes bytes;
    if (!packets.processNext(id, bytes))
    {
        std::cout << "  processNext -> nothing waiting\n";
        return;
    }

    std::cout << "  processNext -> packet " << id << " [";
    printBytes(bytes);
    std::cout << " ]\n    expected packet " << expectedId << ": "
              << (id == expectedId ? "yes" : "NO")
              << ", bytes match what was sent: "
              << (bytes == expectedBytes ? "yes" : "NO") << "\n";
    printCounts(packets);
}

int main()
{
    const std::size_t blockSize = 8;
    const std::size_t blockCount = 4;
    PacketQueue packets(blockSize, blockCount);

    const Bytes payload101 = {0x00, 0xFF, 0x00, 0x7F, 0xFF};
    const Bytes payload102 = {0x45, 0x00, 0x10};
    const Bytes payload103 = {0xDE, 0xAD, 0xBE, 0xEF};
    const Bytes payload104 = {0xCA, 0xFE};
    const Bytes payload105 = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    const Bytes payload106 = {0x99};

    std::cout << "Packet queue with " << blockCount << " blocks of "
              << blockSize << " bytes\n";
    printCounts(packets);

    std::cout << "\n1. Receive three packets\n";
    receivePacket(packets, 101, payload101);
    receivePacket(packets, 102, payload102);
    receivePacket(packets, 103, payload103);

    std::cout << "\n2. Process one packet: the oldest (101) comes out first,\n"
              << "   and its 0x00 and 0xFF bytes survive the round trip\n";
    processPacket(packets, 101, payload101);

    std::cout << "\n3. Receive another packet\n";
    receivePacket(packets, 104, payload104);
    std::cout << "   The pool is LIFO, so 104 gets the block that 101 just released.\n"
              << "   That only decides where its bytes are stored. Its descriptor\n"
              << "   still goes to the back of the queue, behind 102 and 103.\n";

    std::cout << "\n4. Fill the queue, then try one more\n";
    receivePacket(packets, 105, payload105);
    receivePacket(packets, 106, payload106);
    std::cout << "   106 was rejected and the counts did not change.\n";

    std::cout << "\n5. Drain the queue: arrival order is 102, 103, 104, 105\n";
    processPacket(packets, 102, payload102);
    processPacket(packets, 103, payload103);
    processPacket(packets, 104, payload104);
    processPacket(packets, 105, payload105);

    std::cout << "\n6. Process an empty queue\n";
    std::size_t id = 777;
    Bytes bytes = {0xAB, 0xCD};
    std::cout << "  before: id = " << id << ", bytes = [";
    printBytes(bytes);
    std::cout << " ]\n";
    bool processed = packets.processNext(id, bytes);
    std::cout << "  processNext -> " << (processed ? "true" : "false") << "\n";
    std::cout << "  after:  id = " << id << ", bytes = [";
    printBytes(bytes);
    std::cout << " ]\n";
    printCounts(packets);

    return 0;
}
