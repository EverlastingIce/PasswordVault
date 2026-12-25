#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "Progress.h"

namespace Safe
{
    struct AppEntry
    {
        std::string username{};
        std::string password{};
        std::string additionalInformation{};

        bool operator==(const AppEntry &) const = default;
    };

    struct SafeContents
    {
        std::map<std::string, AppEntry> apps{};

        bool operator==(const SafeContents &) const = default;
    };

    // Returns app names in their stored key order.
    [[nodiscard]] std::vector<std::string> appNames(const SafeContents &contents);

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

        [[nodiscard]] static SafeContents create();

        [[nodiscard]] static SafeContents addApp(const std::filesystem::path &filePath,
                                                 const SafeContents &contents, const std::string &appName, const AppEntry &entry,
                                                 const std::string &password, const ProgressCallback &progress = {});

        [[nodiscard]] static SafeContents updateApp(const std::filesystem::path &filePath,
                                                    const SafeContents &contents, const std::string &appName,
                                                    const AppEntry &entry, const std::string &password,
                                                    const ProgressCallback &progress = {});

        // Uses Argon2id for the key and XChaCha20-Poly1305 for the payload, with the
        // header authenticated as additional data. Throws std::invalid_argument for
        // an empty password and std::runtime_error on failure.
        [[nodiscard]] static std::string encryptToJson(const SafeContents &contents, const std::string &password,
                                                       const ProgressCallback &progress = {});

        // Throws AuthenticationError for a wrong password or tampered data, and
        // std::runtime_error for JSON or schema errors.
        [[nodiscard]] static SafeContents decryptFromJson(const std::string &jsonText,
                                                          const std::string &password, const ProgressCallback &progress = {});

        [[nodiscard]] static SafeContents load(const std::filesystem::path &filePath,
                                               const std::string &password, const ProgressCallback &progress = {});

        static void save(const std::filesystem::path &filePath, const SafeContents &contents,
                         const std::string &password, const ProgressCallback &progress = {});
    };
}
