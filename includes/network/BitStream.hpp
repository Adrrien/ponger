#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// Bit-level writer: values are packed LSB-first, without byte alignment.
class BitWriter
{
private:
    std::vector<uint8_t> buffer;
    uint64_t scratch = 0;
    int scratchBits = 0;
    size_t totalBits = 0;

public:
    void write(uint32_t value, int bits);
    void writeBool(bool value);

    // Flushes the pending bits (padded with zeros) and returns the packed bytes.
    const std::vector<uint8_t>& finish();
    size_t bitCount() const;
};

class BitReader
{
private:
    const uint8_t* data;
    size_t size;
    size_t bitPos = 0;
    bool overflow = false;

public:
    BitReader(const uint8_t* data, size_t size);
    explicit BitReader(const std::vector<uint8_t>& bytes);

    uint32_t read(int bits);
    bool readBool();

    // True if a read went past the end of the buffer (corrupted / truncated packet).
    bool hasOverflowed() const;
};
