#pragma once
#include <cstdint>
#include <map>
#include <vector>

// Real state of an entity on the server.
struct EntityState
{
    float x, y, angle;
};

// Quantized state: integers instead of floats (position to 1/8 pixel, angle to 0.7 degree).
struct QuantizedState
{
    uint32_t x = 0, y = 0, angle = 0;
    bool operator==(const QuantizedState& other) const
    {
        return x == other.x && y == other.y && angle == other.angle;
    }
};

// What a client knows about every entity.
using View = std::vector<QuantizedState>;

QuantizedState quantize(const EntityState& state);
EntityState dequantize(const QuantizedState& state);

// Naive reference: every entity sent as id + 3 floats (16 bytes).
std::vector<uint8_t> encodeNaive(const std::vector<EntityState>& entities);
// Returns false if the packet is malformed (wrong size or id).
bool decodeNaive(const std::vector<uint8_t>& bytes, size_t entityCount, std::vector<EntityState>& entities);

// Bit-packed snapshot.
// delta = false: every entity is sent in full.
// delta = true: only the relevant entities that changed since `baseline`,
//   the last snapshot the client acknowledged (baselineSeq = -1: none, start from zeros).
std::vector<uint8_t> encodeSnapshot(int seq, const View& current, bool delta,
                                    int baselineSeq, const View& baseline,
                                    const std::vector<bool>& relevant);

// `received` holds the snapshots this client already has (used as baselines).
// Returns false if the baseline is unknown (e.g. corrupted packet).
bool decodeSnapshot(const std::vector<uint8_t>& bytes, size_t entityCount,
                    const std::map<int, View>& received, int& seq, View& view);

// CRC32 added at the end of a packet, to detect corrupted data.
void addChecksum(std::vector<uint8_t>& packet);
// Removes the checksum; returns false if the packet was altered.
bool checkAndRemoveChecksum(std::vector<uint8_t>& packet);
