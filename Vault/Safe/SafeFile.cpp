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

#include "Argon2.h"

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

    ////////////////////////////////////////////////////////////////////////////////
    [[noreturn]] static void fail(const std::string& message)
    {
        throw std::runtime_error(message);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string formatNumber(double value)
    {
        std::ostringstream stream;
        stream << value;
        return stream.str();
    }

    struct KdfParameters
    {
        std::uint32_t memoryKiB{};
        std::uint32_t iterations{};
        std::uint32_t parallelism{};
    };

    ////////////////////////////////////////////////////////////////////////////////
    static const Json& requireMember(const Json& object, const std::string& member, const std::string& context)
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

    ////////////////////////////////////////////////////////////////////////////////
    static const Json& requireObject(const Json& object, const std::string& member, const std::string& context)
    {
        const Json& value = requireMember(object, member, context);
        if (!value.is_object())
        {
            fail(context + " field [" + member + "] must be a JSON object");
        }
        return value;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string requireString(const Json& object, const std::string& member, const std::string& context)
    {
        const Json& value = requireMember(object, member, context);
        if (!value.is_string())
        {
            fail(context + " field [" + member + "] must be a string");
        }
        return value.get<std::string>();
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::uint32_t requireUint32(const Json& object, const std::string& member, const std::string& context)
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

    ////////////////////////////////////////////////////////////////////////////////
    static Json parseJsonDocument(const std::string& jsonText, std::string_view context)
    {
        try
        {
            return Json::parse(jsonText);
        }
        catch (const Json::parse_error& error)
        {
            throw std::runtime_error(std::string(context) + " is not valid JSON: " + error.what());
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string base64Encode(const std::uint8_t* data, std::size_t size)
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

    ////////////////////////////////////////////////////////////////////////////////
    static int base64Value(char character) noexcept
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

    ////////////////////////////////////////////////////////////////////////////////
    static std::vector<std::uint8_t> base64Decode(std::string_view text, const std::string& fieldName)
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

    ////////////////////////////////////////////////////////////////////////////////
    static void fillRandom(std::uint8_t* buffer, std::size_t size)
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
        ////////////////////////////////////////////////////////////////////////////////
        SensitiveBufferGuard(void* data, std::size_t size) noexcept
            : m_data(data), m_size(size)
        {
        }

        ////////////////////////////////////////////////////////////////////////////////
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

    ////////////////////////////////////////////////////////////////////////////////
    static std::string buildAdditionalData(std::string_view saltBase64, const KdfParameters& kdf)
    {
        std::ostringstream stream;
        stream << "password-vault-safe"
               << "|version=" << formatNumber(SafeFile::CURRENT_VERSION)
               << "|kdf=" << KDF_ALGORITHM
               << "|salt=" << saltBase64
               << "|memoryKiB=" << kdf.memoryKiB
               << "|iterations=" << kdf.iterations
               << "|parallelism=" << kdf.parallelism
               << "|cipher=" << CIPHER_ALGORITHM;
        return stream.str();
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void deriveKey(const std::string& password, const std::uint8_t* salt, std::size_t saltSize,
        const KdfParameters& kdf, std::uint8_t* key, const ProgressCallback& progress)
    {
        if (password.size() > std::numeric_limits<std::uint32_t>::max())
        {
            fail("Password is too long");
        }

        try
        {
            deriveArgon2Key(key, KEY_BYTES, reinterpret_cast<const std::uint8_t*>(password.data()),
                password.size(), salt, saltSize, nullptr, 0, nullptr, 0, kdf.memoryKiB, kdf.iterations,
                kdf.parallelism, progress);
        }
        catch (const std::bad_alloc&)
        {
            fail("Not enough memory for password hashing");
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static ProgressCallback forwardIncompleteProgress(const ProgressCallback& progress)
    {
        if (!progress)
        {
            return {};
        }
        return [&progress](int percent)
        {
            if (percent < 100)
            {
                progress(percent);
            }
        };
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string toPayloadJson(const SafeContents& contents)
    {
        Json apps = Json::object();
        for (const auto& [appName, entry] : contents.apps)
        {
            Json app = Json::object();
            app["username"] = entry.username;
            app["password"] = entry.password;
            app["additionalInformation"] = entry.additionalInformation;
            apps[appName] = std::move(app);
        }

        Json document = Json::object();
        document["apps"] = std::move(apps);
        return document.dump();
    }

    ////////////////////////////////////////////////////////////////////////////////
    static SafeContents fromPayloadJson(const std::string& jsonText)
    {
        const Json document = parseJsonDocument(jsonText, "Decrypted safe payload");

        try
        {
            if (!document.is_object())
            {
                fail("Safe payload root must be a JSON object");
            }

            const Json& appsValue = requireObject(document, "apps", "Safe payload");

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
                entry.additionalInformation = requireString(appValue, "additionalInformation", context);
                contents.apps.emplace(appName, std::move(entry));
            }

            return contents;
        }
        catch (const Json::exception& error)
        {
            throw std::runtime_error(std::string("Invalid safe payload: ") + error.what());
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static Json buildKdfJson(std::string_view saltBase64, const KdfParameters& kdf)
    {
        Json kdfJson = Json::object();
        kdfJson["algorithm"] = std::string(KDF_ALGORITHM);
        kdfJson["salt"] = std::string(saltBase64);
        kdfJson["memoryKiB"] = kdf.memoryKiB;
        kdfJson["iterations"] = kdf.iterations;
        kdfJson["parallelism"] = kdf.parallelism;
        return kdfJson;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static Json buildCipherJson(std::string_view nonceBase64, const std::vector<std::uint8_t>& sealed)
    {
        Json cipherJson = Json::object();
        cipherJson["algorithm"] = std::string(CIPHER_ALGORITHM);
        cipherJson["nonce"] = std::string(nonceBase64);
        cipherJson["ciphertext"] = base64Encode(sealed.data(), sealed.size());
        return cipherJson;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string buildEnvelopeJson(std::string_view saltBase64, const KdfParameters& kdf,
        std::string_view nonceBase64, const std::vector<std::uint8_t>& sealed)
    {
        Json document = Json::object();
        document["version"] = SafeFile::CURRENT_VERSION;
        document["kdf"] = buildKdfJson(saltBase64, kdf);
        document["cipher"] = buildCipherJson(nonceBase64, sealed);
        return document.dump(2) + "\n";
    }

    struct ParsedKdf
    {
        KdfParameters parameters{};
        std::vector<std::uint8_t> salt{};
        std::string canonicalSaltBase64{};
    };

    struct ParsedCipher
    {
        std::vector<std::uint8_t> nonce{};
        std::vector<std::uint8_t> sealed{};
    };

    struct ParsedEnvelope
    {
        ParsedKdf kdf{};
        ParsedCipher cipher{};
    };

    ////////////////////////////////////////////////////////////////////////////////
    static void validateKdfParameters(const KdfParameters& kdf)
    {
        if (kdf.memoryKiB < MIN_MEMORY_KIB || kdf.memoryKiB > MAX_MEMORY_KIB)
        {
            fail("Safe file kdf field [memoryKiB] is outside the allowed range");
        }
        if (kdf.iterations < MIN_ITERATIONS || kdf.iterations > MAX_ITERATIONS)
        {
            fail("Safe file kdf field [iterations] is outside the allowed range");
        }
        if (kdf.parallelism != SUPPORTED_PARALLELISM)
        {
            fail("Unsupported Argon2 parallelism [" + std::to_string(kdf.parallelism) + "]");
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static ParsedKdf parseKdf(const Json& document)
    {
        const Json& kdfValue = requireObject(document, "kdf", "Safe file");
        const std::string kdfAlgorithm = requireString(kdfValue, "algorithm", "Safe file kdf");
        if (kdfAlgorithm != KDF_ALGORITHM)
        {
            fail("Unsupported KDF algorithm [" + kdfAlgorithm + "]");
        }

        const std::string saltText = requireString(kdfValue, "salt", "Safe file kdf");
        ParsedKdf kdf;
        kdf.parameters.memoryKiB = requireUint32(kdfValue, "memoryKiB", "Safe file kdf");
        kdf.parameters.iterations = requireUint32(kdfValue, "iterations", "Safe file kdf");
        kdf.parameters.parallelism = requireUint32(kdfValue, "parallelism", "Safe file kdf");
        validateKdfParameters(kdf.parameters);

        kdf.salt = base64Decode(saltText, "kdf.salt");
        if (kdf.salt.size() != SALT_BYTES)
        {
            fail("Safe file field [kdf.salt] must decode to 16 bytes");
        }
        kdf.canonicalSaltBase64 = base64Encode(kdf.salt.data(), kdf.salt.size());
        return kdf;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static ParsedCipher parseCipher(const Json& document)
    {
        const Json& cipherValue = requireObject(document, "cipher", "Safe file");
        const std::string cipherAlgorithm = requireString(cipherValue, "algorithm", "Safe file cipher");
        if (cipherAlgorithm != CIPHER_ALGORITHM)
        {
            fail("Unsupported cipher algorithm [" + cipherAlgorithm + "]");
        }

        const std::string nonceText = requireString(cipherValue, "nonce", "Safe file cipher");
        const std::string ciphertextText = requireString(cipherValue, "ciphertext", "Safe file cipher");

        ParsedCipher cipher;
        cipher.nonce = base64Decode(nonceText, "cipher.nonce");
        if (cipher.nonce.size() != NONCE_BYTES)
        {
            fail("Safe file field [cipher.nonce] must decode to 24 bytes");
        }
        cipher.sealed = base64Decode(ciphertextText, "cipher.ciphertext");
        if (cipher.sealed.size() <= TAG_BYTES)
        {
            fail("Safe file field [cipher.ciphertext] must contain ciphertext followed by a 16-byte tag");
        }
        return cipher;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void validateVersion(const Json& document)
    {
        const Json& versionValue = requireMember(document, "version", "Safe file");
        if (!versionValue.is_number())
        {
            fail("Safe file field [version] must be a number");
        }
        const double version = versionValue.get<double>();
        if (version != SafeFile::CURRENT_VERSION)
        {
            fail("Unsupported safe file version [" + formatNumber(version) + "]; expected version " +
                formatNumber(SafeFile::CURRENT_VERSION));
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static ParsedEnvelope parseEnvelope(const Json& document)
    {
        if (!document.is_object())
        {
            fail("Safe file root must be a JSON object");
        }
        validateVersion(document);

        ParsedEnvelope envelope;
        envelope.kdf = parseKdf(document);
        envelope.cipher = parseCipher(document);
        return envelope;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::vector<std::uint8_t> encryptPayload(std::string_view payload,
        const std::array<std::uint8_t, KEY_BYTES>& key,
        const std::array<std::uint8_t, NONCE_BYTES>& nonce, std::string_view additionalData)
    {
        std::vector<std::uint8_t> ciphertext(payload.size());
        std::array<std::uint8_t, TAG_BYTES> tag{};
        crypto_aead_lock(ciphertext.data(), tag.data(), key.data(), nonce.data(),
            reinterpret_cast<const std::uint8_t*>(additionalData.data()), additionalData.size(),
            reinterpret_cast<const std::uint8_t*>(payload.data()), payload.size());

        // Append the detached Poly1305 tag to the ciphertext to match the
        // conventional AEAD ciphertext||tag layout.
        std::vector<std::uint8_t> sealed;
        sealed.reserve(ciphertext.size() + tag.size());
        sealed.insert(sealed.end(), ciphertext.begin(), ciphertext.end());
        sealed.insert(sealed.end(), tag.begin(), tag.end());
        return sealed;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static SafeContents decryptPayload(const ParsedCipher& cipher,
        const std::array<std::uint8_t, KEY_BYTES>& key, std::string_view additionalData)
    {
        // The last 16 bytes of sealed are the Poly1305 tag; the rest is ciphertext.
        const std::size_t encryptedSize = cipher.sealed.size() - TAG_BYTES;
        std::vector<std::uint8_t> plaintext(encryptedSize);
        SensitiveBufferGuard plaintextGuard{plaintext.data(), plaintext.size()};

        const int unlockResult = crypto_aead_unlock(plaintext.data(),
            cipher.sealed.data() + encryptedSize, key.data(), cipher.nonce.data(),
            reinterpret_cast<const std::uint8_t*>(additionalData.data()), additionalData.size(),
            cipher.sealed.data(), encryptedSize);
        if (unlockResult != 0)
        {
            throw AuthenticationError("Incorrect password or corrupted safe file.");
        }

        std::string payload(reinterpret_cast<const char*>(plaintext.data()), plaintext.size());
        SensitiveBufferGuard payloadGuard{payload.data(), payload.size()};
        return fromPayloadJson(payload);
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::vector<std::string> appNames(const SafeContents& contents)
    {
        std::vector<std::string> names;
        names.reserve(contents.apps.size());
        for (const auto& [appName, entry] : contents.apps)
        {
            (void)entry;
            names.push_back(appName);
        }
        return names;
    }

    ////////////////////////////////////////////////////////////////////////////////
    SafeContents SafeFile::create()
    {
        return SafeContents{};
    }

    ////////////////////////////////////////////////////////////////////////////////
    SafeContents SafeFile::addApp(const std::filesystem::path& filePath,
        const SafeContents& contents, const std::string& appName, const AppEntry& entry,
        const std::string& password, const ProgressCallback& progress)
    {
        SafeContents updated = contents;
        updated.apps[appName] = entry;
        save(filePath, updated, password, progress);
        return updated;
    }

    ////////////////////////////////////////////////////////////////////////////////
    SafeContents SafeFile::updateApp(const std::filesystem::path& filePath,
        const SafeContents& contents, const std::string& appName, const AppEntry& entry,
        const std::string& password, const ProgressCallback& progress)
    {
        SafeContents updated = contents;
        const auto iterator = updated.apps.find(appName);
        if (iterator == updated.apps.end())
        {
            throw std::invalid_argument("App [" + appName + "] does not exist in the safe.");
        }
        iterator->second = entry;
        save(filePath, updated, password, progress);
        return updated;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string SafeFile::encryptToJson(const SafeContents& contents, const std::string& password,
        const ProgressCallback& progress)
    {
        if (password.empty())
        {
            throw std::invalid_argument("Password cannot be empty.");
        }
        if (progress)
        {
            progress(0);
        }

        const KdfParameters kdf{DEFAULT_MEMORY_KIB, DEFAULT_ITERATIONS, DEFAULT_PARALLELISM};
        std::array<std::uint8_t, SALT_BYTES> salt{};
        std::array<std::uint8_t, NONCE_BYTES> nonce{};
        fillRandom(salt.data(), salt.size());
        fillRandom(nonce.data(), nonce.size());

        std::array<std::uint8_t, KEY_BYTES> key{};
        SensitiveBufferGuard keyGuard{key.data(), key.size()};
        deriveKey(password, salt.data(), salt.size(), kdf, key.data(), progress);

        const std::string saltBase64 = base64Encode(salt.data(), salt.size());
        const std::string nonceBase64 = base64Encode(nonce.data(), nonce.size());

        std::string payload = toPayloadJson(contents);
        SensitiveBufferGuard payloadGuard{payload.data(), payload.size()};

        const std::string additionalData = buildAdditionalData(saltBase64, kdf);
        const std::vector<std::uint8_t> sealed = encryptPayload(payload, key, nonce, additionalData);

        std::string envelope = buildEnvelopeJson(saltBase64, kdf, nonceBase64, sealed);
        if (progress)
        {
            progress(100);
        }
        return envelope;
    }

    ////////////////////////////////////////////////////////////////////////////////
    SafeContents SafeFile::decryptFromJson(const std::string& jsonText, const std::string& password,
        const ProgressCallback& progress)
    {
        const Json document = parseJsonDocument(jsonText, "Safe file");

        try
        {
            const ParsedEnvelope envelope = parseEnvelope(document);
            if (password.empty())
            {
                throw AuthenticationError("Incorrect password or corrupted safe file.");
            }
            if (progress)
            {
                progress(0);
            }

            std::array<std::uint8_t, KEY_BYTES> key{};
            SensitiveBufferGuard keyGuard{key.data(), key.size()};
            deriveKey(password, envelope.kdf.salt.data(), envelope.kdf.salt.size(),
                envelope.kdf.parameters, key.data(), progress);

            const std::string additionalData = buildAdditionalData(
                envelope.kdf.canonicalSaltBase64, envelope.kdf.parameters);
            SafeContents contents = decryptPayload(envelope.cipher, key, additionalData);
            if (progress)
            {
                progress(100);
            }
            return contents;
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

    ////////////////////////////////////////////////////////////////////////////////
    SafeContents SafeFile::load(const std::filesystem::path& filePath, const std::string& password,
        const ProgressCallback& progress)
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

        SafeContents contents = decryptFromJson(buffer.str(), password, forwardIncompleteProgress(progress));
        if (progress)
        {
            progress(100);
        }
        return contents;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void SafeFile::save(const std::filesystem::path& filePath, const SafeContents& contents,
        const std::string& password, const ProgressCallback& progress)
    {
        const std::string jsonText =
            encryptToJson(contents, password, forwardIncompleteProgress(progress));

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
        if (progress)
        {
            progress(100);
        }
    }
}
