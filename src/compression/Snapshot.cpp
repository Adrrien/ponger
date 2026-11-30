#include "compression/Snapshot.hpp"
#include "compression/BitStream.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace
{
constexpr float WORLD_WIDTH = 1280.0f;
constexpr float WORLD_HEIGHT = 720.0f;
constexpr float MAX_ANGLE = 360.0f;
// 2^14 steps over 1280 px and 2^13 over 720 px: about 1/8 pixel.
constexpr int X_BITS = 14;
constexpr int Y_BITS = 13;
constexpr int ANGLE_BITS = 9;
// A small move is sent as a signed 8-bit difference instead of the full value.
constexpr int DELTA_BITS = 8;
constexpr int DELTA_OFFSET = 128;
constexpr int SEQ_BITS = 16;
constexpr int NO_BASELINE = 0xFFFF;

uint32_t toInt(float value, float max, int bits)
{
    value = std::clamp(value, 0.0f, max);
    return static_cast<uint32_t>(std::lround(value / max * ((1u << bits) - 1)));
}

float toFloat(uint32_t value, float max, int bits)
{
    return value * max / ((1u << bits) - 1);
}

void writeFull(BitWriter& writer, const QuantizedState& state)
{
    writer.write(state.x, X_BITS);
    writer.write(state.y, Y_BITS);
    writer.write(state.angle, ANGLE_BITS);
}

QuantizedState readFull(BitReader& reader)
{
    QuantizedState state;
    state.x = reader.read(X_BITS);
    state.y = reader.read(Y_BITS);
    state.angle = reader.read(ANGLE_BITS);
    return state;
}
}

QuantizedState quantize(const EntityState& state)
{
    return {toInt(state.x, WORLD_WIDTH, X_BITS), toInt(state.y, WORLD_HEIGHT, Y_BITS),
            toInt(state.angle, MAX_ANGLE, ANGLE_BITS)};
}

EntityState dequantize(const QuantizedState& state)
{
    return {toFloat(state.x, WORLD_WIDTH, X_BITS), toFloat(state.y, WORLD_HEIGHT, Y_BITS),
            toFloat(state.angle, MAX_ANGLE, ANGLE_BITS)};
}

std::vector<uint8_t> encodeNaive(const std::vector<EntityState>& entities)
{
    std::vector<uint8_t> bytes(4 + 16 * entities.size());
    uint32_t count = static_cast<uint32_t>(entities.size());
    std::memcpy(bytes.data(), &count, 4);
    for (uint32_t id = 0; id < count; id++)
    {
        std::memcpy(&bytes[4 + 16 * id], &id, 4);
        std::memcpy(&bytes[8 + 16 * id], &entities[id], 12);
    }
    return bytes;
}

std::vector<EntityState> decodeNaive(const std::vector<uint8_t>& bytes)
{
    uint32_t count;
    std::memcpy(&count, bytes.data(), 4);
    std::vector<EntityState> entities(count);
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t id;
        std::memcpy(&id, &bytes[4 + 16 * i], 4);
        std::memcpy(&entities[id], &bytes[8 + 16 * i], 12);
    }
    return entities;
}

std::vector<uint8_t> encodeSnapshot(int seq, const View& current, bool delta,
                                    int baselineSeq, const View& baseline,
                                    const std::vector<bool>& relevant)
{
    BitWriter writer;
    writer.write(seq, SEQ_BITS);
    writer.write(delta, 1);

    if (!delta)
    {
        for (const QuantizedState& state : current)
            writeFull(writer, state);
        return writer.data();
    }

    writer.write(baselineSeq < 0 ? NO_BASELINE : baselineSeq, SEQ_BITS);
    for (size_t i = 0; i < current.size(); i++)
    {
        // 1 bit per entity: unchanged (or not relevant) entities cost nothing else.
        bool changed = relevant[i] && !(current[i] == baseline[i]);
        writer.write(changed, 1);
        if (!changed)
            continue;

        int dx = static_cast<int>(current[i].x) - static_cast<int>(baseline[i].x);
        int dy = static_cast<int>(current[i].y) - static_cast<int>(baseline[i].y);
        bool small = std::abs(dx) < DELTA_OFFSET && std::abs(dy) < DELTA_OFFSET;
        writer.write(small, 1);
        if (small)
        {
            writer.write(dx + DELTA_OFFSET, DELTA_BITS);
            writer.write(dy + DELTA_OFFSET, DELTA_BITS);
            writer.write(current[i].angle, ANGLE_BITS);
        }
        else
            writeFull(writer, current[i]);
    }
    return writer.data();
}

View decodeSnapshot(const std::vector<uint8_t>& bytes, size_t entityCount,
                    const std::map<int, View>& received, int& seq)
{
    BitReader reader(bytes);
    seq = reader.read(SEQ_BITS);
    bool delta = reader.read(1);

    View view(entityCount);
    if (!delta)
    {
        for (QuantizedState& state : view)
            state = readFull(reader);
        return view;
    }

    int baselineSeq = reader.read(SEQ_BITS);
    if (baselineSeq != NO_BASELINE)
        view = received.at(baselineSeq);

    for (QuantizedState& state : view)
    {
        if (!reader.read(1))
            continue;
        if (reader.read(1))
        {
            state.x += static_cast<int>(reader.read(DELTA_BITS)) - DELTA_OFFSET;
            state.y += static_cast<int>(reader.read(DELTA_BITS)) - DELTA_OFFSET;
            state.angle = reader.read(ANGLE_BITS);
        }
        else
            state = readFull(reader);
    }
    return view;
}
