#include "Scoreboard.hpp"

#include <algorithm>

namespace
{
constexpr int VERSION_BITS = 16;
constexpr int COUNT_BITS = 8;
constexpr int ID_BITS = 8;
constexpr int NAME_LENGTH_BITS = 5;
constexpr int CHAR_BITS = 7;
constexpr int SCORE_BITS = 16;
}

ScoreEntry* Scoreboard::find(uint8_t playerId)
{
    auto it = std::lower_bound(entries.begin(), entries.end(), playerId,
        [](const ScoreEntry& e, uint8_t id) { return e.playerId < id; });
    return (it != entries.end() && it->playerId == playerId) ? &*it : nullptr;
}

const ScoreEntry* Scoreboard::find(uint8_t playerId) const
{
    return const_cast<Scoreboard*>(this)->find(playerId);
}

void Scoreboard::touch()
{
    ++version;
}

std::string Scoreboard::sanitizeName(const std::string& name)
{
    std::string result = name.substr(0, MAX_NAME_LENGTH);
    for (char& c : result)
    {
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 32 || uc > 126)
            c = '?';
    }
    return result;
}

void Scoreboard::writeName(BitWriter& writer, const std::string& name)
{
    writer.write(static_cast<uint32_t>(name.size()), NAME_LENGTH_BITS);
    for (char c : name)
        writer.write(static_cast<uint32_t>(c), CHAR_BITS);
}

std::string Scoreboard::readName(BitReader& reader)
{
    uint32_t length = reader.read(NAME_LENGTH_BITS);
    std::string name;
    name.reserve(length);
    for (uint32_t i = 0; i < length; ++i)
        name.push_back(static_cast<char>(reader.read(CHAR_BITS)));
    return name;
}

bool Scoreboard::addPlayer(uint8_t playerId, const std::string& name)
{
    if (find(playerId) || entries.size() >= MAX_PLAYERS)
        return false;

    ScoreEntry entry{playerId, sanitizeName(name), 0};
    auto it = std::lower_bound(entries.begin(), entries.end(), playerId,
        [](const ScoreEntry& e, uint8_t id) { return e.playerId < id; });
    entries.insert(it, entry);
    touch();
    return true;
}

bool Scoreboard::removePlayer(uint8_t playerId)
{
    auto it = std::find_if(entries.begin(), entries.end(),
        [playerId](const ScoreEntry& e) { return e.playerId == playerId; });
    if (it == entries.end())
        return false;
    entries.erase(it);
    touch();
    return true;
}

bool Scoreboard::addPoints(uint8_t playerId, int points)
{
    ScoreEntry* entry = find(playerId);
    if (!entry)
        return false;
    int newScore = std::clamp(static_cast<int>(entry->score) + points, 0, 0xFFFF);
    return setScore(playerId, static_cast<uint16_t>(newScore));
}

bool Scoreboard::setScore(uint8_t playerId, uint16_t score)
{
    ScoreEntry* entry = find(playerId);
    if (!entry)
        return false;
    if (entry->score != score)
    {
        entry->score = score;
        touch();
    }
    return true;
}

void Scoreboard::resetScores()
{
    bool changed = false;
    for (ScoreEntry& entry : entries)
    {
        changed = changed || entry.score != 0;
        entry.score = 0;
    }
    if (changed)
        touch();
}

void Scoreboard::clear()
{
    if (!entries.empty())
    {
        entries.clear();
        touch();
    }
}

std::optional<uint16_t> Scoreboard::getScore(uint8_t playerId) const
{
    const ScoreEntry* entry = find(playerId);
    if (!entry)
        return std::nullopt;
    return entry->score;
}

const std::vector<ScoreEntry>& Scoreboard::getEntries() const
{
    return entries;
}

std::vector<ScoreEntry> Scoreboard::getRanking() const
{
    std::vector<ScoreEntry> ranking = entries;
    std::stable_sort(ranking.begin(), ranking.end(),
        [](const ScoreEntry& a, const ScoreEntry& b) { return a.score > b.score; });
    return ranking;
}

uint16_t Scoreboard::getVersion() const
{
    return version;
}

void Scoreboard::serializeFull(BitWriter& writer) const
{
    writer.writeBool(false);
    writer.write(version, VERSION_BITS);
    writer.write(static_cast<uint32_t>(entries.size()), COUNT_BITS);
    for (const ScoreEntry& entry : entries)
    {
        writer.write(entry.playerId, ID_BITS);
        writeName(writer, entry.name);
        writer.write(entry.score, SCORE_BITS);
    }
}

void Scoreboard::serializeDelta(BitWriter& writer, const Scoreboard& baseline) const
{
    writer.writeBool(true);
    writer.write(version, VERSION_BITS);
    writer.write(baseline.version, VERSION_BITS);
    writer.write(static_cast<uint32_t>(entries.size()), COUNT_BITS);
    for (const ScoreEntry& entry : entries)
    {
        writer.write(entry.playerId, ID_BITS);
        const ScoreEntry* previous = baseline.find(entry.playerId);
        bool nameSent = !previous || previous->name != entry.name;
        bool changed = nameSent || previous->score != entry.score;
        writer.writeBool(changed);
        if (!changed)
            continue;
        writer.writeBool(nameSent);
        if (nameSent)
            writeName(writer, entry.name);
        writer.write(entry.score, SCORE_BITS);
    }
}

bool Scoreboard::deserialize(BitReader& reader, const Scoreboard* baseline)
{
    bool isDelta = reader.readBool();
    uint16_t newVersion = static_cast<uint16_t>(reader.read(VERSION_BITS));

    if (isDelta)
    {
        uint16_t baselineVersion = static_cast<uint16_t>(reader.read(VERSION_BITS));
        if (!baseline || baseline->version != baselineVersion)
            return false;
    }

    uint32_t count = reader.read(COUNT_BITS);
    if (reader.hasOverflowed())
        return false;

    std::vector<ScoreEntry> decoded;
    decoded.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        ScoreEntry entry{};
        entry.playerId = static_cast<uint8_t>(reader.read(ID_BITS));

        if (!isDelta)
        {
            entry.name = readName(reader);
            entry.score = static_cast<uint16_t>(reader.read(SCORE_BITS));
        }
        else
        {
            const ScoreEntry* previous = baseline->find(entry.playerId);
            bool changed = reader.readBool();
            if (!changed)
            {
                if (!previous)
                    return false;
                entry = *previous;
            }
            else
            {
                bool nameSent = reader.readBool();
                if (nameSent)
                    entry.name = readName(reader);
                else if (previous)
                    entry.name = previous->name;
                else
                    return false;
                entry.score = static_cast<uint16_t>(reader.read(SCORE_BITS));
            }
        }

        if (reader.hasOverflowed())
            return false;
        if (!decoded.empty() && decoded.back().playerId >= entry.playerId)
            return false;
        decoded.push_back(std::move(entry));
    }

    entries = std::move(decoded);
    version = newVersion;
    return true;
}

bool Scoreboard::operator==(const Scoreboard& other) const
{
    if (version != other.version || entries.size() != other.entries.size())
        return false;
    for (size_t i = 0; i < entries.size(); ++i)
    {
        const ScoreEntry& a = entries[i];
        const ScoreEntry& b = other.entries[i];
        if (a.playerId != b.playerId || a.name != b.name || a.score != b.score)
            return false;
    }
    return true;
}

bool Scoreboard::operator!=(const Scoreboard& other) const
{
    return !(*this == other);
}
