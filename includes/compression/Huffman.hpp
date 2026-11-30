#pragma once
#include <array>
#include <cstdint>
#include <vector>

// Static Huffman code on bytes. Server and client build it from the same
// byte frequencies, so the table is never sent over the network.
class Huffman
{
public:
    explicit Huffman(const std::array<uint64_t, 256>& frequencies);
    std::vector<uint8_t> encode(const std::vector<uint8_t>& input) const;
    std::vector<uint8_t> decode(const std::vector<uint8_t>& input) const;

private:
    struct Node
    {
        int left = -1, right = -1, symbol = -1;
    };
    std::vector<Node> nodes;
    int root = 0;
    std::array<std::vector<bool>, 256> codes;

    void buildCodes(int node, std::vector<bool>& prefix);
};
