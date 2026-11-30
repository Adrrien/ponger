#pragma once
#include <cstdint>
#include <vector>

// Bit packing: each value is written with exactly the number of bits it needs.
class BitWriter
{
public:
    void write(uint32_t value, int bits);
    const std::vector<uint8_t>& data() const { return bytes; }

private:
    std::vector<uint8_t> bytes;
    int bitCount = 0;
};

class BitReader
{
public:
    explicit BitReader(const std::vector<uint8_t>& bytes) : bytes(bytes) {}
    uint32_t read(int bits);

private:
    const std::vector<uint8_t>& bytes;
    size_t bitPos = 0;
};
