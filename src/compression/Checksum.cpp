#include "compression/Checksum.hpp"

uint32_t crc32(const std::vector<uint8_t>& data)
{
    uint32_t crc = 0xFFFFFFFF;
    for (uint8_t byte : data)
    {
        crc ^= byte;
        for (int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
    }
    return ~crc;
}

void appendChecksum(std::vector<uint8_t>& packet)
{
    uint32_t crc = crc32(packet);
    for (int shift = 0; shift < 32; shift += 8)
        packet.push_back(static_cast<uint8_t>(crc >> shift));
}

bool stripChecksum(std::vector<uint8_t>& packet)
{
    if (packet.size() < 4)
        return false;

    std::vector<uint8_t> body(packet.begin(), packet.end() - 4);
    uint32_t stored = 0;
    for (int i = 0; i < 4; i++)
        stored |= static_cast<uint32_t>(packet[packet.size() - 4 + i]) << (8 * i);

    if (crc32(body) != stored)
        return false;

    packet = body;
    return true;
}
