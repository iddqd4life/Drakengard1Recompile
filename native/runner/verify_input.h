#pragma once
bool verifyEuropeElf(const char* path);
bool verifyEuropeIso(const char* path);
bool verifyFileSha256(const char* path, const char* expected);

#include <cstdint>
#include <span>
#include <string_view>
bool verifyBytesSha256(std::span<const uint8_t> bytes,std::string_view expected) noexcept;
