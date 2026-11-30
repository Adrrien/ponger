#pragma once
#include <cstdint>
#include <vector>

// CRC-32 (même polynôme que Ethernet, PNG, zip).
uint32_t crc32(const std::vector<uint8_t>& data);

// Ajoute 4 octets de CRC à la fin du paquet.
void appendChecksum(std::vector<uint8_t>& packet);

// Vérifie le CRC et l'enlève. Renvoie false si le paquet est altéré.
bool stripChecksum(std::vector<uint8_t>& packet);
