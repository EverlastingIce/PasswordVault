#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#include "Argon2.h"
#include "Safe.h"
#include "SafeFile.h"

namespace
{
    namespace fs = std::filesystem;

    class SafeTest : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
            m_appDir = fs::temp_directory_path() /
                ("PasswordVaultTest_" + std::string(info->test_suite_name()) + "_" + info->name());

            std::error_code ec;
            fs::remove_all(m_appDir, ec);
            fs::create_directories(m_appDir);
        }

        void TearDown() override
        {
            std::error_code ec;
            fs::remove_all(m_appDir, ec);
        }

        fs::path m_appDir;
    };

    std::string readFile(const fs::path& filePath)
    {
        std::ifstream file(filePath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }

    std::string flipBase64Character(std::string value)
    {
        if (!value.empty())
        {
            value.front() = value.front() == 'A' ? 'B' : 'A';
        }
        return value;
    }

    std::string flipLastBase64Character(std::string value)
    {
        // Flip the first character of the final group so padding bits stay canonical.
        if (value.size() >= 4)
        {
            char& character = value[value.size() - 4];
            character = character == 'A' ? 'B' : 'A';
        }
        return value;
    }

    void expectFormatError(const std::string& jsonText, const std::string& password)
    {
        try
        {
            (void)Safe::SafeFile::decryptFromJson(jsonText, password);
            ADD_FAILURE() << "Expected a format error, but decryption succeeded";
        }
        catch (const Safe::AuthenticationError& error)
        {
            ADD_FAILURE() << "Expected a format error, but got an authentication error: " << error.what();
        }
        catch (const std::runtime_error&)
        {
        }
    }
}

TEST_F(SafeTest, CreatesVaultFolderNextToApp)
{
    Safe::Safe safe(m_appDir);

    EXPECT_EQ(safe.vaultDir(), m_appDir / "Vault");
    EXPECT_TRUE(fs::is_directory(m_appDir / "Vault"));
}

TEST_F(SafeTest, CreatesEmptyDefaultVaultFolder)
{
    Safe::Safe safe(m_appDir);

    EXPECT_EQ(safe.vaultDir(), m_appDir / "Vault");
    EXPECT_TRUE(fs::is_directory(m_appDir / "Vault"));
    EXPECT_TRUE(fs::is_empty(m_appDir / "Vault"));
    EXPECT_FALSE(fs::exists(m_appDir / "Vault" / "safe.vt"));
    EXPECT_TRUE(safe.vaultFile().empty());
}

TEST_F(SafeTest, CreatesEncryptedSafeFileInVaultFolder)
{
    Safe::Safe safe(m_appDir);
    safe.createNewSafeFile("Personal.vt", "personal-pass");

    const fs::path expected = m_appDir / "Vault" / "Personal.vt";
    EXPECT_TRUE(fs::is_regular_file(expected));
    EXPECT_EQ(safe.vaultFile(), expected);

    const Safe::SafeContents contents = Safe::SafeFile::load(expected, "personal-pass");
    EXPECT_TRUE(contents.apps.empty());

    const std::string fileText = readFile(expected);
    EXPECT_NE(fileText.find("\"version\": 0.2"), std::string::npos);
    EXPECT_EQ(fileText.find("personal-pass"), std::string::npos);
    EXPECT_EQ(fileText.find("\"apps\""), std::string::npos);

    EXPECT_THROW((void)Safe::SafeFile::load(expected, "wrong-pass"), Safe::AuthenticationError);
}

TEST_F(SafeTest, CreatesNamedVaultFolderAndCreatesSafeOnDemand)
{
    Safe::Safe safe(m_appDir, "Work");

    EXPECT_EQ(safe.vaultDir(), m_appDir / "Work");
    EXPECT_TRUE(fs::is_directory(m_appDir / "Work"));
    EXPECT_TRUE(fs::is_empty(m_appDir / "Work"));
    EXPECT_FALSE(fs::exists(m_appDir / "Work" / "safe.vt"));
    EXPECT_TRUE(safe.vaultFile().empty());

    safe.createNewSafeFile("safe.vt", "vault-pass");

    EXPECT_EQ(safe.vaultFile(), m_appDir / "Work" / "safe.vt");
    const Safe::SafeContents contents = Safe::SafeFile::load(safe.vaultFile(), "vault-pass");
    EXPECT_TRUE(contents.apps.empty());
}

TEST_F(SafeTest, KeepsContentOfExistingVaultFile)
{
    {
        Safe::Safe safe(m_appDir);
        safe.createNewSafeFile("safe.vt", "original-pass");
        std::ofstream out(safe.vaultFile(), std::ios::binary | std::ios::trunc);
        out << "secret-data";
    }

    Safe::Safe safe(m_appDir);
    safe.createNewSafeFile("safe.vt", "new-pass");

    EXPECT_EQ(readFile(safe.vaultFile()), "secret-data");
}

TEST_F(SafeTest, RejectsFileNamesThatAreNotVtFiles)
{
    Safe::Safe safe(m_appDir);

    EXPECT_THROW(safe.createNewSafeFile("notes.txt", "pw"), std::invalid_argument);
    EXPECT_THROW(safe.createNewSafeFile("notes", "pw"), std::invalid_argument);
    EXPECT_THROW(safe.createNewSafeFile("", "pw"), std::invalid_argument);
    EXPECT_THROW(safe.createNewSafeFile(".vt", "pw"), std::invalid_argument);

    EXPECT_FALSE(fs::exists(m_appDir / "Vault" / "notes.txt"));
    EXPECT_FALSE(fs::exists(m_appDir / "Vault" / "notes"));
    EXPECT_FALSE(fs::exists(m_appDir / "Vault" / ".vt"));
    EXPECT_TRUE(fs::is_empty(m_appDir / "Vault"));
    EXPECT_TRUE(safe.vaultFile().empty());
}

TEST_F(SafeTest, RejectsFileNamesWithPathComponents)
{
    Safe::Safe safe(m_appDir);

    EXPECT_THROW(safe.createNewSafeFile("../escape.vt", "pw"), std::invalid_argument);
    EXPECT_THROW(safe.createNewSafeFile("sub/nested.vt", "pw"), std::invalid_argument);
    EXPECT_THROW(safe.createNewSafeFile("sub\\nested.vt", "pw"), std::invalid_argument);

    EXPECT_FALSE(fs::exists(m_appDir / "escape.vt"));
    EXPECT_FALSE(fs::exists(m_appDir / "Vault" / "sub"));
}

TEST_F(SafeTest, FailsWhenVaultFolderCannotBeCreated)
{
    std::ofstream blocker(m_appDir / "Vault");
    blocker << "not a folder";
    blocker.close();

    EXPECT_THROW(Safe::Safe{m_appDir}, std::runtime_error);
}

TEST_F(SafeTest, CreatesMissingParentFolders)
{
    const fs::path nestedAppDir = m_appDir / "nested" / "app";

    Safe::Safe safe(nestedAppDir);

    EXPECT_TRUE(fs::is_directory(nestedAppDir / "Vault"));
    EXPECT_TRUE(fs::is_empty(nestedAppDir / "Vault"));
    EXPECT_FALSE(fs::is_regular_file(nestedAppDir / "Vault" / "safe.vt"));
    EXPECT_EQ(safe.vaultDir(), nestedAppDir / "Vault");
}

TEST_F(SafeTest, CreatesNamedVaultFolder)
{
    Safe::Safe safe(m_appDir, "Work");

    EXPECT_EQ(safe.vaultDir(), m_appDir / "Work");
    EXPECT_TRUE(fs::is_directory(m_appDir / "Work"));
    EXPECT_TRUE(fs::is_empty(m_appDir / "Work"));
    EXPECT_TRUE(safe.vaultFile().empty());
}

TEST_F(SafeTest, NamedVaultDoesNotOverwriteExistingFile)
{
    {
        Safe::Safe safe(m_appDir, "Work");
        safe.createNewSafeFile("safe.vt", "original-pass");
        std::ofstream out(safe.vaultFile(), std::ios::binary | std::ios::trunc);
        out << "keep-me";
    }

    Safe::Safe safe(m_appDir, "Work");
    safe.createNewSafeFile("safe.vt", "new-pass");

    EXPECT_EQ(readFile(safe.vaultFile()), "keep-me");
}

TEST_F(SafeTest, RejectsInvalidVaultFolderNames)
{
    const std::vector<std::string> invalidNames{
        "", ".", "..", "../escape", "sub/nested", "sub\\nested", "bad:name", "bad*name",
        "trailing ", "trailing.", "CON", "nul", "COM1", "lpt9"
    };

    for (const std::string& name : invalidNames)
    {
        EXPECT_FALSE(Safe::Safe::isValidVaultFolderName(name)) << "Name: [" << name << "]";
        EXPECT_THROW((Safe::Safe{m_appDir, name}), std::invalid_argument) << "Name: [" << name << "]";
    }

    EXPECT_FALSE(fs::exists(m_appDir / "Work"));
}

TEST_F(SafeTest, AcceptsValidVaultFolderNames)
{
    EXPECT_TRUE(Safe::Safe::isValidVaultFolderName("Vault"));
    EXPECT_TRUE(Safe::Safe::isValidVaultFolderName("Work"));
    EXPECT_TRUE(Safe::Safe::isValidVaultFolderName("My Passwords"));
    EXPECT_TRUE(Safe::Safe::isValidVaultFolderName("work.2026"));
    EXPECT_TRUE(Safe::Safe::isValidVaultFolderName("COM10"));
}

TEST_F(SafeTest, ListsVaultFoldersSortedByName)
{
    Safe::Safe{m_appDir, "Work"};
    Safe::Safe{m_appDir, "Personal"};
    Safe::Safe{m_appDir};

    // Vault folders start empty, so every visible folder counts as a vault folder.
    fs::create_directories(m_appDir / "empty");
    fs::create_directories(m_appDir / "not-a-vault");
    std::ofstream(m_appDir / "not-a-vault" / "notes.txt") << "hello";
    std::ofstream(m_appDir / "loose.txt") << "not a folder";
    fs::create_directories(m_appDir / ".hidden");

    const std::vector<fs::path> folders = Safe::Safe::listVaultFolders(m_appDir);

    const std::vector<fs::path> expected{
        m_appDir / "Personal",
        m_appDir / "Vault",
        m_appDir / "Work",
        m_appDir / "empty",
        m_appDir / "not-a-vault"
    };
    EXPECT_EQ(folders, expected);
}

TEST_F(SafeTest, ListingVaultFoldersInMissingDirectoryReturnsEmpty)
{
    const std::vector<fs::path> folders = Safe::Safe::listVaultFolders(m_appDir / "does-not-exist");

    EXPECT_TRUE(folders.empty());
}

TEST_F(SafeTest, RejectsSafeFileNamesWithInvalidCharacters)
{
    Safe::Safe safe(m_appDir);

    EXPECT_FALSE(Safe::Safe::isValidVaultFileName("bad:name.vt"));
    EXPECT_FALSE(Safe::Safe::isValidVaultFileName("bad*name.vt"));
    EXPECT_FALSE(Safe::Safe::isValidVaultFileName("CON.vt"));
    EXPECT_FALSE(Safe::Safe::isValidVaultFileName("nul.vt"));
    EXPECT_TRUE(Safe::Safe::isValidVaultFileName("Personal.vt"));
    EXPECT_TRUE(Safe::Safe::isValidVaultFileName("my.safe.vt"));

    EXPECT_THROW(safe.createNewSafeFile("bad:name.vt", "pw"), std::invalid_argument);
    EXPECT_THROW(safe.createNewSafeFile("CON.vt", "pw"), std::invalid_argument);
}

TEST_F(SafeTest, ListsSafeFilesSortedAndIgnoresOtherEntries)
{
    Safe::Safe safe(m_appDir, "Work");
    safe.createNewSafeFile("Personal.vt", "personal-pass");
    safe.createNewSafeFile("Bank.vt", "bank-pass");
    std::ofstream(m_appDir / "Work" / "notes.txt") << "not a safe";
    fs::create_directories(m_appDir / "Work" / "folder.vt");

    const std::vector<fs::path> safes = Safe::Safe::listSafeFiles(m_appDir / "Work");

    const std::vector<fs::path> expected{
        m_appDir / "Work" / "Bank.vt",
        m_appDir / "Work" / "Personal.vt"
    };
    EXPECT_EQ(safes, expected);
}

TEST_F(SafeTest, ListingSafeFilesInMissingDirectoryReturnsEmpty)
{
    const std::vector<fs::path> safes = Safe::Safe::listSafeFiles(m_appDir / "does-not-exist");

    EXPECT_TRUE(safes.empty());
}

TEST_F(SafeTest, AppNamesReturnsNamesInStoredOrder)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["Steam"] = {"bob", "s3cret", "Gaming account"};
    contents.apps["Bank"] = {"carol", "pin", ""};
    contents.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};

    EXPECT_EQ(Safe::appNames(contents), (std::vector<std::string>{"Bank", "GitHub", "Steam"}));
    EXPECT_TRUE(Safe::appNames(Safe::SafeContents{}).empty());
}

TEST_F(SafeTest, EncryptsSafeFileAsVersionedEnvelopeWithoutPlaintext)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};
    contents.apps["Steam"] = {"bob", "s3cret", "Gaming account"};

    const std::string jsonText = Safe::SafeFile::encryptToJson(contents, "master-pass");
    const nlohmann::json document = nlohmann::json::parse(jsonText);

    ASSERT_TRUE(document.is_object());
    ASSERT_TRUE(document.at("version").is_number());
    EXPECT_DOUBLE_EQ(document.at("version").get<double>(), 0.2);
    EXPECT_NE(jsonText.find("\"version\": 0.2"), std::string::npos);

    ASSERT_TRUE(document.at("kdf").is_object());
    EXPECT_EQ(document.at("kdf").at("algorithm"), "argon2id");
    EXPECT_EQ(document.at("kdf").at("salt").get<std::string>().size(), 24u);
    EXPECT_EQ(document.at("kdf").at("memoryKiB"), 262144);
    EXPECT_EQ(document.at("kdf").at("iterations"), 3);
    EXPECT_EQ(document.at("kdf").at("parallelism"), 1);

    ASSERT_TRUE(document.at("cipher").is_object());
    EXPECT_EQ(document.at("cipher").at("algorithm"), "xchacha20-poly1305");
    EXPECT_EQ(document.at("cipher").at("nonce").get<std::string>().size(), 32u);
    EXPECT_FALSE(document.at("cipher").contains("mac"));
    const std::string ciphertext = document.at("cipher").at("ciphertext").get<std::string>();
    EXPECT_FALSE(ciphertext.empty());
    EXPECT_GT(ciphertext.size(), 24u); // More than a bare 16-byte tag.
    EXPECT_EQ(ciphertext.size() % 4, 0u);

    // No plaintext secret material is present in the envelope.
    EXPECT_EQ(jsonText.find("master-pass"), std::string::npos);
    EXPECT_EQ(jsonText.find("GitHub"), std::string::npos);
    EXPECT_EQ(jsonText.find("alice"), std::string::npos);
    EXPECT_EQ(jsonText.find("hunter2"), std::string::npos);
    EXPECT_EQ(jsonText.find("Steam"), std::string::npos);
    EXPECT_EQ(jsonText.find("s3cret"), std::string::npos);
    EXPECT_EQ(jsonText.find("Primary work account"), std::string::npos);
    EXPECT_EQ(jsonText.find("Gaming account"), std::string::npos);
    EXPECT_EQ(jsonText.find("\"apps\""), std::string::npos);

    // Top-level order: version, kdf, cipher.
    const std::size_t versionPosition = jsonText.find("\"version\"");
    const std::size_t kdfPosition = jsonText.find("\"kdf\"");
    const std::size_t cipherPosition = jsonText.find("\"cipher\"");
    ASSERT_NE(versionPosition, std::string::npos);
    ASSERT_NE(kdfPosition, std::string::npos);
    ASSERT_NE(cipherPosition, std::string::npos);
    EXPECT_LT(versionPosition, kdfPosition);
    EXPECT_LT(kdfPosition, cipherPosition);
}

TEST_F(SafeTest, Argon2MatchesRfc9106Argon2idVector)
{
    std::array<std::uint8_t, 32> password{};
    password.fill(0x01);
    std::array<std::uint8_t, 16> salt{};
    salt.fill(0x02);
    std::array<std::uint8_t, 8> key{};
    key.fill(0x03);
    std::array<std::uint8_t, 12> additionalData{};
    additionalData.fill(0x04);

    std::array<std::uint8_t, 32> hash{};
    std::vector<int> progress;
    Safe::deriveArgon2Key(hash.data(), hash.size(), password.data(), password.size(),
        salt.data(), salt.size(), key.data(), key.size(), additionalData.data(),
        additionalData.size(), 32, 3, 4,
        [&progress](int percent) { progress.push_back(percent); });

    const std::array<std::uint8_t, 32> expected{
        0x0d, 0x64, 0x0d, 0xf5, 0x8d, 0x78, 0x76, 0x6c,
        0x08, 0xc0, 0x37, 0xa3, 0x4a, 0x8b, 0x53, 0xc9,
        0xd0, 0x1e, 0xf0, 0x45, 0x2d, 0x75, 0xb6, 0x5e,
        0xb5, 0x25, 0x20, 0xe9, 0x6b, 0x01, 0xe6, 0x59
    };
    EXPECT_EQ(hash, expected);

    ASSERT_EQ(progress.size(), 49u);
    EXPECT_EQ(progress.front(), 0);
    EXPECT_EQ(progress.back(), 99);
    EXPECT_TRUE(std::is_sorted(progress.begin(), progress.end()));
}

TEST_F(SafeTest, EncryptDecryptRoundTrip)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};
    contents.apps["Steam"] = {"bob", "s3cret", "Gaming account"};

    std::vector<int> encryptProgress;
    const std::string jsonText = Safe::SafeFile::encryptToJson(contents, "master-pass",
        [&encryptProgress](int percent) { encryptProgress.push_back(percent); });
    ASSERT_FALSE(encryptProgress.empty());
    EXPECT_EQ(encryptProgress.front(), 0);
    EXPECT_EQ(encryptProgress.back(), 100);
    EXPECT_TRUE(std::is_sorted(encryptProgress.begin(), encryptProgress.end()));
    EXPECT_GT(encryptProgress.size(), 2u);
    EXPECT_EQ(std::count(encryptProgress.begin(), encryptProgress.end(), 100), 1);

    std::vector<int> decryptProgress;
    const Safe::SafeContents loaded = Safe::SafeFile::decryptFromJson(jsonText, "master-pass",
        [&decryptProgress](int percent) { decryptProgress.push_back(percent); });
    ASSERT_FALSE(decryptProgress.empty());
    EXPECT_EQ(decryptProgress.front(), 0);
    EXPECT_EQ(decryptProgress.back(), 100);
    EXPECT_TRUE(std::is_sorted(decryptProgress.begin(), decryptProgress.end()));
    EXPECT_GT(decryptProgress.size(), 2u);
    EXPECT_EQ(std::count(decryptProgress.begin(), decryptProgress.end(), 100), 1);

    EXPECT_EQ(loaded, contents);
}

TEST_F(SafeTest, EncryptDecryptRoundTripWithAdditionalInformation)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2",
        "Primary work account.\nRecovery codes are stored in the office safe."};

    const std::string jsonText = Safe::SafeFile::encryptToJson(contents, "master-pass");
    EXPECT_EQ(jsonText.find("Primary work account"), std::string::npos);
    EXPECT_EQ(jsonText.find("Recovery codes"), std::string::npos);
    EXPECT_EQ(jsonText.find("additionalInformation"), std::string::npos);

    const Safe::SafeContents loaded = Safe::SafeFile::decryptFromJson(jsonText, "master-pass");
    EXPECT_EQ(loaded, contents);
    ASSERT_TRUE(loaded.apps.contains("GitHub"));
    EXPECT_EQ(loaded.apps.at("GitHub").additionalInformation,
        "Primary work account.\nRecovery codes are stored in the office safe.");
}

TEST_F(SafeTest, EncryptionUsesFreshSaltAndNonceEachTime)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};

    const std::string firstText = Safe::SafeFile::encryptToJson(contents, "master-pass");
    const std::string secondText = Safe::SafeFile::encryptToJson(contents, "master-pass");

    EXPECT_NE(firstText, secondText);

    const nlohmann::json first = nlohmann::json::parse(firstText);
    const nlohmann::json second = nlohmann::json::parse(secondText);
    EXPECT_NE(first.at("kdf").at("salt"), second.at("kdf").at("salt"));
    EXPECT_NE(first.at("cipher").at("nonce"), second.at("cipher").at("nonce"));
    EXPECT_NE(first.at("cipher").at("ciphertext"), second.at("cipher").at("ciphertext"));
}

TEST_F(SafeTest, RejectsWrongPassword)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};

    const std::string jsonText = Safe::SafeFile::encryptToJson(contents, "master-pass");

    std::vector<int> wrongProgress;
    EXPECT_THROW((void)Safe::SafeFile::decryptFromJson(jsonText, "wrong-pass",
        [&wrongProgress](int percent) { wrongProgress.push_back(percent); }), Safe::AuthenticationError);
    EXPECT_FALSE(wrongProgress.empty());
    EXPECT_EQ(std::find(wrongProgress.begin(), wrongProgress.end(), 100), wrongProgress.end());
    EXPECT_THROW((void)Safe::SafeFile::decryptFromJson(jsonText, ""), Safe::AuthenticationError);
    EXPECT_THROW((void)Safe::SafeFile::encryptToJson(contents, ""), std::invalid_argument);
}

TEST_F(SafeTest, RejectsTamperedEnvelope)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};

    const std::string jsonText = Safe::SafeFile::encryptToJson(contents, "master-pass");
    const nlohmann::json base = nlohmann::json::parse(jsonText);

    {
        nlohmann::json tampered = base;
        const std::string original = tampered["cipher"]["ciphertext"].get<std::string>();
        tampered["cipher"]["ciphertext"] = flipBase64Character(original);
        EXPECT_THROW((void)Safe::SafeFile::decryptFromJson(tampered.dump(), "master-pass"),
            Safe::AuthenticationError);
    }
    {
        nlohmann::json tampered = base;
        const std::string original = tampered["cipher"]["ciphertext"].get<std::string>();
        tampered["cipher"]["ciphertext"] = flipLastBase64Character(original);
        EXPECT_THROW((void)Safe::SafeFile::decryptFromJson(tampered.dump(), "master-pass"),
            Safe::AuthenticationError);
    }
    {
        nlohmann::json tampered = base;
        const std::string original = tampered["cipher"]["nonce"].get<std::string>();
        tampered["cipher"]["nonce"] = flipBase64Character(original);
        EXPECT_THROW((void)Safe::SafeFile::decryptFromJson(tampered.dump(), "master-pass"),
            Safe::AuthenticationError);
    }
    {
        nlohmann::json tampered = base;
        const std::string original = tampered["kdf"]["salt"].get<std::string>();
        tampered["kdf"]["salt"] = flipBase64Character(original);
        EXPECT_THROW((void)Safe::SafeFile::decryptFromJson(tampered.dump(), "master-pass"),
            Safe::AuthenticationError);
    }
    {
        nlohmann::json tampered = base;
        tampered["kdf"]["iterations"] = 2;
        EXPECT_THROW((void)Safe::SafeFile::decryptFromJson(tampered.dump(), "master-pass"),
            Safe::AuthenticationError);
    }
}

TEST_F(SafeTest, AddAppSavesUpdatedContentsAndLeavesInputUnchanged)
{
    const fs::path filePath = m_appDir / "add-app.vt";
    Safe::SafeContents original = Safe::SafeFile::create();
    original.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};

    std::vector<int> progress;
    const Safe::SafeContents updated = Safe::SafeFile::addApp(filePath, original, "Steam",
        Safe::AppEntry{"bob", "s3cret", "Gaming account"}, "master-pass",
        [&progress](int percent) { progress.push_back(percent); });

    ASSERT_EQ(original.apps.size(), 1u);
    EXPECT_FALSE(original.apps.contains("Steam"));
    ASSERT_TRUE(updated.apps.contains("GitHub"));
    ASSERT_TRUE(updated.apps.contains("Steam"));
    EXPECT_EQ(updated.apps.at("Steam"), (Safe::AppEntry{"bob", "s3cret", "Gaming account"}));
    ASSERT_FALSE(progress.empty());
    EXPECT_EQ(progress.back(), 100);

    const Safe::SafeContents loaded = Safe::SafeFile::load(filePath, "master-pass");
    EXPECT_EQ(loaded, updated);
}

TEST_F(SafeTest, UpdateAppSavesChangesAndLeavesNameAndInputUnchanged)
{
    const fs::path filePath = m_appDir / "update-app.vt";
    Safe::SafeContents original = Safe::SafeFile::create();
    original.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};
    original.apps["Steam"] = {"bob", "s3cret", "Gaming account"};
    Safe::SafeFile::save(filePath, original, "master-pass");

    std::vector<int> progress;
    const Safe::SafeContents updated = Safe::SafeFile::updateApp(filePath, original, "GitHub",
        Safe::AppEntry{"alice-new", "new-pass", "Updated account"}, "master-pass",
        [&progress](int percent) { progress.push_back(percent); });

    EXPECT_EQ(original.apps.at("GitHub"), (Safe::AppEntry{"alice", "hunter2", "Primary work account"}));
    ASSERT_EQ(updated.apps.size(), 2u);
    ASSERT_TRUE(updated.apps.contains("GitHub"));
    EXPECT_EQ(updated.apps.at("GitHub"), (Safe::AppEntry{"alice-new", "new-pass", "Updated account"}));
    EXPECT_EQ(updated.apps.at("Steam"), (Safe::AppEntry{"bob", "s3cret", "Gaming account"}));
    ASSERT_FALSE(progress.empty());
    EXPECT_EQ(progress.back(), 100);

    const Safe::SafeContents loaded = Safe::SafeFile::load(filePath, "master-pass");
    EXPECT_EQ(loaded, updated);
}

TEST_F(SafeTest, UpdateAppRejectsMissingApp)
{
    const fs::path filePath = m_appDir / "missing-update.vt";
    Safe::SafeContents original = Safe::SafeFile::create();
    original.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};

    EXPECT_THROW((void)Safe::SafeFile::updateApp(filePath, original, "Steam",
        Safe::AppEntry{"bob", "s3cret", "Gaming account"}, "master-pass"), std::invalid_argument);
    EXPECT_EQ(original.apps.size(), 1u);
    EXPECT_FALSE(fs::exists(filePath));
}

TEST_F(SafeTest, SafeFileSaveAndLoadRoundTrip)
{
    const fs::path filePath = m_appDir / "roundtrip.vt";
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2", "Primary work account"};

    std::vector<int> saveProgress;
    bool fileExistsAtCompletion = false;
    Safe::SafeFile::save(filePath, contents, "master-pass",
        [&](int percent)
        {
            saveProgress.push_back(percent);
            if (percent == 100)
            {
                fileExistsAtCompletion = fs::exists(filePath);
            }
        });

    ASSERT_FALSE(saveProgress.empty());
    EXPECT_EQ(saveProgress.front(), 0);
    EXPECT_EQ(saveProgress.back(), 100);
    EXPECT_TRUE(std::is_sorted(saveProgress.begin(), saveProgress.end()));
    EXPECT_EQ(std::count(saveProgress.begin(), saveProgress.end(), 100), 1);
    EXPECT_TRUE(fileExistsAtCompletion);

    EXPECT_TRUE(fs::is_regular_file(filePath));
    const std::string fileText = readFile(filePath);
    EXPECT_EQ(fileText.find("master-pass"), std::string::npos);
    EXPECT_EQ(fileText.find("hunter2"), std::string::npos);

    std::vector<int> loadProgress;
    const Safe::SafeContents loaded = Safe::SafeFile::load(filePath, "master-pass",
        [&loadProgress](int percent) { loadProgress.push_back(percent); });
    ASSERT_FALSE(loadProgress.empty());
    EXPECT_EQ(loadProgress.front(), 0);
    EXPECT_EQ(loadProgress.back(), 100);
    EXPECT_TRUE(std::is_sorted(loadProgress.begin(), loadProgress.end()));
    EXPECT_EQ(std::count(loadProgress.begin(), loadProgress.end(), 100), 1);
    EXPECT_EQ(loaded, contents);
    EXPECT_THROW((void)Safe::SafeFile::load(filePath, "wrong-pass"), Safe::AuthenticationError);
}

TEST_F(SafeTest, RejectsMalformedSafeFiles)
{
    const fs::path filePath = m_appDir / "bad.vt";

    std::ofstream(filePath, std::ios::binary) << "not json";
    EXPECT_THROW((void)Safe::SafeFile::load(filePath, "pw"), std::runtime_error);

    std::ofstream(filePath, std::ios::binary | std::ios::trunc) << "[]";
    EXPECT_THROW((void)Safe::SafeFile::load(filePath, "pw"), std::runtime_error);

    EXPECT_THROW((void)Safe::SafeFile::load(m_appDir / "missing.vt", "pw"), std::runtime_error);
}

TEST_F(SafeTest, RejectsEnvelopeWithMissingOrWrongFields)
{
    const nlohmann::json base = nlohmann::json::parse(
        Safe::SafeFile::encryptToJson(Safe::SafeFile::create(), "master-pass"));

    std::vector<nlohmann::json> invalidDocuments;
    auto addInvalid = [&](auto mutate)
    {
        nlohmann::json document = base;
        mutate(document);
        invalidDocuments.push_back(std::move(document));
    };

    addInvalid([](nlohmann::json& d) { d.erase("version"); });
    addInvalid([](nlohmann::json& d) { d.erase("kdf"); });
    addInvalid([](nlohmann::json& d) { d.erase("cipher"); });
    addInvalid([](nlohmann::json& d) { d["version"] = "0.2"; });
    addInvalid([](nlohmann::json& d) { d["version"] = 0.1; });
    addInvalid([](nlohmann::json& d) { d["version"] = 1; });
    addInvalid([](nlohmann::json& d) { d["version"] = true; });
    addInvalid([](nlohmann::json& d) { d["kdf"] = "not an object"; });
    addInvalid([](nlohmann::json& d) { d["kdf"].erase("algorithm"); });
    addInvalid([](nlohmann::json& d) { d["kdf"]["algorithm"] = "argon2i"; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["salt"] = "!!!!"; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["salt"] = "AAAA"; });
    addInvalid([](nlohmann::json& d) { d["kdf"].erase("salt"); });
    addInvalid([](nlohmann::json& d) { d["kdf"]["memoryKiB"] = "65536"; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["memoryKiB"] = 19455; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["memoryKiB"] = 1048577; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["memoryKiB"] = 65536.5; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["memoryKiB"] = -1; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["iterations"] = 1; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["iterations"] = 17; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["iterations"] = "3"; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["iterations"] = 3.5; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["parallelism"] = 2; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["parallelism"] = 0; });
    addInvalid([](nlohmann::json& d) { d["kdf"]["parallelism"] = "1"; });
    addInvalid([](nlohmann::json& d) { d["kdf"].erase("memoryKiB"); });
    addInvalid([](nlohmann::json& d) { d["kdf"].erase("iterations"); });
    addInvalid([](nlohmann::json& d) { d["kdf"].erase("parallelism"); });
    addInvalid([](nlohmann::json& d) { d["cipher"] = "not an object"; });
    addInvalid([](nlohmann::json& d) { d["cipher"].erase("algorithm"); });
    addInvalid([](nlohmann::json& d) { d["cipher"]["algorithm"] = "aes-256-gcm"; });
    addInvalid([](nlohmann::json& d) { d["cipher"].erase("nonce"); });
    addInvalid([](nlohmann::json& d) { d["cipher"]["nonce"] = "AAAA"; });
    addInvalid([](nlohmann::json& d) { d["cipher"]["nonce"] = "!!!!"; });
    addInvalid([](nlohmann::json& d) { d["cipher"].erase("ciphertext"); });
    addInvalid([](nlohmann::json& d) { d["cipher"]["ciphertext"] = ""; });
    addInvalid([](nlohmann::json& d) { d["cipher"]["ciphertext"] = "!!!!"; });
    addInvalid([](nlohmann::json& d) { d["cipher"]["ciphertext"] = "AAAA"; }); // No tag.
    addInvalid([](nlohmann::json& d) { d["cipher"]["ciphertext"] = "AAAAAAAAAAAAAAAAAAAAAA=="; }); // Tag only.

    for (const nlohmann::json& document : invalidDocuments)
    {
        expectFormatError(document.dump(), "master-pass");
    }
}
