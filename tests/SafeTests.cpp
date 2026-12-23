#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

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
        for (std::size_t index = value.size(); index > 0; --index)
        {
            char& character = value[index - 1];
            if (character != '=')
            {
                character = character == 'A' ? 'B' : 'A';
                break;
            }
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

TEST_F(SafeTest, EncryptsSafeFileAsVersionedEnvelopeWithoutPlaintext)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2"};
    contents.apps["Steam"] = {"bob", "s3cret"};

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

TEST_F(SafeTest, EncryptDecryptRoundTrip)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2"};
    contents.apps["Steam"] = {"bob", "s3cret"};

    const std::string jsonText = Safe::SafeFile::encryptToJson(contents, "master-pass");
    const Safe::SafeContents loaded = Safe::SafeFile::decryptFromJson(jsonText, "master-pass");

    EXPECT_EQ(loaded, contents);
}

TEST_F(SafeTest, EncryptionUsesFreshSaltAndNonceEachTime)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2"};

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
    contents.apps["GitHub"] = {"alice", "hunter2"};

    const std::string jsonText = Safe::SafeFile::encryptToJson(contents, "master-pass");

    EXPECT_THROW((void)Safe::SafeFile::decryptFromJson(jsonText, "wrong-pass"), Safe::AuthenticationError);
    EXPECT_THROW((void)Safe::SafeFile::decryptFromJson(jsonText, ""), Safe::AuthenticationError);
    EXPECT_THROW((void)Safe::SafeFile::encryptToJson(contents, ""), std::invalid_argument);
}

TEST_F(SafeTest, RejectsTamperedEnvelope)
{
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2"};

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

TEST_F(SafeTest, SafeFileSaveAndLoadRoundTrip)
{
    const fs::path filePath = m_appDir / "roundtrip.vt";
    Safe::SafeContents contents = Safe::SafeFile::create();
    contents.apps["GitHub"] = {"alice", "hunter2"};

    Safe::SafeFile::save(filePath, contents, "master-pass");

    EXPECT_TRUE(fs::is_regular_file(filePath));
    const std::string fileText = readFile(filePath);
    EXPECT_EQ(fileText.find("master-pass"), std::string::npos);
    EXPECT_EQ(fileText.find("hunter2"), std::string::npos);

    const Safe::SafeContents loaded = Safe::SafeFile::load(filePath, "master-pass");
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
