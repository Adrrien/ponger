#include "compression/Benchmark.hpp"
#include "compression/Checksum.hpp"
#include "compression/Huffman.hpp"
#include "compression/Snapshot.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <optional>
#include <random>

namespace
{
constexpr int TICK_RATE = 60;          // simulation steps per second
constexpr int DURATION = 10;           // simulated seconds
constexpr int CLIENTS = 4;
constexpr float VIEW_RADIUS = 300.0f;  // relevance filter: a client only sees what is near it
constexpr float WIDTH = 1280.0f;
constexpr float HEIGHT = 720.0f;
const EntityState CLIENT_POSITIONS[CLIENTS] = {{320, 180, 0}, {960, 180, 0}, {320, 540, 0}, {960, 540, 0}};

// Each method adds one technique to the previous one.
enum Method { NAIVE, QUANTIZED, DELTA, HUFFMAN, FILTER };
const char* METHOD_NAMES[] = {"naive", "quantized+bitpacking", "+delta", "+huffman", "+filter"};

// Entities in a 1280x720 world: half of them move and bounce, the others stand still.
struct World
{
    std::vector<EntityState> entities;
    std::vector<EntityState> speeds;

    World(int count)
    {
        std::mt19937 rng(42);
        std::uniform_real_distribution<float> random(0.0f, 1.0f);
        for (int i = 0; i < count; i++)
        {
            entities.push_back({random(rng) * WIDTH, random(rng) * HEIGHT, random(rng) * 360.0f});
            float speed = (i % 2 == 0) ? 0.5f + random(rng) * 2.5f : 0.0f;
            float direction = random(rng) * 6.2832f;
            float spin = (i % 2 == 0) ? random(rng) * 6.0f - 3.0f : 0.0f;
            speeds.push_back({speed * std::cos(direction), speed * std::sin(direction), spin});
        }
    }

    void step()
    {
        for (size_t i = 0; i < entities.size(); i++)
        {
            EntityState& e = entities[i];
            EntityState& v = speeds[i];
            e.x += v.x;
            e.y += v.y;
            if (e.x < 0 || e.x > WIDTH)
                v.x = -v.x;
            if (e.y < 0 || e.y > HEIGHT)
                v.y = -v.y;
            e.x = std::clamp(e.x, 0.0f, WIDTH);
            e.y = std::clamp(e.y, 0.0f, HEIGHT);
            e.angle = std::fmod(e.angle + v.angle + 360.0f, 360.0f);
        }
    }

    View quantized() const
    {
        View view;
        for (const EntityState& e : entities)
            view.push_back(quantize(e));
        return view;
    }
};

// Byte frequencies of delta snapshots recorded once; server and client share this table.
Huffman trainHuffman(World world, int sendEvery)
{
    std::array<uint64_t, 256> frequencies{};
    std::vector<bool> all(world.entities.size(), true);
    View previous = world.quantized();
    for (int i = 0; i < 60; i++)
    {
        for (int t = 0; t < sendEvery; t++)
            world.step();
        View current = world.quantized();
        for (uint8_t byte : encodeSnapshot(0, current, true, 0, previous, all))
            frequencies[byte]++;
        previous = current;
    }
    return Huffman(frequencies);
}

struct Result
{
    double kbpsPerClient, encodeUs, decodeUs, meanError, maxError;
    int desyncs;
    int rejected;  // packets refused by the checksum or by the decoder
};

// Server state for one client (what was sent) and the client's own state (what was received).
struct Client
{
    std::map<int, View> sent;      // seq -> view the client has if it receives that packet
    int lastAck = -1;              // last snapshot the client confirmed
    std::map<int, View> received;
};

double microseconds(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
}

// corrupt: fraction of received packets where one random bit is flipped.
// checksum: if true, the server adds a CRC-32 and the client drops packets that fail it.
Result run(Method method, int entityCount, int hz, float lossRate, float corruptRate, bool checksum)
{
    World world(entityCount);
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> chance(0.0f, 1.0f);
    std::mt19937 corruptRng(99);
    const int sendEvery = TICK_RATE / hz;
    const bool delta = method >= DELTA;
    std::optional<Huffman> huffman;
    if (method >= HUFFMAN)
        huffman = trainHuffman(world, sendEvery);

    std::vector<Client> clients(CLIENTS);
    size_t totalBytes = 0;
    int sentPackets = 0, receivedPackets = 0, desyncs = 0, rejected = 0;
    double encodeTime = 0, decodeTime = 0, errorSum = 0, maxError = 0;
    long errorCount = 0;

    for (int tick = 1, seq = 0; tick <= TICK_RATE * DURATION; tick++)
    {
        world.step();
        if (tick % sendEvery != 0)
            continue;
        seq++;
        View current = world.quantized();

        for (int c = 0; c < CLIENTS; c++)
        {
            Client& client = clients[c];
            std::vector<bool> relevant(entityCount, true);
            if (method == FILTER)
                for (int i = 0; i < entityCount; i++)
                    relevant[i] = std::hypot(world.entities[i].x - CLIENT_POSITIONS[c].x,
                                             world.entities[i].y - CLIENT_POSITIONS[c].y) <= VIEW_RADIUS;

            // Delta against the last snapshot the client confirmed (zeros if none yet).
            View baseline = client.lastAck >= 0 ? client.sent[client.lastAck] : View(entityCount);
            View expected = current;
            for (int i = 0; i < entityCount; i++)
                if (!relevant[i])
                    expected[i] = baseline[i];

            // --- Server: compress ---
            auto start = std::chrono::steady_clock::now();
            std::vector<uint8_t> packet = method == NAIVE
                ? encodeNaive(world.entities)
                : encodeSnapshot(seq, current, delta, client.lastAck, baseline, relevant);
            if (huffman)
                packet = huffman->encode(packet);
            if (checksum)
                appendChecksum(packet);
            encodeTime += microseconds(start);
            totalBytes += packet.size();
            sentPackets++;
            if (delta)
                client.sent[seq] = expected;

            // --- Network: simulated packet loss ---
            if (chance(rng) < lossRate)
                continue;

            // --- Network: simulated corruption (one bit flipped) ---
            if (corruptRate > 0 && !packet.empty())
            {
                std::uniform_real_distribution<float> corruptChance(0.0f, 1.0f);
                if (corruptChance(corruptRng) < corruptRate)
                {
                    std::uniform_int_distribution<size_t> bit(0, packet.size() * 8 - 1);
                    size_t index = bit(corruptRng);
                    packet[index / 8] ^= static_cast<uint8_t>(0x80 >> (index % 8));
                }
            }

            // --- Client: decompress ---
            start = std::chrono::steady_clock::now();
            bool valid = true;
            if (checksum)
                valid = stripChecksum(packet);

            std::vector<EntityState> decoded;
            View view;
            int receivedSeq = -1;
            if (valid)
            {
                if (method == NAIVE)
                    valid = decodeNaive(packet, decoded);
                else
                {
                    if (huffman)
                        packet = huffman->decode(packet);
                    valid = decodeSnapshot(packet, entityCount, client.received, receivedSeq, view);
                }
            }
            decodeTime += microseconds(start);

            if (!valid)
            {
                // Refused: the client does not acknowledge it, so the server keeps the old baseline.
                rejected++;
                continue;
            }

            if (method != NAIVE)
            {
                if (delta)
                    client.received[receivedSeq] = view;
                for (const QuantizedState& q : view)
                    decoded.push_back(dequantize(q));
                if (!(view == expected))
                    desyncs++;
            }
            receivedPackets++;

            // Quantization error on the entities this client should see.
            for (int i = 0; i < entityCount; i++)
            {
                if (!relevant[i])
                    continue;
                double error = std::hypot(decoded[i].x - world.entities[i].x, decoded[i].y - world.entities[i].y);
                errorSum += error;
                maxError = std::max(maxError, error);
                errorCount++;
            }

            // The client acknowledges the snapshot; the ack can be lost too.
            if (chance(rng) >= lossRate)
                client.lastAck = seq;

            // Old snapshots can no longer be used as baselines.
            client.sent.erase(client.sent.begin(), client.sent.lower_bound(client.lastAck));
            client.received.erase(client.received.begin(), client.received.lower_bound(seq - 60));
            if (client.lastAck >= 0 && seq - client.lastAck >= 60)
                client.lastAck = -1;
        }
    }

    return {totalBytes * 8.0 / DURATION / 1000.0 / CLIENTS,
            encodeTime / sentPackets,
            decodeTime / std::max(receivedPackets + rejected, 1),
            errorSum / std::max(errorCount, 1L),
            maxError,
            desyncs,
            rejected};
}
}

void runBenchmark()
{
    struct Scenario
    {
        int entities, hz;
        float loss, corrupt;
        bool checksum;
    };
    // Change one parameter at a time; the reference is 100 entities, 30 Hz, 5% loss, no corruption.
    std::vector<Scenario> scenarios = {
        // Without corruption, without checksum (as before)
        {10, 30, 0.05f, 0.0f, false}, {100, 30, 0.05f, 0.0f, false}, {1000, 30, 0.05f, 0.0f, false},
        {100, 10, 0.05f, 0.0f, false}, {100, 20, 0.05f, 0.0f, false}, {100, 60, 0.05f, 0.0f, false},
        {100, 30, 0.0f, 0.0f, false}, {100, 30, 0.2f, 0.0f, false},
        // Checksum cost when nothing is corrupted
        {100, 30, 0.05f, 0.0f, true},
        // Corruption: 5% of received packets get one flipped bit, small (S), medium (M), large (L)
        {10, 30, 0.05f, 0.05f, false},   {100, 30, 0.05f, 0.05f, false},   {1000, 30, 0.05f, 0.05f, false},
        {10, 30, 0.05f, 0.05f, true},    {100, 30, 0.05f, 0.05f, true},    {1000, 30, 0.05f, 0.05f, true},
    };

    std::ofstream csv("benchmark.csv");
    csv << "method,entities,hz,loss,corrupt,checksum,kbps_per_client,encode_us,decode_us,"
           "mean_error_px,max_error_px,desyncs,rejected\n";
    std::printf("%-22s %6s %4s %5s %5s %4s %11s %9s %9s %9s %10s %7s %8s\n", "method", "N", "Hz", "loss",
                "corr", "crc", "kbit/s/cli", "enc (us)", "dec (us)", "err moy", "err max", "desync", "rejet");

    for (const Scenario& s : scenarios)
    {
        for (int m = NAIVE; m <= FILTER; m++)
        {
            Result r = run(static_cast<Method>(m), s.entities, s.hz, s.loss, s.corrupt, s.checksum);
            std::printf("%-22s %6d %4d %4.0f%% %4.0f%% %4s %11.1f %9.1f %9.1f %9.4f %10.4f %7d %8d\n", METHOD_NAMES[m],
                        s.entities, s.hz, s.loss * 100, s.corrupt * 100, s.checksum ? "on" : "off",
                        r.kbpsPerClient, r.encodeUs, r.decodeUs, r.meanError, r.maxError, r.desyncs, r.rejected);
            csv << METHOD_NAMES[m] << ',' << s.entities << ',' << s.hz << ',' << s.loss << ',' << s.corrupt << ','
                << (s.checksum ? 1 : 0) << ',' << r.kbpsPerClient << ',' << r.encodeUs << ',' << r.decodeUs << ','
                << r.meanError << ',' << r.maxError << ',' << r.desyncs << ',' << r.rejected << '\n';
        }
        std::printf("\n");
    }
    std::printf("Resultats ecrits dans benchmark.csv\n");
}
