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
#include <string>

namespace
{
constexpr int TICK_RATE = 60;          // simulation steps per second
constexpr int DURATION = 10;           // simulated seconds
constexpr int CLIENTS = 4;
constexpr float VIEW_RADIUS = 300.0f;  // relevance filter: a client only sees what is near it
constexpr float WIDTH = 1280.0f;
constexpr float HEIGHT = 720.0f;
constexpr float WRONG_STATE_PX = 20.0f; // an entity shown this far from the truth is "wrong"
const EntityState CLIENT_POSITIONS[CLIENTS] = {{320, 180, 0}, {960, 180, 0}, {320, 540, 0}, {960, 540, 0}};

// Each method adds one technique to the previous one.
enum Method { NAIVE, QUANTIZED, DELTA, HUFFMAN, FILTER };
const char* METHOD_NAMES[] = {"naive", "quantized+bitpacking", "+delta", "+huffman", "+filter"};

struct Scenario
{
    const char* size;   // petit / moyen / grand
    int entities, hz;
    float loss;         // share of lost packets
    float corruption;   // share of arriving packets with one flipped bit
    bool checksum;      // CRC32 to detect (and drop) corrupted packets
};

struct Result
{
    double kbps, encodeUs, decodeUs, quantError, quantErrorMax, stateError, wrongStatesPct;
    int rejected, desyncs;
};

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

// Server side (what was sent) and client side (what was received and is displayed).
struct Client
{
    std::map<int, View> sent;       // seq -> view the client has if it receives that packet
    int lastAck = -1;               // last snapshot the client confirmed
    std::map<int, View> received;
    std::vector<EntityState> shown; // state displayed by the client
    bool ready = false;             // true once a first packet was accepted
};

// "Denoising": a value outside the world (or NaN) can only be corrupted data.
bool isPlausible(const EntityState& e)
{
    return e.x >= 0 && e.x <= WIDTH && e.y >= 0 && e.y <= HEIGHT && e.angle >= 0 && e.angle <= 360;
}

double distance(const EntityState& a, const EntityState& b)
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

double microseconds(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
}

Result run(Method method, const Scenario& s)
{
    const int n = s.entities;
    World world(n);
    std::mt19937 lossRng(7), noiseRng(13);
    std::uniform_real_distribution<float> chance(0.0f, 1.0f);
    const int sendEvery = TICK_RATE / s.hz;
    const bool delta = method >= DELTA;
    std::optional<Huffman> huffman;
    if (method >= HUFFMAN)
        huffman = trainHuffman(world, sendEvery);

    std::vector<Client> clients(CLIENTS);
    for (Client& client : clients)
        client.shown.assign(n, {0, 0, 0});

    size_t totalBytes = 0;
    int sentPackets = 0, decodedPackets = 0, rejected = 0, desyncs = 0;
    long quantCount = 0, stateCount = 0, wrongStates = 0;
    double encodeTime = 0, decodeTime = 0, quantSum = 0, quantMax = 0, stateSum = 0;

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
            std::vector<bool> relevant(n, true);
            if (method == FILTER)
                for (int i = 0; i < n; i++)
                    relevant[i] = distance(world.entities[i], CLIENT_POSITIONS[c]) <= VIEW_RADIUS;

            // Delta against the last snapshot the client confirmed (zeros if none yet).
            View baseline = client.lastAck >= 0 ? client.sent[client.lastAck] : View(n);
            View expected = current;
            for (int i = 0; i < n; i++)
                if (!relevant[i])
                    expected[i] = baseline[i];

            // Error introduced by quantization alone (0 for the naive method).
            if (method != NAIVE)
                for (int i = 0; i < n; i++)
                {
                    double error = distance(dequantize(current[i]), world.entities[i]);
                    quantSum += error;
                    quantMax = std::max(quantMax, error);
                    quantCount++;
                }

            // --- Server: compress ---
            auto start = std::chrono::steady_clock::now();
            std::vector<uint8_t> packet = method == NAIVE
                ? encodeNaive(world.entities)
                : encodeSnapshot(seq, current, delta, client.lastAck, baseline, relevant);
            if (huffman)
                packet = huffman->encode(packet);
            if (s.checksum)
                appendChecksum(packet);
            encodeTime += microseconds(start);
            totalBytes += packet.size();
            sentPackets++;
            if (delta)
                client.sent[seq] = expected;

            // --- Network: lost packets and altered data ---
            bool lost = chance(lossRng) < s.loss;
            if (!lost)
            {
                if (chance(noiseRng) < s.corruption)
                {
                    size_t bit = noiseRng() % (packet.size() * 8);
                    packet[bit / 8] ^= 1 << (bit % 8);
                }

                // --- Client: check and decompress ---
                start = std::chrono::steady_clock::now();
                bool ok = !s.checksum || stripChecksum(packet);
                std::vector<EntityState> decoded;
                int receivedSeq = seq;
                if (ok && method == NAIVE)
                    ok = decodeNaive(packet, n, decoded);
                else if (ok)
                {
                    if (huffman)
                        packet = huffman->decode(packet);
                    View view;
                    ok = decodeSnapshot(packet, n, client.received, receivedSeq, view);
                    if (ok)
                    {
                        if (delta)
                            client.received[receivedSeq] = view;
                        if (!(view == expected))
                            desyncs++; // the client does not have what the server thinks
                        for (const QuantizedState& q : view)
                            decoded.push_back(dequantize(q));
                    }
                }
                decodeTime += microseconds(start);
                decodedPackets++;

                if (!ok)
                    rejected++; // dropped like a lost packet: no ack
                else
                {
                    for (int i = 0; i < n; i++)
                        if (relevant[i] && isPlausible(decoded[i]))
                            client.shown[i] = decoded[i];
                    client.ready = true;

                    // The client acknowledges the snapshot it read; the ack can be lost too.
                    if (chance(lossRng) >= s.loss && receivedSeq > client.lastAck && client.sent.count(receivedSeq))
                        client.lastAck = receivedSeq;
                }
            }

            // Old snapshots can no longer be used as baselines.
            client.sent.erase(client.sent.begin(), client.sent.lower_bound(client.lastAck));
            client.received.erase(client.received.begin(), client.received.lower_bound(seq - 60));
            if (client.lastAck >= 0 && seq - client.lastAck >= 60)
                client.lastAck = -1;

            // Compare the state shown by the client with the real state of the server.
            if (client.ready)
                for (int i = 0; i < n; i++)
                {
                    if (!relevant[i])
                        continue;
                    double error = distance(client.shown[i], world.entities[i]);
                    stateSum += error;
                    stateCount++;
                    if (error > WRONG_STATE_PX)
                        wrongStates++;
                }
        }
    }

    return {totalBytes * 8.0 / DURATION / 1000.0 / CLIENTS,
            encodeTime / sentPackets,
            decodeTime / std::max(decodedPackets, 1),
            quantSum / std::max(quantCount, 1L),
            quantMax,
            stateSum / std::max(stateCount, 1L),
            100.0 * wrongStates / std::max(stateCount, 1L),
            rejected,
            desyncs};
}

struct Row
{
    Scenario scenario;
    int method;
    Result result;
};

// For each problem size, the best method for each criterion.
void printBestBySize(const std::vector<Row>& rows)
{
    std::printf("=== Meilleur algorithme par taille de probleme (30 Hz, 5 %% de perte) ===\n");
    std::printf("%-6s %-24s %-24s %-24s\n", "taille", "bande passante", "rapidite (enc+dec)", "robuste (bit altere)");
    for (const char* size : {"petit", "moyen", "grand"})
    {
        const Row* lightest = nullptr;
        const Row* fastest = nullptr;
        const Row* robust = nullptr;
        for (const Row& row : rows)
        {
            const Scenario& s = row.scenario;
            if (std::string(s.size) != size || s.hz != 30 || s.loss != 0.05f)
                continue;
            const Result& r = row.result;
            if (s.corruption == 0)
            {
                if (!lightest || r.kbps < lightest->result.kbps)
                    lightest = &row;
                if (!fastest || r.encodeUs + r.decodeUs < fastest->result.encodeUs + fastest->result.decodeUs)
                    fastest = &row;
            }
            else if (!s.checksum && (!robust || r.wrongStatesPct < robust->result.wrongStatesPct))
                robust = &row;
        }
        std::printf("%-6s %-24s %-24s %-24s\n", size,
                    lightest ? METHOD_NAMES[lightest->method] : "-",
                    fastest ? METHOD_NAMES[fastest->method] : "-",
                    robust ? METHOD_NAMES[robust->method] : "-");
    }
}
}

void runBenchmark()
{
    // Reference: 30 Hz, 5% loss. Small / medium / large problem = 10 / 100 / 1000 entities.
    std::vector<Scenario> scenarios = {
        {"petit", 10, 30, 0.05f, 0, false}, {"moyen", 100, 30, 0.05f, 0, false}, {"grand", 1000, 30, 0.05f, 0, false},
        // Send frequency and packet loss (medium size).
        {"moyen", 100, 10, 0.05f, 0, false}, {"moyen", 100, 20, 0.05f, 0, false}, {"moyen", 100, 60, 0.05f, 0, false},
        {"moyen", 100, 30, 0.0f, 0, false}, {"moyen", 100, 30, 0.2f, 0, false},
        // Altered data: 2% of the packets have one flipped bit, without then with a checksum.
        {"petit", 10, 30, 0.05f, 0.02f, false}, {"petit", 10, 30, 0.05f, 0.02f, true},
        {"moyen", 100, 30, 0.05f, 0.02f, false}, {"moyen", 100, 30, 0.05f, 0.02f, true},
        {"grand", 1000, 30, 0.05f, 0.02f, false}, {"grand", 1000, 30, 0.05f, 0.02f, true},
    };

    std::ofstream csv("benchmark.csv");
    csv << "size,method,entities,hz,loss,corruption,checksum,kbps_per_client,encode_us,decode_us,"
           "quant_error_px,quant_error_max_px,state_error_px,wrong_states_pct,rejected,desyncs\n";
    std::printf("%-5s %-21s %5s %3s %4s %4s %3s %9s %8s %8s %8s %9s %7s %6s %6s\n", "size", "method", "N", "Hz",
                "loss", "bit", "crc", "kbit/s", "enc us", "dec us", "quant", "etat err", "faux%", "rejet", "desync");

    std::vector<Row> rows;
    for (const Scenario& s : scenarios)
    {
        for (int m = NAIVE; m <= FILTER; m++)
        {
            Result r = run(static_cast<Method>(m), s);
            rows.push_back({s, m, r});
            std::printf("%-5s %-21s %5d %3d %3.0f%% %3.0f%% %3s %9.1f %8.1f %8.1f %8.4f %9.2f %7.2f %6d %6d\n",
                        s.size, METHOD_NAMES[m], s.entities, s.hz, s.loss * 100, s.corruption * 100,
                        s.checksum ? "oui" : "non", r.kbps, r.encodeUs, r.decodeUs, r.quantError, r.stateError,
                        r.wrongStatesPct, r.rejected, r.desyncs);
            csv << s.size << ',' << METHOD_NAMES[m] << ',' << s.entities << ',' << s.hz << ',' << s.loss << ','
                << s.corruption << ',' << s.checksum << ',' << r.kbps << ',' << r.encodeUs << ',' << r.decodeUs
                << ',' << r.quantError << ',' << r.quantErrorMax << ',' << r.stateError << ','
                << r.wrongStatesPct << ',' << r.rejected << ',' << r.desyncs << '\n';
        }
        std::printf("\n");
    }
    printBestBySize(rows);
    std::printf("\nResultats ecrits dans benchmark.csv\n");
}
