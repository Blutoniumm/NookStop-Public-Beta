// NookStop's ACNH save cryptography primitives.
// The algorithms are implemented from their published specifications and
// ACNH file-format research; AES-CTR is provided by the existing libnx API.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <switch.h>

namespace nookstop_save_crypto {

class SeadRandom {
public:
    explicit SeadRandom(uint32_t seed) {
        state_[0] = seedStep(seed, 1);
        state_[1] = seedStep(state_[0], 2);
        state_[2] = seedStep(state_[1], 3);
        state_[3] = seedStep(state_[2], 4);
    }

    uint32_t next32() {
        uint32_t t = state_[0];
        state_[0] = state_[1];
        state_[1] = state_[2];
        state_[2] = state_[3];
        t ^= t << 11;
        t ^= t >> 8;
        state_[3] = t ^ state_[3] ^ (state_[3] >> 19);
        return state_[3];
    }

    // SEAD's u64 generator advances the four-word state once and combines
    // both words produced by that transition. It is NOT two consecutive
    // u32 calls; save-header key derivation skips use this exact u64 path.
    uint64_t next64() {
        uint32_t a = state_[0] ^ (state_[0] << 11);
        uint32_t b = state_[1];
        uint32_t c = state_[3];
        state_[0] = state_[2];
        state_[1] = c;
        b ^= b << 11;
        a ^= (a >> 8) ^ c;
        c = a ^ (c >> 19);
        a = b ^ (b >> 8) ^ c ^ (a >> 19);
        state_[2] = c;
        state_[3] = a;
        return (static_cast<uint64_t>(c) << 32) | a;
    }

private:
    uint32_t state_[4]{};

    static uint32_t seedStep(uint32_t value, uint32_t add) {
        return (0x6C078965u * (value ^ (value >> 30))) + add;
    }
};

inline uint32_t readLe32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

inline uint16_t readLe16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) |
           static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

inline void writeLe32(uint8_t* p, uint32_t value) {
    p[0] = static_cast<uint8_t>(value);
    p[1] = static_cast<uint8_t>(value >> 8);
    p[2] = static_cast<uint8_t>(value >> 16);
    p[3] = static_cast<uint8_t>(value >> 24);
}

// Reproduce ACNH's 128-entry header-table key/IV derivation.
inline bool deriveParam(const uint8_t* header, unsigned index,
                        uint8_t* output, size_t outputSize) {
    if (!header || !output || index > 126 || outputSize > 256) return false;
    const uint8_t* table = header + 0x100;
    uint32_t words[128];
    for (unsigned i = 0; i < 128; ++i) words[i] = readLe32(table + i * 4);

    const uint32_t seedIndex = words[index] & 0x7Fu;
    const uint32_t skipIndex = words[index + 1] & 0x7Fu;
    const uint32_t seed = words[seedIndex];
    const uint32_t skipCount = (words[skipIndex] & 0xFu) + 1u;

    SeadRandom random(seed);
    for (uint32_t i = 0; i < skipCount; ++i) (void)random.next64();
    for (size_t i = 0; i < outputSize; ++i)
        output[i] = static_cast<uint8_t>(random.next32() >> 24);
    return true;
}


inline uint32_t rotateLeft32(uint32_t value, unsigned count) {
    count &= 31u;
    return count ? (value << count) | (value >> (32u - count)) : value;
}

inline uint32_t rotateRight32(uint32_t value, unsigned count) {
    count &= 31u;
    return count ? (value >> count) | (value << (32u - count)) : value;
}

// ACNH EncryptedInt32 fields use a reversible rotate/add transform and a
// one-byte checksum over the encoded word.
inline uint32_t decodeEncryptedInt(uint32_t encoded, uint8_t shift, uint16_t adjust) {
    return rotateRight32(encoded, static_cast<unsigned>(shift) + 3u) +
           0x80E32B11u - static_cast<uint32_t>(adjust);
}

inline uint32_t encodeEncryptedInt(uint32_t value, uint8_t shift, uint16_t adjust) {
    return rotateLeft32(value + static_cast<uint32_t>(adjust) - 0x80E32B11u,
                        static_cast<unsigned>(shift) + 3u);
}

inline uint8_t encryptedIntChecksum(uint32_t encoded) {
    const uint32_t sum = (encoded & 0xFFu) + ((encoded >> 8) & 0xFFu) +
                         ((encoded >> 16) & 0xFFu) + ((encoded >> 24) & 0xFFu);
    return static_cast<uint8_t>(sum - 0x2Du);
}

// ACNH uses AES-128-CTR with a 96-bit fixed prefix and a 32-bit
// big-endian counter in the final four bytes. The counter wraps within those
// four bytes; it must not carry into the prefix. Use libnx's AES block
// primitive and implement this small CTR mode locally to preserve that rule.
using ProgressFn = void (*)(size_t done, size_t total);

inline void incrementCtr32(uint8_t counter[16]) {
    uint32_t value = (static_cast<uint32_t>(counter[12]) << 24) |
                     (static_cast<uint32_t>(counter[13]) << 16) |
                     (static_cast<uint32_t>(counter[14]) << 8) |
                     static_cast<uint32_t>(counter[15]);
    ++value;
    counter[12] = static_cast<uint8_t>(value >> 24);
    counter[13] = static_cast<uint8_t>(value >> 16);
    counter[14] = static_cast<uint8_t>(value >> 8);
    counter[15] = static_cast<uint8_t>(value);
}

inline bool cryptCtr(const uint8_t* key, const uint8_t* initialCounter,
                     uint8_t* data, size_t size, ProgressFn progress = nullptr) {
    if (!key || !initialCounter || (!data && size != 0)) return false;
    if (size == 0) return true;

    Aes128Context aes;
    aes128ContextCreate(&aes, key, true);
    uint8_t counter[16];
    uint8_t stream[16];
    std::memcpy(counter, initialCounter, sizeof(counter));

    constexpr size_t blockSize = 16;
    constexpr size_t progressChunk = 0x10000;
    for (size_t offset = 0; offset < size;) {
        if (progress && (offset % progressChunk) == 0) progress(offset, size);
        aes128EncryptBlock(&aes, stream, counter);
        const size_t count = (size - offset < blockSize) ? size - offset : blockSize;
        for (size_t i = 0; i < count; ++i) data[offset + i] ^= stream[i];
        incrementCtr32(counter);
        offset += count;
    }
    if (progress) progress(size, size);
    return true;
}

// ACNH's save-region hash is the word-oriented MurmurHash3 x86_32
// convention used by the save format. The format consumes complete
// little-endian 32-bit words and finalizes with the declared byte length.
inline uint32_t murmur3Step(uint32_t hash, uint32_t word) {
    uint32_t mixed = word * 0xCC9E2D51u;
    mixed = (mixed << 15) | (mixed >> 17);
    mixed *= 0x1B873593u;
    hash ^= mixed;
    hash = (hash << 13) | (hash >> 19);
    return hash * 5u + 0xE6546B64u;
}

inline uint32_t murmur3Finish(uint32_t hash, uint32_t byteLength) {
    hash ^= byteLength;
    hash ^= hash >> 16;
    hash *= 0x85EBCA6Bu;
    hash ^= hash >> 13;
    hash *= 0xC2B2AE35u;
    hash ^= hash >> 16;
    return hash;
}

inline uint32_t murmur3(const uint8_t* data, size_t size) {
    uint32_t hash = 0;
    const size_t blocks = size / 4;
    for (size_t i = 0; i < blocks; ++i)
        hash = murmur3Step(hash, readLe32(data + i * 4));

    // Standard MurmurHash3 x86_32 tail handling. ACNH save regions are
    // normally word-aligned, but keeping this complete avoids silently
    // hashing incomplete input if a caller supplies a non-multiple of four.
    const uint8_t* tail = size ? data + blocks * 4 : data;
    uint32_t k = 0;
    switch (size & 3u) {
        case 3: k ^= static_cast<uint32_t>(tail[2]) << 16; [[fallthrough]];
        case 2: k ^= static_cast<uint32_t>(tail[1]) << 8;  [[fallthrough]];
        case 1:
            k ^= static_cast<uint32_t>(tail[0]);
            k *= 0xCC9E2D51u;
            k = rotateLeft32(k, 15);
            k *= 0x1B873593u;
            hash ^= k;
            break;
        default: break;
    }
    return murmur3Finish(hash, static_cast<uint32_t>(size));
}

inline int findMurmur3PrefixLength(const uint8_t* data, size_t maxSize,
                                   uint32_t expectedHash) {
    uint32_t hash = 0;
    for (size_t i = 0; i < maxSize / 4; ++i) {
        hash = murmur3Step(hash, readLe32(data + i * 4));
        const uint32_t length = static_cast<uint32_t>((i + 1) * 4);
        if (murmur3Finish(hash, length) == expectedHash)
            return static_cast<int>(length);
    }
    return -1;
}

} // namespace nookstop_save_crypto
