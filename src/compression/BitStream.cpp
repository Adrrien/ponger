#include "compression/BitStream.hpp"

void BitWriter::write(uint32_t value, int bits)
{
    for (int i = bits - 1; i >= 0; i--)
    {
        if (bitCount % 8 == 0)
            bytes.push_back(0);
        if ((value >> i) & 1)
            bytes.back() |= 0x80 >> (bitCount % 8);
        bitCount++;
    }
}

uint32_t BitReader::read(int bits)
{
    uint32_t value = 0;
    for (int i = 0; i < bits; i++)
    {
        uint8_t byte = bitPos / 8 < bytes.size() ? bytes[bitPos / 8] : 0;
        value = (value << 1) | ((byte >> (7 - bitPos % 8)) & 1);
        bitPos++;
    }
    return value;
}
