#include "compression/Huffman.hpp"
#include "compression/BitStream.hpp"
#include <queue>

Huffman::Huffman(const std::array<uint64_t, 256>& frequencies)
{
    // Min-heap of (frequency, node). +1 so every byte gets a code.
    using Item = std::pair<uint64_t, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> heap;
    for (int symbol = 0; symbol < 256; symbol++)
    {
        nodes.push_back({-1, -1, symbol});
        heap.push({frequencies[symbol] + 1, symbol});
    }

    // Huffman (1952): repeatedly merge the two least frequent nodes.
    while (heap.size() > 1)
    {
        auto [freqA, a] = heap.top();
        heap.pop();
        auto [freqB, b] = heap.top();
        heap.pop();
        nodes.push_back({a, b, -1});
        heap.push({freqA + freqB, static_cast<int>(nodes.size()) - 1});
    }
    root = heap.top().second;

    std::vector<bool> prefix;
    buildCodes(root, prefix);
}

// Left = 0, right = 1: the path from the root to a leaf is the code of that byte.
void Huffman::buildCodes(int node, std::vector<bool>& prefix)
{
    if (nodes[node].symbol >= 0)
    {
        codes[nodes[node].symbol] = prefix;
        return;
    }
    prefix.push_back(false);
    buildCodes(nodes[node].left, prefix);
    prefix.back() = true;
    buildCodes(nodes[node].right, prefix);
    prefix.pop_back();
}

std::vector<uint8_t> Huffman::encode(const std::vector<uint8_t>& input) const
{
    BitWriter writer;
    writer.write(static_cast<uint32_t>(input.size()), 16);
    for (uint8_t byte : input)
        for (bool bit : codes[byte])
            writer.write(bit, 1);
    return writer.data();
}

std::vector<uint8_t> Huffman::decode(const std::vector<uint8_t>& input) const
{
    BitReader reader(input);
    std::vector<uint8_t> output(reader.read(16));
    for (uint8_t& byte : output)
    {
        int node = root;
        while (nodes[node].symbol < 0)
            node = reader.read(1) ? nodes[node].right : nodes[node].left;
        byte = static_cast<uint8_t>(nodes[node].symbol);
    }
    return output;
}
