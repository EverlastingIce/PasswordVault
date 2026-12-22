#include "SafeFile.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <monocypher.h>
#include <new>
#include <nlohmann/json.hpp>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#endif

namespace Safe
{
    namespace
    {
        using Json = nlohmann::ordered_json;

        constexpr std::size_t SALT_BYTES{16};
        constexpr std::size_t NONCE_BYTES{24};
        constexpr std::size_t TAG_BYTES{16};
        constexpr std::size_t KEY_BYTES{32};
        constexpr std::uint32_t MIN_MEMORY_KIB{19456}; // 19 MiB, OWASP minimum for Argon2id
        constexpr std::uint32_t MAX_MEMORY_KIB{1024 * 1024}; // 1 GiB cap to limit malicious files
        constexpr std::uint32_t MIN_ITERATIONS{2};
        constexpr std::uint32_t MAX_ITERATIONS{16};
        constexpr std::uint32_t SUPPORTED_PARALLELISM{1};
        constexpr std::string_view KDF_ALGORITHM{"argon2id"};
        constexpr std::string_view CIPHER_ALGORITHM{"xchacha20-poly1305"};
        constexpr std::string_view BASE64_ALPHABET{
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};

        [[noreturn]] void fail(const std::string& message)
        {
            throw std::runtime_error(message);
        }

        std::string formatNumber(double value)
        {
            std::ostringstream stream;
            stream << value;
            return stream.str();
        }

        const Json& requireMember(const Json& object, const std::string& member, const std::string& context)
        {
            if (!object.is_object())
            {
                fail(context + " must be a JSON object");
            }

            const auto iterator = object.find(member);
            if (iterator == object.end())
            {
                fail(context + " is missing required field [" + member + "]");
            }
            return *iterator;
        }

        std::string requireString(const Json& object, const std::string& member, const std::string& context)
        {
            const Json& value = requireMember(object, member, context);
            if (!value.is_string())
            {
                fail(context + " field [" + member + "] must be a string");
            }
            return value.get<std::string>();
        }

        std::uint32_t requireUint32(const Json& object, const std::string& member, const std::string& context)
        {
            const Json& value = requireMember(object, member, context);
            if (!value.is_number_integer() || value.is_boolean())
            {
                fail(context + " field [" + member + "] must be an integer");
            }

            if (value.is_number_unsigned())
            {
                const std::uint64_t raw = value.get<std::uint64_t>();
                if (raw > std::numeric_limits<std::uint32_t>::max())
                {
                    fail(context + " field [" + member + "] is out of range");
                }
                return static_cast<std::uint32_t>(raw);
            }

            const std::int64_t raw = value.get<std::int64_t>();
            if (raw < 0 || raw > std::numeric_limits<std::uint32_t>::max())
            {
                fail(context + " field [" + member + "] is out of range");
            }
            return static_cast<std::uint32_t>(raw);
        }

        std::string base64Encode(const std::uint8_t* data, std::size_t size)
        {
            std::string encoded;
            encoded.reserve(((size + 2) / 3) * 4);

            for (std::size_t index = 0; index < size; index += 3)
            {
                const std::uint32_t first = data[index];
                const std::uint32_t second = (index + 1 < size) ? data[index + 1] : 0;
                const std::uint32_t third = (index + 2 < size) ? data[index + 2] : 0;
                const std::uint32_t triple = (first << 16) | (second << 8) | third;

                encoded.push_back(BASE64_ALPHABET[(triple >> 18) & 0x3F]);
                encoded.push_back(BASE64_ALPHABET[(triple >> 12) & 0x3F]);
                encoded.push_back(index + 1 < size ? BASE64_ALPHABET[(triple >> 6) & 0x3F] : '=');
                encoded.push_back(index + 2 < size ? BASE64_ALPHABET[triple & 0x3F] : '=');
            }

            return encoded;
        }

        int base64Value(char character) noexcept
        {
            if (character >= 'A' && character <= 'Z')
            {
                return character - 'A';
            }
            if (character >= 'a' && character <= 'z')
            {
                return character - 'a' + 26;
            }
            if (character >= '0' && character <= '9')
            {
                return character - '0' + 52;
            }
            if (character == '+')
            {
                return 62;
            }
            if (character == '/')
            {
                return 63;
            }
            return -1;
        }

        std::vector<std::uint8_t> base64Decode(std::string_view text, const std::string& fieldName)
        {
            const std::string invalidMessage = "Safe file field [" + fieldName + "] is not valid base64";
            if (text.size() % 4 != 0)
            {
                fail(invalidMessage);
            }

            std::vector<std::uint8_t> decoded;
            decoded.reserve((text.size() / 4) * 3);

            for (std::size_t index = 0; index < text.size(); index += 4)
            {
                const int first = base64Value(text[index]);
                const int second = base64Value(text[index + 1]);
                if (first < 0 || second < 0)
                {
                    fail(invalidMessage);
                }

                const bool paddedThird = text[index + 2] == '=';
                const bool paddedFourth = text[index + 3] == '=';
                if (paddedThird && !paddedFourth)
                {
                    fail(invalidMessage);
                }
                if ((paddedThird || paddedFourth) && index + 4 != text.size())
                {
                    fail(invalidMessage);
                }

                int third = 0;
                int fourth = 0;
                if (!paddedThird)
                {
                    third = base64Value(text[index + 2]);
                    if (third < 0)
                    {
                        fail(invalidMessage);
                    }
                }
                if (!paddedFourth)
                {
                    fourth = base64Value(text[index + 3]);
                    if (fourth < 0)
                    {
                        fail(invalidMessage);
                    }
                }

                if (paddedThird && (second & 0x0F) != 0)
                {
                    fail(invalidMessage);
                }
                if (paddedFourth && !paddedThird && (third & 0x03) != 0)
                {
                    fail(invalidMessage);
                }

                decoded.push_back(static_cast<std::uint8_t>((first << 2) | (second >> 4)));
                if (!paddedThird)
                {
                    decoded.push_back(static_cast<std::uint8_t>(((second & 0x0F) << 4) | (third >> 2)));
                }
                if (!paddedFourth)
                {
                    decoded.push_back(static_cast<std::uint8_t>(((third & 0x03) << 6) | fourth));
                }
            }

            return decoded;
        }

        void fillRandom(std::uint8_t* buffer, std::size_t size)
        {
#ifdef _WIN32
            if (size > std::numeric_limits<ULONG>::max())
            {
                fail("Random byte request is too large");
            }
            const NTSTATUS status = BCryptGenRandom(
                nullptr, buffer, static_cast<ULONG>(size), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
            if (status < 0)
            {
                fail("Failed to generate cryptographically secure random bytes");
            }
#else
            std::ifstream source("/dev/urandom", std::ios::binary);
            if (!source || !source.read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(size)))
            {
                fail("Failed to generate cryptographically secure random bytes");
            }
#endif
        }

        class SensitiveBufferGuard
        {
        public:
            SensitiveBufferGuard(void* data, std::size_t size) noexcept
                : m_data(data), m_size(size)
            {
            }

            ~SensitiveBufferGuard()
            {
                if (m_data != nullptr && m_size != 0)
                {
                    crypto_wipe(m_data, m_size);
                }
            }

            SensitiveBufferGuard(const SensitiveBufferGuard&) = delete;
            SensitiveBufferGuard& operator=(const SensitiveBufferGuard&) = delete;

        private:
            void* m_data;
            std::size_t m_size;
        };

        std::string buildAdditionalData(std::string_view saltBase64, std::uint32_t memoryKiB,
            std::uint32_t iterations, std::uint32_t parallelism)
        {
            std::ostringstream stream;
            stream << "password-vault-safe"
                   << "|version=" << formatNumber(SafeFile::CURRENT_VERSION)
                   << "|kdf=" << KDF_ALGORITHM
                   << "|salt=" << saltBase64
                   << "|memoryKiB=" << memoryKiB
                   << "|iterations=" << iterations
                   << "|parallelism=" << parallelism
                   << "|cipher=" << CIPHER_ALGORITHM;
            return stream.str();
        }

        void deriveKey(const std::string& password, const std::uint8_t* salt, std::size_t saltSize,
            std::uint32_t memoryKiB, std::uint32_t iterations, std::uint32_t parallelism,
            std::uint8_t* key)
        {
            if (password.size() > std::numeric_limits<std::uint32_t>::max())
            {
                fail("Password is too long");
            }

            constexpr std::size_t UINT64S_PER_ARGON2_BLOCK{1024 / sizeof(std::uint64_t)};
            const std::size_t workAreaSize = static_cast<std::size_t>(memoryKiB) * UINT64S_PER_ARGON2_BLOCK;

            std::vector<std::uint64_t> workArea;
            try
            {
                workArea.resize(workAreaSize);
            }
            catch (const std::bad_alloc&)
            {
                fail("Not enough memory for password hashing");
            }

            crypto_argon2_config config{};
            config.algorithm = CRYPTO_ARGON2_ID;
            config.nb_blocks = memoryKiB;
            config.nb_passes = iterations;
            config.nb_lanes = parallelism;

            crypto_argon2_inputs inputs{};
            inputs.pass = reinterpret_cast<const std::uint8_t*>(password.data());
            inputs.salt = salt;
            inputs.pass_size = static_cast<std::uint32_t>(password.size());
            inputs.salt_size = static_cast<std::uint32_t>(saltSize);

            crypto_argon2(key, static_cast<std::uint32_t>(KEY_BYTES), workArea.data(), config, inputs,
                crypto_argon2_no_extras);
        }

        std::string toPayloadJson(const SafeContents& contents)
        {
            Json apps = Json::object();
            for (const auto& [appName, entry] : contents.apps)
            {
                Json app = Json::object();
                app["username"] = entry.username;
                app["password"] = entry.password;
                apps[appName] = std::move(app);
            }

            Json document = Json::object();
            document["apps"] = std::move(apps);
            return document.dump();
        }

        SafeContents fromPayloadJson(const std::string& jsonText)
        {
            Json document;
            try
            {
                document = Json::parse(jsonText);
            }
            catch (const Json::parse_error& error)
            {
                throw std::runtime_error(std::string("Decrypted safe payload is not valid JSON: ") + error.what());
            }

            try
            {
                if (!document.is_object())
                {
                    fail("Safe payload root must be a JSON object");
                }

                const Json& appsValue = requireMember(document, "apps", "Safe payload");
                if (!appsValue.is_object())
                {
                    fail("Safe payload field [apps] must be a JSON object");
                }

                SafeContents contents;
                for (const auto& [appName, appValue] : appsValue.items())
                {
                    if (!appValue.is_object())
                    {
                        fail("App [" + appName + "] must be a JSON object");
                    }

                    const std::string context = "App [" + appName + "]";
                    AppEntry entry;
                    entry.username = requireString(appValue, "username", context);
                    entry.password = requireString(appValue, "password", context);
                    contents.apps.emplace(appName, std::move(entry));
                }

                return contents;
            }
            catch (const Json::exception& error)
            {
                throw std::runtime_error(std::string("Invalid safe payload: ") + error.what());
            }
        }
    }

    SafeContents SafeFile::create()
    {
        return SafeContents{};
    }

    std::string SafeFile::encryptToJson(const SafeContents& contents, const std::string& password)
    {
        if (password.empty())
        {
            throw std::invalid_argument("Password cannot be empty.");
        }

        std::array<std::uint8_t, SALT_BYTES> salt{};
        std::array<std::uint8_t, NONCE_BYTES> nonce{};
        fillRandom(salt.data(), salt.size());
        fillRandom(nonce.data(), nonce.size());

        std::array<std::uint8_t, KEY_BYTES> key{};
        SensitiveBufferGuard keyGuard{key.data(), key.size()};
        deriveKey(password, salt.data(), salt.size(), DEFAULT_MEMORY_KIB, DEFAULT_ITERATIONS,
            DEFAULT_PARALLELISM, key.data());

        const std::string saltBase64 = base64Encode(salt.data(), salt.size());
        const std::string nonceBase64 = base64Encode(nonce.data(), nonce.size());
        const std::string additionalData =
            buildAdditionalData(saltBase64, DEFAULT_MEMORY_KIB, DEFAULT_ITERATIONS, DEFAULT_PARALLELISM);

        std::string payload = toPayloadJson(contents);
        SensitiveBufferGuard payloadGuard{payload.data(), payload.size()};

        std::vector<std::uint8_t> ciphertext(payload.size());
        std::array<std::uint8_t, TAG_BYTES> tag{};
        crypto_aead_lock(ciphertext.data(), tag.data(), key.data(), nonce.data(),
            reinterpret_cast<const std::uint8_t*>(additionalData.data()), additionalData.size(),
            reinterpret_cast<const std::uint8_t*>(payload.data()), payload.size());

        // Combined-mode layout: ciphertext followed by the 16-byte Poly1305 tag.
        // Monocypher's detached tag output is simply appended here so the envelope
        // matches the conventional AEAD ciphertext||tag representation.
        std::vector<std::uint8_t> sealed;
        sealed.reserve(ciphertext.size() + tag.size());
        sealed.insert(sealed.end(), ciphertext.begin(), ciphertext.end());
        sealed.insert(sealed.end(), tag.begin(), tag.end());

        Json kdf = Json::object();
        kdf["algorithm"] = std::string(KDF_ALGORITHM);
        kdf["salt"] = saltBase64;
        kdf["memoryKiB"] = DEFAULT_MEMORY_KIB;
        kdf["iterations"] = DEFAULT_ITERATIONS;
        kdf["parallelism"] = DEFAULT_PARALLELISM;

        Json cipher = Json::object();
        cipher["algorithm"] = std::string(CIPHER_ALGORITHM);
        cipher["nonce"] = nonceBase64;
        cipher["ciphertext"] = base64Encode(sealed.data(), sealed.size());

        Json document = Json::object();
        document["version"] = CURRENT_VERSION;
        document["kdf"] = std::move(kdf);
        document["cipher"] = std::move(cipher);

        return document.dump(2) + "\n";
    }

    SafeContents SafeFile::decryptFromJson(const std::string& jsonText, const std::string& password)
    {
        Json document;
        try
        {
            document = Json::parse(jsonText);
        }
        catch (const Json::parse_error& error)
        {
            throw std::runtime_error(std::string("Safe file is not valid JSON: ") + error.what());
        }

        try
        {
            if (!document.is_object())
            {
                fail("Safe file root must be a JSON object");
            }

            const Json& versionValue = requireMember(document, "version", "Safe file");
            if (!versionValue.is_number())
            {
                fail("Safe file field [version] must be a number");
            }
            const double version = versionValue.get<double>();
            if (version != CURRENT_VERSION)
            {
                fail("Unsupported safe file version [" + formatNumber(version) + "]; expected version " +
                    formatNumber(CURRENT_VERSION));
            }

            const Json& kdfValue = requireMember(document, "kdf", "Safe file");
            if (!kdfValue.is_object())
            {
                fail("Safe file field [kdf] must be a JSON object");
            }
            const std::string kdfAlgorithm = requireString(kdfValue, "algorithm", "Safe file kdf");
            if (kdfAlgorithm != KDF_ALGORITHM)
            {
                fail("Unsupported KDF algorithm [" + kdfAlgorithm + "]");
            }
            const std::string saltText = requireString(kdfValue, "salt", "Safe file kdf");
            const std::uint32_t memoryKiB = requireUint32(kdfValue, "memoryKiB", "Safe file kdf");
            const std::uint32_t iterations = requireUint32(kdfValue, "iterations", "Safe file kdf");
            const std::uint32_t parallelism = requireUint32(kdfValue, "parallelism", "Safe file kdf");

            if (memoryKiB < MIN_MEMORY_KIB || memoryKiB > MAX_MEMORY_KIB)
            {
                fail("Safe file kdf field [memoryKiB] is outside the allowed range");
            }
            if (iterations < MIN_ITERATIONS || iterations > MAX_ITERATIONS)
            {
                fail("Safe file kdf field [iterations] is outside the allowed range");
            }
            if (parallelism != SUPPORTED_PARALLELISM)
            {
                fail("Unsupported Argon2 parallelism [" + std::to_string(parallelism) + "]");
            }

            const std::vector<std::uint8_t> salt = base64Decode(saltText, "kdf.salt");
            if (salt.size() != SALT_BYTES)
            {
                fail("Safe file field [kdf.salt] must decode to 16 bytes");
            }

            const Json& cipherValue = requireMember(document, "cipher", "Safe file");
            if (!cipherValue.is_object())
            {
                fail("Safe file field [cipher] must be a JSON object");
            }
            const std::string cipherAlgorithm = requireString(cipherValue, "algorithm", "Safe file cipher");
            if (cipherAlgorithm != CIPHER_ALGORITHM)
            {
                fail("Unsupported cipher algorithm [" + cipherAlgorithm + "]");
            }
            const std::string nonceText = requireString(cipherValue, "nonce", "Safe file cipher");
            const std::string ciphertextText = requireString(cipherValue, "ciphertext", "Safe file cipher");

            const std::vector<std::uint8_t> nonce = base64Decode(nonceText, "cipher.nonce");
            if (nonce.size() != NONCE_BYTES)
            {
                fail("Safe file field [cipher.nonce] must decode to 24 bytes");
            }
            const std::vector<std::uint8_t> sealed = base64Decode(ciphertextText, "cipher.ciphertext");
            if (sealed.size() <= TAG_BYTES)
            {
                fail("Safe file field [cipher.ciphertext] must contain ciphertext followed by a 16-byte tag");
            }

            if (password.empty())
            {
                throw AuthenticationError("Incorrect password or corrupted safe file.");
            }

            std::array<std::uint8_t, KEY_BYTES> key{};
            SensitiveBufferGuard keyGuard{key.data(), key.size()};
            deriveKey(password, salt.data(), salt.size(), memoryKiB, iterations, parallelism, key.data());

            const std::string canonicalSalt = base64Encode(salt.data(), salt.size());
            const std::string additionalData =
                buildAdditionalData(canonicalSalt, memoryKiB, iterations, parallelism);

            // The last 16 bytes of sealed are the Poly1305 tag; the rest is ciphertext.
            const std::size_t encryptedSize = sealed.size() - TAG_BYTES;
            std::vector<std::uint8_t> plaintext(encryptedSize);
            SensitiveBufferGuard plaintextGuard{plaintext.data(), plaintext.size()};

            const int unlockResult = crypto_aead_unlock(plaintext.data(), sealed.data() + encryptedSize,
                key.data(), nonce.data(),
                reinterpret_cast<const std::uint8_t*>(additionalData.data()), additionalData.size(),
                sealed.data(), encryptedSize);
            if (unlockResult != 0)
            {
                throw AuthenticationError("Incorrect password or corrupted safe file.");
            }

            std::string payload(reinterpret_cast<const char*>(plaintext.data()), plaintext.size());
            SensitiveBufferGuard payloadGuard{payload.data(), payload.size()};
            return fromPayloadJson(payload);
        }
        catch (const AuthenticationError&)
        {
            throw;
        }
        catch (const Json::exception& error)
        {
            throw std::runtime_error(std::string("Invalid safe file: ") + error.what());
        }
    }

    SafeContents SafeFile::load(const std::filesystem::path& filePath, const std::string& password)
    {
        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open())
        {
            throw std::runtime_error("Failed to open safe file [" + filePath.string() + "]");
        }

        std::ostringstream buffer;
        buffer << file.rdbuf();
        if (file.bad())
        {
            throw std::runtime_error("Failed to read safe file [" + filePath.string() + "]");
        }

        return decryptFromJson(buffer.str(), password);
    }

    void SafeFile::save(const std::filesystem::path& filePath, const SafeContents& contents,
        const std::string& password)
    {
        const std::string jsonText = encryptToJson(contents, password);

        std::ofstream file(filePath, std::ios::binary | std::ios::trunc);
        if (!file.is_open())
        {
            throw std::runtime_error("Failed to create safe file [" + filePath.string() + "]");
        }

        file << jsonText;
        if (!file)
        {
            throw std::runtime_error("Failed to write safe file [" + filePath.string() + "]");
        }
        file.close();
        if (file.fail())
        {
            throw std::runtime_error("Failed to write safe file [" + filePath.string() + "]");
        }
    }
}
