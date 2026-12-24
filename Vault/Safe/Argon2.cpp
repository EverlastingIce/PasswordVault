// Argon2id core adapted from Monocypher 4.0.3
// SPDX-License-Identifier: BSD-2-Clause OR CC0-1.0
// Copyright (c) 2017-2020, Loup Vaillant

#include "Argon2.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include <monocypher.h>

namespace Safe
{
    constexpr std::uint32_t ARGON2_VERSION{0x13};
    constexpr std::uint32_t ARGON2_ID{2};
    constexpr std::size_t BLOCK_BYTES{1024};
    constexpr std::size_t WORDS_PER_BLOCK{BLOCK_BYTES / sizeof(std::uint64_t)};

    struct ArgonBlock
    {
        std::uint64_t words[WORDS_PER_BLOCK]{};
    };

    ////////////////////////////////////////////////////////////////////////////////
    static std::uint32_t load32Le(const std::uint8_t* input) noexcept
    {
        return (static_cast<std::uint32_t>(input[0]) << 0) |
            (static_cast<std::uint32_t>(input[1]) << 8) |
            (static_cast<std::uint32_t>(input[2]) << 16) |
            (static_cast<std::uint32_t>(input[3]) << 24);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::uint64_t load64Le(const std::uint8_t* input) noexcept
    {
        return static_cast<std::uint64_t>(load32Le(input)) |
            (static_cast<std::uint64_t>(load32Le(input + 4)) << 32);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void store32Le(std::uint8_t* output, std::uint32_t value) noexcept
    {
        output[0] = static_cast<std::uint8_t>(value);
        output[1] = static_cast<std::uint8_t>(value >> 8);
        output[2] = static_cast<std::uint8_t>(value >> 16);
        output[3] = static_cast<std::uint8_t>(value >> 24);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void store64Le(std::uint8_t* output, std::uint64_t value) noexcept
    {
        store32Le(output, static_cast<std::uint32_t>(value));
        store32Le(output + 4, static_cast<std::uint32_t>(value >> 32));
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void updateBlake32(crypto_blake2b_ctx& context, std::uint32_t value)
    {
        std::array<std::uint8_t, 4> buffer{};
        store32Le(buffer.data(), value);
        crypto_blake2b_update(&context, buffer.data(), buffer.size());
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void updateBlake32Buffer(crypto_blake2b_ctx& context, const std::uint8_t* buffer,
        std::uint32_t size)
    {
        updateBlake32(context, size);
        crypto_blake2b_update(&context, buffer, size);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void copyBlock(ArgonBlock& output, const ArgonBlock& input) noexcept
    {
        std::copy(std::begin(input.words), std::end(input.words), std::begin(output.words));
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void xorBlock(ArgonBlock& output, const ArgonBlock& input) noexcept
    {
        for (std::size_t index = 0; index < WORDS_PER_BLOCK; ++index)
        {
            output.words[index] ^= input.words[index];
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void extendedHash(std::uint8_t* digest, std::uint32_t digestSize,
        const std::uint8_t* input, std::uint32_t inputSize)
    {
        crypto_blake2b_ctx context{};
        crypto_blake2b_init(&context, digestSize < 64 ? digestSize : 64);
        updateBlake32(context, digestSize);
        crypto_blake2b_update(&context, input, inputSize);
        crypto_blake2b_final(&context, digest);

        if (digestSize > 64)
        {
            const std::uint32_t r =
                static_cast<std::uint32_t>(((static_cast<std::uint64_t>(digestSize) + 31) >> 5) - 2);
            std::uint32_t i = 1;
            std::uint32_t in = 0;
            std::uint32_t out = 32;
            while (i < r)
            {
                crypto_blake2b(digest + out, 64, digest + in, 64);
                i += 1;
                in += 32;
                out += 32;
            }
            crypto_blake2b(digest + out, digestSize - (32 * r), digest + in, 64);
        }
    }

#define VAULT_ARGON2_LSB(value) static_cast<std::uint64_t>(static_cast<std::uint32_t>(value))
#define VAULT_ARGON2_ROTR64(value, shift) (((value) >> (shift)) ^ ((value) << (64 - (shift))))
#define VAULT_ARGON2_G(a, b, c, d) \
    do \
    { \
        (a) += (b) + ((VAULT_ARGON2_LSB(a) * VAULT_ARGON2_LSB(b)) << 1); \
        (d) ^= (a); \
        (d) = VAULT_ARGON2_ROTR64((d), 32); \
        (c) += (d) + ((VAULT_ARGON2_LSB(c) * VAULT_ARGON2_LSB(d)) << 1); \
        (b) ^= (c); \
        (b) = VAULT_ARGON2_ROTR64((b), 24); \
        (a) += (b) + ((VAULT_ARGON2_LSB(a) * VAULT_ARGON2_LSB(b)) << 1); \
        (d) ^= (a); \
        (d) = VAULT_ARGON2_ROTR64((d), 16); \
        (c) += (d) + ((VAULT_ARGON2_LSB(c) * VAULT_ARGON2_LSB(d)) << 1); \
        (b) ^= (c); \
        (b) = VAULT_ARGON2_ROTR64((b), 63); \
    } while (false)
#define VAULT_ARGON2_ROUND(v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15) \
    do \
    { \
        VAULT_ARGON2_G(v0, v4, v8, v12); \
        VAULT_ARGON2_G(v1, v5, v9, v13); \
        VAULT_ARGON2_G(v2, v6, v10, v14); \
        VAULT_ARGON2_G(v3, v7, v11, v15); \
        VAULT_ARGON2_G(v0, v5, v10, v15); \
        VAULT_ARGON2_G(v1, v6, v11, v12); \
        VAULT_ARGON2_G(v2, v7, v8, v13); \
        VAULT_ARGON2_G(v3, v4, v9, v14); \
    } while (false)

    ////////////////////////////////////////////////////////////////////////////////
    static void gRounds(ArgonBlock& block) noexcept
    {
        for (int index = 0; index < 128; index += 16)
        {
            VAULT_ARGON2_ROUND(block.words[index], block.words[index + 1],
                block.words[index + 2], block.words[index + 3], block.words[index + 4],
                block.words[index + 5], block.words[index + 6], block.words[index + 7],
                block.words[index + 8], block.words[index + 9], block.words[index + 10],
                block.words[index + 11], block.words[index + 12], block.words[index + 13],
                block.words[index + 14], block.words[index + 15]);
        }

        for (int index = 0; index < 16; index += 2)
        {
            VAULT_ARGON2_ROUND(block.words[index], block.words[index + 1],
                block.words[index + 16], block.words[index + 17], block.words[index + 32],
                block.words[index + 33], block.words[index + 48], block.words[index + 49],
                block.words[index + 64], block.words[index + 65], block.words[index + 80],
                block.words[index + 81], block.words[index + 96], block.words[index + 97],
                block.words[index + 112], block.words[index + 113]);
        }
    }

#undef VAULT_ARGON2_ROUND
#undef VAULT_ARGON2_G
#undef VAULT_ARGON2_ROTR64
#undef VAULT_ARGON2_LSB

    ////////////////////////////////////////////////////////////////////////////////
    static std::uint32_t requireUint32(std::size_t value, const char* name)
    {
        if (value > std::numeric_limits<std::uint32_t>::max())
        {
            throw std::invalid_argument(std::string(name) + " is too large for Argon2");
        }
        return static_cast<std::uint32_t>(value);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void deriveArgon2Key(std::uint8_t* hash, std::size_t hashSize,
        const std::uint8_t* password, std::size_t passwordSize,
        const std::uint8_t* salt, std::size_t saltSize,
        const std::uint8_t* key, std::size_t keySize,
        const std::uint8_t* additionalData, std::size_t additionalDataSize,
        std::uint32_t memoryKiB, std::uint32_t iterations, std::uint32_t lanes,
        const ProgressCallback& progress)
    {
        if (hash == nullptr || hashSize == 0 || hashSize > std::numeric_limits<std::uint32_t>::max())
        {
            throw std::invalid_argument("Invalid Argon2 output size");
        }
        if (lanes == 0 || iterations == 0 || memoryKiB / 8 < lanes)
        {
            throw std::invalid_argument("Invalid Argon2 parameters");
        }

        const std::uint32_t hashSize32 = static_cast<std::uint32_t>(hashSize);
        const std::uint32_t passwordSize32 = requireUint32(passwordSize, "Password");
        const std::uint32_t saltSize32 = requireUint32(saltSize, "Salt");
        const std::uint32_t keySize32 = requireUint32(keySize, "Key");
        const std::uint32_t additionalDataSize32 = requireUint32(additionalDataSize, "Additional data");

        const std::uint32_t segmentSize = memoryKiB / lanes / 4;
        const std::uint32_t laneSize = segmentSize * 4;
        const std::uint32_t blockCount = laneSize * lanes;

        std::vector<std::uint64_t> workArea(
            static_cast<std::size_t>(blockCount) * WORDS_PER_BLOCK);
        ArgonBlock* blocks = reinterpret_cast<ArgonBlock*>(workArea.data());

        if (progress)
        {
            progress(0);
        }

        std::array<std::uint8_t, 72> initialHash{};
        {
            crypto_blake2b_ctx context{};
            crypto_blake2b_init(&context, 64);
            updateBlake32(context, lanes);
            updateBlake32(context, hashSize32);
            updateBlake32(context, memoryKiB);
            updateBlake32(context, iterations);
            updateBlake32(context, ARGON2_VERSION);
            updateBlake32(context, ARGON2_ID);
            updateBlake32Buffer(context, password, passwordSize32);
            updateBlake32Buffer(context, salt, saltSize32);
            updateBlake32Buffer(context, key, keySize32);
            updateBlake32Buffer(context, additionalData, additionalDataSize32);
            crypto_blake2b_final(&context, initialHash.data());
        }

        std::array<std::uint8_t, BLOCK_BYTES> hashArea{};
        for (std::uint32_t lane = 0; lane < lanes; ++lane)
        {
            for (std::uint32_t index = 0; index < 2; ++index)
            {
                store32Le(initialHash.data() + 64, index);
                store32Le(initialHash.data() + 68, lane);
                extendedHash(hashArea.data(), BLOCK_BYTES, initialHash.data(), 72);
                for (std::size_t word = 0; word < WORDS_PER_BLOCK; ++word)
                {
                    blocks[lane * laneSize + index].words[word] =
                        load64Le(hashArea.data() + word * sizeof(std::uint64_t));
                }
            }
        }
        crypto_wipe(initialHash.data(), initialHash.size());
        crypto_wipe(hashArea.data(), hashArea.size());

        bool constantTime = true;
        ArgonBlock temporary{};
        const std::uint64_t totalSegments =
            static_cast<std::uint64_t>(iterations) * 4 * lanes;
        std::uint64_t completedSegments = 0;

        for (std::uint32_t pass = 0; pass < iterations; ++pass)
        {
            for (std::uint32_t slice = 0; slice < 4; ++slice)
            {
                const std::uint32_t passOffset = pass == 0 && slice == 0 ? 2 : 0;
                const std::uint32_t sliceOffset = slice * segmentSize;
                if (slice == 2)
                {
                    constantTime = false;
                }

                for (std::uint32_t segment = 0; segment < lanes; ++segment)
                {
                    ArgonBlock indexBlock{};
                    std::uint32_t indexCounter = 1;
                    for (std::uint32_t block = passOffset; block < segmentSize; ++block)
                    {
                        const std::uint32_t laneOffset = segment * laneSize;
                        ArgonBlock* segmentStart = blocks + laneOffset + sliceOffset;
                        ArgonBlock* current = segmentStart + block;
                        ArgonBlock* previous =
                            block == 0 && sliceOffset == 0
                            ? segmentStart + laneSize - 1
                            : segmentStart + block - 1;

                        std::uint64_t indexSeed = 0;
                        if (constantTime)
                        {
                            if (block == passOffset || (block % 128) == 0)
                            {
                                std::fill(std::begin(indexBlock.words), std::end(indexBlock.words), 0);
                                indexBlock.words[0] = pass;
                                indexBlock.words[1] = segment;
                                indexBlock.words[2] = slice;
                                indexBlock.words[3] = blockCount;
                                indexBlock.words[4] = iterations;
                                indexBlock.words[5] = ARGON2_ID;
                                indexBlock.words[6] = indexCounter;
                                ++indexCounter;

                                copyBlock(temporary, indexBlock);
                                gRounds(indexBlock);
                                xorBlock(indexBlock, temporary);
                                copyBlock(temporary, indexBlock);
                                gRounds(indexBlock);
                                xorBlock(indexBlock, temporary);
                            }
                            indexSeed = indexBlock.words[block % 128];
                        }
                        else
                        {
                            indexSeed = previous->words[0];
                        }

                        const std::uint32_t nextSlice = ((slice + 1) % 4) * segmentSize;
                        const std::uint32_t windowStart = pass == 0 ? 0 : nextSlice;
                        const std::uint32_t segmentCount = pass == 0 ? slice : 3;
                        const std::uint32_t lane =
                            pass == 0 && slice == 0
                            ? segment
                            : static_cast<std::uint32_t>(indexSeed >> 32) % lanes;
                        const std::uint32_t windowSize =
                            segmentCount * segmentSize +
                            (lane == segment ? block - 1 : block == 0 ? 0xFFFFFFFFu : 0);

                        const std::uint64_t j1 = indexSeed & 0xFFFFFFFFu;
                        const std::uint64_t x = (j1 * j1) >> 32;
                        const std::uint64_t y =
                            (static_cast<std::uint64_t>(windowSize) * x) >> 32;
                        const std::uint64_t z =
                            (static_cast<std::uint64_t>(windowSize) - 1) - y;
                        const std::uint32_t referenceIndex = static_cast<std::uint32_t>(
                            (static_cast<std::uint64_t>(windowStart) + z) % laneSize);
                        const std::uint32_t blockIndex = lane * laneSize + referenceIndex;
                        ArgonBlock* reference = blocks + blockIndex;

                        copyBlock(temporary, *previous);
                        xorBlock(temporary, *reference);
                        if (pass == 0)
                        {
                            copyBlock(*current, temporary);
                        }
                        else
                        {
                            xorBlock(*current, temporary);
                        }
                        gRounds(temporary);
                        xorBlock(*current, temporary);
                    }

                    ++completedSegments;
                    if (progress)
                    {
                        const int percent =
                            static_cast<int>((completedSegments * 99) / totalSegments);
                        progress(percent);
                    }
                }
            }
        }

        crypto_wipe(temporary.words, sizeof(temporary.words));

        ArgonBlock* lastBlock = blocks + laneSize - 1;
        for (std::uint32_t lane = 1; lane < lanes; ++lane)
        {
            ArgonBlock* nextBlock = lastBlock + laneSize;
            xorBlock(*nextBlock, *lastBlock);
            lastBlock = nextBlock;
        }

        std::array<std::uint8_t, BLOCK_BYTES> finalBlock{};
        for (std::size_t word = 0; word < WORDS_PER_BLOCK; ++word)
        {
            store64Le(finalBlock.data() + word * sizeof(std::uint64_t), lastBlock->words[word]);
        }

        crypto_wipe(workArea.data(), workArea.size() * sizeof(std::uint64_t));
        extendedHash(hash, hashSize32, finalBlock.data(), BLOCK_BYTES);
        crypto_wipe(finalBlock.data(), finalBlock.size());
    }
}
