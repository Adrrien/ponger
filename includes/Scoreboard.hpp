#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "network/BitStream.hpp"

struct ScoreEntry
{
    uint8_t playerId;
    std::string name;
    uint16_t score;
};

// Game scoreboard state, independent from rendering so it can live on the server.
//
// Wire format (bit-packed, LSB-first):
//   isDelta:1 | version:16 | [baselineVersion:16 if delta] | count:8 | entries...
//   full entry : id:8 | nameLength:5 | name:7*len | score:16
//   delta entry: id:8 | changed:1 | [nameSent:1 | [nameLength:5 | name] | score:16 if changed]
// Players absent from the entry list are considered removed.
class Scoreboard
{
public:
    static constexpr size_t MAX_PLAYERS = 255;
    static constexpr size_t MAX_NAME_LENGTH = 31;

private:
    std::vector<ScoreEntry> entries; // kept sorted by playerId
    uint16_t version = 0;

    ScoreEntry* find(uint8_t playerId);
    const ScoreEntry* find(uint8_t playerId) const;
    void touch();

    static std::string sanitizeName(const std::string& name);
    static void writeName(BitWriter& writer, const std::string& name);
    static std::string readName(BitReader& reader);

public:
    bool addPlayer(uint8_t playerId, const std::string& name);
    bool removePlayer(uint8_t playerId);
    bool addPoints(uint8_t playerId, int points);
    bool setScore(uint8_t playerId, uint16_t score);
    void resetScores();
    void clear();

    std::optional<uint16_t> getScore(uint8_t playerId) const;
    const std::vector<ScoreEntry>& getEntries() const;
    // Entries sorted by score (descending), ties broken by playerId.
    std::vector<ScoreEntry> getRanking() const;
    uint16_t getVersion() const;

    void serializeFull(BitWriter& writer) const;
    // Only sends what changed relative to `baseline` (the last state acked by the client).
    void serializeDelta(BitWriter& writer, const Scoreboard& baseline) const;
    // Applies a full or delta packet. Returns false (and leaves the state untouched) if the
    // packet is corrupted or if it is a delta whose baseline is missing / does not match:
    // the client must then wait for (or request) a full snapshot.
    bool deserialize(BitReader& reader, const Scoreboard* baseline = nullptr);

    bool operator==(const Scoreboard& other) const;
    bool operator!=(const Scoreboard& other) const;
};
