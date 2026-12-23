#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>

namespace Safe
{
    struct AppEntry
    {
        std::string username{};
        std::string password{};

        bool operator==(const AppEntry&) const = default;
    };

    struct SafeContents
    {
        std::map<std::string, AppEntry> apps{};

        bool operator==(const SafeContents&) const = default;
    };

    // Thrown when a safe file cannot be authenticated with the supplied password.
    class AuthenticationError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    class SafeFile
    {
    public:
        static constexpr double CURRENT_VERSION{0.2};
        static constexpr std::uint32_t DEFAULT_MEMORY_KIB{256 * 1024};
        static constexpr std::uint32_t DEFAULT_ITERATIONS{3};
        static constexpr std::uint32_t DEFAULT_PARALLELISM{1};

        // Creates empty safe contents.
        [[nodiscard]] static SafeContents create();

        // Encrypts contents with password and returns the JSON safe envelope.
        // The password is used to derive an Argon2id key; the payload is encrypted
        // with XChaCha20-Poly1305 and the header is authenticated as additional data.
        // Throws std::invalid_argument for an empty password and std::runtime_error on failure.
        [[nodiscard]] static std::string encryptToJson(const SafeContents& contents, const std::string& password);

        // Validates and decrypts a JSON safe envelope.
        // Throws AuthenticationError when the password is wrong or the encrypted data
        // was tampered with. Throws std::runtime_error for JSON or schema errors.
        [[nodiscard]] static SafeContents decryptFromJson(const std::string& jsonText, const std::string& password);

        // Reads, decrypts and validates a .vt JSON safe file.
        [[nodiscard]] static SafeContents load(const std::filesystem::path& filePath, const std::string& password);

        // Encrypts contents and writes the JSON envelope to filePath.
        static void save(const std::filesystem::path& filePath, const SafeContents& contents,
            const std::string& password);
    };
}
