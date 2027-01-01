#include "verify_input.h"
#if __has_include("../../work/fingerprints.h")
#include "../../work/fingerprints.h"
#else
// Synthetic builds can compile without private inputs. Verification fails closed.
inline constexpr char LocalElfSha256[] = "";
inline constexpr char LocalIsoSha256[] = "";
inline constexpr char LocalBiosSha256[] = "";
#endif
#include <array>
#include <fstream>
#include <string>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>

namespace {
struct HashHandles {
    BCRYPT_ALG_HANDLE algorithm{};
    BCRYPT_HASH_HANDLE hash{};
    ~HashHandles() {
        if (hash) BCryptDestroyHash(hash);
        if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    }
};
}
#else
#include <openssl/evp.h>
#endif

static bool verifyHash(const char* path, const char* expected) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    std::array<unsigned char, 65536> buffer{};
    std::array<unsigned char, 32> digest{};
#ifdef _WIN32
    HashHandles handles;
    if (BCryptOpenAlgorithmProvider(&handles.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        return false;
    if (BCryptCreateHash(handles.algorithm, &handles.hash, nullptr, 0, nullptr, 0, 0) < 0)
        return false;
    while (stream) {
        stream.read(reinterpret_cast<char*>(buffer.data()), buffer.size());
        auto size = static_cast<ULONG>(stream.gcount());
        if (size && BCryptHashData(handles.hash, buffer.data(), size, 0) < 0) return false;
    }
    if (!stream.eof()) return false;
    if (BCryptFinishHash(handles.hash, digest.data(), static_cast<ULONG>(digest.size()), 0) < 0)
        return false;
#else
    struct DigestHandle {
        EVP_MD_CTX* context{EVP_MD_CTX_new()};
        ~DigestHandle() { if (context) EVP_MD_CTX_free(context); }
    } handles;
    if (!handles.context || EVP_DigestInit_ex(handles.context, EVP_sha256(), nullptr) != 1)
        return false;
    while (stream) {
        stream.read(reinterpret_cast<char*>(buffer.data()), buffer.size());
        const auto size = stream.gcount();
        if (size > 0 && EVP_DigestUpdate(handles.context, buffer.data(),
                                        static_cast<size_t>(size)) != 1) return false;
    }
    if (!stream.eof()) return false;
    unsigned length{};
    if (EVP_DigestFinal_ex(handles.context, digest.data(), &length) != 1 ||
        length != digest.size()) return false;
#endif
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    for (unsigned char byte : digest) {
        result += hex[byte >> 4];
        result += hex[byte & 15];
    }
    return result == expected;
}

bool verifyFileSha256(const char* path, const char* expected) {
    if (!path || !expected) return false;
    const std::string hash(expected);
    if (hash.size() != 64 || hash.find_first_not_of("0123456789abcdef") != std::string::npos) return false;
    return verifyHash(path, expected);
}

bool verifyEuropeElf(const char* path) {
    return verifyHash(path, LocalElfSha256);
}

bool verifyEuropeIso(const char* path) {
    return verifyHash(path, LocalIsoSha256);
}

// SHA-256 of exact bytes already read into an immutable native resource.
bool verifyBytesSha256(std::span<const uint8_t> bytes,std::string_view expected) noexcept {
    if(expected.size()!=64||bytes.empty()||bytes.size()>64u*1024u*1024u)return false;
    std::array<uint8_t,32> digest{};
#ifdef _WIN32
    HashHandles h;
    if(BCryptOpenAlgorithmProvider(&h.algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0||BCryptCreateHash(h.algorithm,&h.hash,nullptr,0,nullptr,0,0)<0||BCryptHashData(h.hash,const_cast<PUCHAR>(bytes.data()),static_cast<ULONG>(bytes.size()),0)<0||BCryptFinishHash(h.hash,digest.data(),32,0)<0)return false;
#else
    unsigned n=0;if(EVP_Digest(bytes.data(),bytes.size(),digest.data(),&n,EVP_sha256(),nullptr)!=1||n!=32)return false;
#endif
    constexpr char hex[]="0123456789abcdef";for(size_t i=0;i<digest.size();++i)if(expected[2*i]!=hex[digest[i]>>4]||expected[2*i+1]!=hex[digest[i]&15])return false;return true;
}
