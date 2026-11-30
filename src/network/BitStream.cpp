#include "network/BitStream.hpp"

#include <algorithm>

namespace
{
uint32_t maskFor(int bits)
{
    return bits >= 32 ? 0xFFFFFFFFu : ((1u << bits) - 1u);
}
}

void BitWriter::write(uint32_t value, int bits)
{
    if (bits <= 0)
        return;
    if (bits > 32)
        bits = 32;

    scratch |= static_cast<uint64_t>(value & maskFor(bits)) << scratchBits;
    scratchBits += bits;
    totalBits += static_cast<size_t>(bits);

    while (scratchBits >= 8)
    {
        buffer.push_back(static_cast<uint8_t>(scratch & 0xFF));
        scratch >>= 8;
        scratchBits -= 8;
    }
}

void BitWriter::writeBool(bool value)
{
    write(value ? 1u : 0u, 1);
}

const std::vector<uint8_t>& BitWriter::finish()
{
    if (scratchBits > 0)
    {
        buffer.push_back(static_cast<uint8_t>(scratch & 0xFF));
        totalBits += static_cast<size_t>(8 - scratchBits);
        scratch = 0;
        scratchBits = 0;
    }
    return buffer;
}

size_t BitWriter::bitCount() const
{
    return totalBits;
}

BitReader::BitReader(const uint8_t* data, size_t size) : data(data), size(size) {}

BitReader::BitReader(const std::vector<uint8_t>& bytes) : data(bytes.data()), size(bytes.size()) {}

uint32_t BitReader::read(int bits)
{
    if (bits <= 0)
        return 0;
    if (bits > 32)
        bits = 32;

    uint32_t value = 0;
    int done = 0;
    while (done < bits)
    {
        size_t byteIndex = bitPos >> 3;
        if (byteIndex >= size)
        {
            overflow = true;
            return 0;
        }
        int offset = static_cast<int>(bitPos & 7);
        int take = std::min(8 - offset, bits - done);
        uint32_t chunk = (static_cast<uint32_t>(data[byteIndex]) >> offset) & maskFor(take);
        value |= chunk << done;
        done += take;
        bitPos += static_cast<size_t>(take);
    }
    return value;
}

bool BitReader::readBool()
{
    return read(1) != 0;
}

bool BitReader::hasOverflowed() const
{
    return overflow;
}
