#include <gtest/gtest.h>

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "Cli.h"
#include "PasswordStrength.h"
#include "ProgressBar.h"
#include "Safe.h"
#include "SafeFile.h"

namespace
{
    namespace fs = std::filesystem;

    struct CliResult
    {
        int exitCode{};
        std::string output;
    };

    class CliTest : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
            m_appDir = fs::temp_directory_path() /
                ("PasswordVaultCliTest_" + std::string(info->test_suite_name()) + "_" + info->name());

            std::error_code ec;
            fs::remove_all(m_appDir, ec);
            fs::create_directories(m_appDir);
        }

        void TearDown() override
        {
            std::error_code ec;
            fs::remove_all(m_appDir, ec);
        }

        CliResult runCli(const std::string& input) const
        {
            std::istringstream in(input);
            std::ostringstream out;
            Cli::Cli cli(in, out, m_appDir);
            const int exitCode = cli.run();
            return {exitCode, out.str()};
        }

        std::size_t countOccurrences(const std::string& text, const std::string& needle) const
        {
            std::size_t count = 0;
            std::size_t position = 0;
            while ((position = text.find(needle, position)) != std::string::npos)
            {
                ++count;
                position += needle.size();
            }
            return count;
        }

        fs::path m_appDir;
    };
}

TEST_F(CliTest, MainMenuShowsQuitFirstThenBasicOptionsAndExits)
{
    const CliResult result = runCli("0\n");

    EXPECT_EQ(result.exitCode, 0);
    const std::size_t quitPosition = result.output.find("0. Quit");
    const std::size_t newVaultPosition =
        result.output.find("1. Start a new vault (Create the basic folder)");
    const std::size_t openFolderPosition = result.output.find("2. Open a folder");
    ASSERT_NE(quitPosition, std::string::npos);
    ASSERT_NE(newVaultPosition, std::string::npos);
    ASSERT_NE(openFolderPosition, std::string::npos);
    EXPECT_LT(quitPosition, newVaultPosition);
    EXPECT_LT(newVaultPosition, openFolderPosition);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, InvalidMainMenuChoicesAreRejected)
{
    const CliResult result = runCli("abc\n3\n99\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_EQ(countOccurrences(result.output, "Invalid option"), 3u);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, ZeroOptionIsFirstInEveryMenu)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli("2\n1\n2\n1\nvault-pass\n0\n0\n0\n");
    ASSERT_EQ(result.exitCode, 0);

    // Main menu: 0. Quit before 1. Start...
    const std::size_t quitPosition = result.output.find("0. Quit");
    const std::size_t startVaultPosition =
        result.output.find("1. Start a new vault (Create the basic folder)");
    ASSERT_NE(quitPosition, std::string::npos);
    ASSERT_NE(startVaultPosition, std::string::npos);
    EXPECT_LT(quitPosition, startVaultPosition);

    // Folder list: 0. Go back before 1. Work
    const std::size_t folderListStart = result.output.find("Existing folders:");
    ASSERT_NE(folderListStart, std::string::npos);
    const std::size_t folderListEnd = result.output.find("Select a folder:", folderListStart);
    ASSERT_NE(folderListEnd, std::string::npos);
    const std::string folderListBlock =
        result.output.substr(folderListStart, folderListEnd - folderListStart);
    const std::size_t folderListZero = folderListBlock.find("0. Go back");
    const std::size_t folderListOne = folderListBlock.find("1. Work");
    ASSERT_NE(folderListZero, std::string::npos);
    ASSERT_NE(folderListOne, std::string::npos);
    EXPECT_LT(folderListZero, folderListOne);

    // Opened folder menu: 0. Go back (close folder) before 1. Create a new safe
    const std::size_t folderMenuStart = result.output.find("Folder: Work\n");
    ASSERT_NE(folderMenuStart, std::string::npos);
    const std::size_t folderMenuEnd = result.output.find("Choose an option: ", folderMenuStart);
    ASSERT_NE(folderMenuEnd, std::string::npos);
    const std::string folderMenuBlock =
        result.output.substr(folderMenuStart, folderMenuEnd - folderMenuStart);
    const std::size_t folderMenuZero = folderMenuBlock.find("0. Go back (close folder)");
    const std::size_t folderMenuOne = folderMenuBlock.find("1. Create a new safe");
    ASSERT_NE(folderMenuZero, std::string::npos);
    ASSERT_NE(folderMenuOne, std::string::npos);
    EXPECT_LT(folderMenuZero, folderMenuOne);

    // Safe list: 0. Go back before 1. safe.vt
    const std::size_t safeListStart = result.output.find("Existing safes:");
    ASSERT_NE(safeListStart, std::string::npos);
    const std::size_t safeListEnd = result.output.find("Select a safe:", safeListStart);
    ASSERT_NE(safeListEnd, std::string::npos);
    const std::string safeListBlock =
        result.output.substr(safeListStart, safeListEnd - safeListStart);
    const std::size_t safeListZero = safeListBlock.find("0. Go back");
    const std::size_t safeListOne = safeListBlock.find("1. safe.vt");
    ASSERT_NE(safeListZero, std::string::npos);
    ASSERT_NE(safeListOne, std::string::npos);
    EXPECT_LT(safeListZero, safeListOne);

    // Opened safe menu: 0. Go back (close safe) before 1. Check the safe app list and 2. Add a new app
    const std::size_t safeTitle = result.output.find("Folder: Work > Safe: safe.vt");
    ASSERT_NE(safeTitle, std::string::npos);
    const std::size_t safeMenuEnd = result.output.find("Choose an option: ", safeTitle);
    ASSERT_NE(safeMenuEnd, std::string::npos);
    const std::string safeMenuBlock = result.output.substr(safeTitle, safeMenuEnd - safeTitle);
    const std::size_t safeMenuZero = safeMenuBlock.find("0. Go back (close safe)");
    const std::size_t safeMenuOne = safeMenuBlock.find("1. Check the safe app list");
    const std::size_t safeMenuTwo = safeMenuBlock.find("2. Add a new app");
    ASSERT_NE(safeMenuZero, std::string::npos);
    ASSERT_NE(safeMenuOne, std::string::npos);
    ASSERT_NE(safeMenuTwo, std::string::npos);
    EXPECT_LT(safeMenuZero, safeMenuOne);
    EXPECT_LT(safeMenuOne, safeMenuTwo);
}

TEST_F(CliTest, StartNewVaultWithDefaultNameCreatesEmptyBasicFolder)
{
    const CliResult result = runCli("1\n\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Created vault folder [Vault]"), std::string::npos);
    EXPECT_NE(result.output.find("Open the folder to create a new safe."), std::string::npos);
    EXPECT_TRUE(fs::is_directory(m_appDir / "Vault"));
    EXPECT_TRUE(fs::is_empty(m_appDir / "Vault"));
    EXPECT_FALSE(fs::exists(m_appDir / "Vault" / "safe.vt"));
}

TEST_F(CliTest, StartNewVaultWithCustomNameCreatesEmptyVaultFolder)
{
    const CliResult result = runCli("1\nWork\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Created vault folder [Work]"), std::string::npos);
    EXPECT_TRUE(fs::is_directory(m_appDir / "Work"));
    EXPECT_TRUE(fs::is_empty(m_appDir / "Work"));
    EXPECT_FALSE(fs::exists(m_appDir / "Work" / "safe.vt"));
}

TEST_F(CliTest, StartNewVaultDoesNotOverwriteExistingVault)
{
    Safe::Safe existing(m_appDir, "Work");
    const fs::path notePath = existing.vaultDir() / "note.txt";
    {
        std::ofstream out(notePath, std::ios::binary);
        out << "keep-me";
    }

    const CliResult result = runCli("1\nWork\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("already exists"), std::string::npos);
    std::ifstream in(notePath, std::ios::binary);
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    EXPECT_EQ(content, "keep-me");
}

TEST_F(CliTest, StartNewVaultRejectsInvalidName)
{
    const CliResult result = runCli("1\n../escape_should_not_exist\n1\nbad:name\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_EQ(countOccurrences(result.output, "Invalid vault name"), 2u);
    EXPECT_FALSE(fs::exists(m_appDir.parent_path() / "escape_should_not_exist"));
    EXPECT_FALSE(fs::exists(m_appDir / "bad:name"));
}

TEST_F(CliTest, OpenFolderListsExistingFoldersAndOpensSelected)
{
    Safe::Safe{m_appDir, "Work"};
    Safe::Safe{m_appDir, "Personal"};

    const CliResult result = runCli("2\n2\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("1. Personal"), std::string::npos);
    EXPECT_NE(result.output.find("2. Work"), std::string::npos);
    EXPECT_NE(result.output.find("Folder: Work"), std::string::npos);
    EXPECT_EQ(result.output.find("Folder: Personal"), std::string::npos);
    EXPECT_NE(result.output.find("Go back (close folder)"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, OpenedFolderKeepsNameAtTopWhenReprompted)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("2\n1\nbogus\n9\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_GE(countOccurrences(result.output, "Folder: Work"), 3u);
    EXPECT_EQ(countOccurrences(result.output, "Invalid option"), 2u);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, GoingBackFromFolderReturnsToMainMenu)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("2\n1\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_EQ(countOccurrences(result.output, "Password Vault"), 2u);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, FolderListHasGoBackOption)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("2\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("0. Go back"), std::string::npos);
    EXPECT_EQ(result.output.find("Folder: Work"), std::string::npos);
    EXPECT_EQ(countOccurrences(result.output, "Password Vault"), 2u);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, OpenFolderWithNoVaultsInformsUser)
{
    const CliResult result = runCli("2\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("No vault folders exist yet"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, FolderListRejectsInvalidSelection)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("2\nabc\n5\n1\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_GE(countOccurrences(result.output, "Invalid option"), 2u);
    EXPECT_NE(result.output.find("Folder: Work"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, EndsGracefullyWhenInputEnds)
{
    const CliResult result = runCli("2\n");

    EXPECT_EQ(result.exitCode, 0);
}

TEST_F(CliTest, NewVaultAppearsInFolderList)
{
    const CliResult result = runCli("1\nWork\n2\n1\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Created vault folder [Work]"), std::string::npos);
    EXPECT_NE(result.output.find("1. Work"), std::string::npos);
    EXPECT_NE(result.output.find("Folder: Work"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, ClearsTerminalBeforeEveryScreenTitle)
{
    const std::string clear{"\x1b[2J\x1b[3J\x1b[H"};
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("bogus\n2\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);

    const std::string mainTitle = clear + "========================================\nPassword Vault\n========================================\n";
    const std::string folderListTitle = clear + "========================================\nOpen a folder\n========================================\n";

    EXPECT_NE(result.output.find(mainTitle), std::string::npos);
    EXPECT_NE(result.output.find(folderListTitle), std::string::npos);
    // Initial menu, menu after invalid input, folder list, menu after going back.
    EXPECT_EQ(countOccurrences(result.output, clear), 4u);
}

TEST_F(CliTest, ClearsTerminalAndKeepsOpenedFolderTitleOnTop)
{
    const std::string clear{"\x1b[2J\x1b[3J\x1b[H"};
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("2\n1\ninvalid\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);

    const std::string folderTitle = clear + "========================================\nFolder: Work\n========================================\n";
    // Shown once when opening and once more after the invalid option is rejected.
    EXPECT_EQ(countOccurrences(result.output, folderTitle), 2u);
    // Main menu, folder list, folder, folder redraw, main menu.
    EXPECT_EQ(countOccurrences(result.output, clear), 5u);

    // The action result appears on the redrawn screen, below the title and above the options.
    const std::size_t noticePosition = result.output.find("Invalid option. Please choose a number from the menu.");
    ASSERT_NE(noticePosition, std::string::npos);
    EXPECT_NE(result.output.find("0. Go back (close folder)", noticePosition), std::string::npos);
}

TEST_F(CliTest, VaultShowsCreateAndOpenSafeOptions)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("2\n1\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("1. Create a new safe"), std::string::npos);
    EXPECT_NE(result.output.find("2. Open a safe"), std::string::npos);
    EXPECT_NE(result.output.find("0. Go back (close folder)"), std::string::npos);
}

TEST_F(CliTest, CreatesNewSafeInOpenedVault)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("2\n1\n1\nPersonal.vt\npersonal-pass\npersonal-pass\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    ASSERT_TRUE(fs::is_regular_file(m_appDir / "Work" / "Personal.vt"));
    EXPECT_NE(result.output.find("Encrypting safe ["), std::string::npos);
    EXPECT_NE(result.output.find("\r\x1b[2K"), std::string::npos);
    EXPECT_EQ(result.output.find("100%"), std::string::npos);
    EXPECT_NE(result.output.find("Created safe [Personal.vt] in vault [Work]"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "Personal.vt", "personal-pass");
    EXPECT_TRUE(contents.apps.empty());
    EXPECT_THROW((void)Safe::SafeFile::load(m_appDir / "Work" / "Personal.vt", "wrong-pass"),
        Safe::AuthenticationError);

    std::ifstream in(m_appDir / "Work" / "Personal.vt", std::ios::binary);
    const std::string fileText((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    EXPECT_NE(fileText.find("\"version\": 0.2"), std::string::npos);
    EXPECT_EQ(fileText.find("personal-pass"), std::string::npos);
}

TEST_F(CliTest, RejectsEmptyPasswordWhenCreatingSafe)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("2\n1\n1\nPersonal.vt\n\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Password cannot be empty."), std::string::npos);
    EXPECT_FALSE(fs::exists(m_appDir / "Work" / "Personal.vt"));
    EXPECT_TRUE(fs::is_empty(m_appDir / "Work"));
}

TEST_F(CliTest, CreatedSafeDoesNotOverwriteExistingContent)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "original-pass");
    {
        std::ofstream out(work.vaultFile(), std::ios::binary | std::ios::trunc);
        out << "keep-me";
    }

    const CliResult result = runCli("2\n1\n1\nsafe.vt\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("already exists"), std::string::npos);
    std::ifstream in(work.vaultFile(), std::ios::binary);
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    EXPECT_EQ(content, "keep-me");
}

TEST_F(CliTest, RejectsInvalidSafeNames)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli(
        "2\n1\n1\nnotes.txt\n1\nbad:name.vt\n1\n../escape.vt\n1\nCON.vt\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_EQ(countOccurrences(result.output, "Invalid safe name"), 4u);
    EXPECT_FALSE(fs::exists(m_appDir / "Work" / "notes.txt"));
    EXPECT_FALSE(fs::exists(m_appDir / "Vault" / "escape.vt"));
    EXPECT_FALSE(fs::exists(m_appDir / "escape.vt"));

    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(m_appDir / "Work"))
    {
        files.push_back(entry.path().filename());
    }
    EXPECT_TRUE(files.empty());
}

TEST_F(CliTest, OpenSafeInEmptyVaultInformsUser)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli("2\n1\n2\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("No safes exist yet in vault [Work]. Create a new safe first."),
        std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, CreatesFirstSafeInNewlyCreatedVault)
{
    const CliResult result = runCli(
        "1\nWork\n2\n1\n1\nPersonal.vt\npersonal-pass\npersonal-pass\n2\n1\npersonal-pass\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    ASSERT_TRUE(fs::is_regular_file(m_appDir / "Work" / "Personal.vt"));
    EXPECT_NE(result.output.find("Created vault folder [Work]"), std::string::npos);
    EXPECT_NE(result.output.find("Created safe [Personal.vt] in vault [Work]"), std::string::npos);
    EXPECT_NE(result.output.find("Folder: Work > Safe: Personal.vt"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "Personal.vt", "personal-pass");
    EXPECT_TRUE(contents.apps.empty());
}

TEST_F(CliTest, OpensExistingSafeAndShowsVaultAndSafeNames)
{
    const std::string clear{"\x1b[2J\x1b[3J\x1b[H"};
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("Personal.vt", "personal-pass");
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli("2\n1\n2\n1\npersonal-pass\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Decrypting safe ["), std::string::npos);
    EXPECT_NE(result.output.find("\r\x1b[2K"), std::string::npos);
    EXPECT_EQ(result.output.find("100%"), std::string::npos);

    const std::string safeListTitle =
        clear + "========================================\nFolder: Work > Open a safe\n========================================\n";
    const std::string safeTitle =
        clear + "========================================\nFolder: Work > Safe: Personal.vt\n========================================\n";

    EXPECT_NE(result.output.find(safeListTitle), std::string::npos);
    EXPECT_NE(result.output.find(safeTitle), std::string::npos);
    EXPECT_NE(result.output.find("1. Personal.vt"), std::string::npos);
    EXPECT_NE(result.output.find("2. safe.vt"), std::string::npos);
    EXPECT_NE(result.output.find("0. Go back (close safe)"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, SafeListRejectsInvalidSelectionAndKeepsTitle)
{
    const std::string clear{"\x1b[2J\x1b[3J\x1b[H"};
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli("2\n1\n2\nbogus\n9\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_EQ(countOccurrences(result.output, "Invalid option"), 2u);

    const std::string safeListTitle =
        clear + "========================================\nFolder: Work > Open a safe\n========================================\n";
    // Initial safe list plus one redraw for each invalid selection.
    EXPECT_EQ(countOccurrences(result.output, safeListTitle), 3u);
    EXPECT_EQ(result.output.find("Folder: Work > Safe:"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, GoingBackFromSafeReturnsToVaultFolder)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli("2\n1\n2\n1\nvault-pass\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);

    const std::size_t safeTitlePosition = result.output.find("Folder: Work > Safe: safe.vt");
    ASSERT_NE(safeTitlePosition, std::string::npos);
    const std::size_t folderViewAfterSafe = result.output.find("0. Go back (close folder)", safeTitlePosition);
    EXPECT_NE(folderViewAfterSafe, std::string::npos);
    EXPECT_NE(result.output.find("Goodbye.", folderViewAfterSafe), std::string::npos);
}

TEST_F(CliTest, RequiresCorrectPasswordToOpenSafe)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli("2\n1\n2\n1\nwrong-pass\n1\nvault-pass\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);

    const std::size_t wrongPasswordPosition = result.output.find("Incorrect password for safe [safe.vt]");
    ASSERT_NE(wrongPasswordPosition, std::string::npos);
    const std::size_t openedSafePosition = result.output.find("Folder: Work > Safe: safe.vt");
    ASSERT_NE(openedSafePosition, std::string::npos);
    EXPECT_LT(wrongPasswordPosition, openedSafePosition);
    EXPECT_EQ(countOccurrences(result.output, "Folder: Work > Safe: safe.vt"), 1u);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, CannotOpenSafeWithWrongPassword)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli("2\n1\n2\n1\nwrong-pass\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Incorrect password for safe [safe.vt]"), std::string::npos);
    EXPECT_EQ(result.output.find("Folder: Work > Safe: safe.vt"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, CorruptedSafeFileShowsCouldNotOpenNotice)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("Broken.vt", "vault-pass");
    {
        std::ofstream out(work.vaultDir() / "Broken.vt", std::ios::binary | std::ios::trunc);
        out << "not json";
    }

    const CliResult result = runCli("2\n1\n2\n1\nanything\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Could not open safe [Broken.vt]"), std::string::npos);
    EXPECT_EQ(result.output.find("Folder: Work > Safe: Broken.vt"), std::string::npos);
    EXPECT_EQ(result.output.find("Incorrect password"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, ShowsPasswordStrengthOnlyWhenCreatingSafe)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("Strong.vt", "Abcdefgh123!x");

    const CliResult result = runCli(
        "2\n1\n1\nWeak.vt\n123\n123\n2\n1\nAbcdefgh123!x\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    ASSERT_TRUE(fs::is_regular_file(m_appDir / "Work" / "Weak.vt"));
    EXPECT_NE(result.output.find("Created safe [Weak.vt] in vault [Work]"), std::string::npos);
    EXPECT_NE(result.output.find("Folder: Work > Safe: Strong.vt"), std::string::npos);

    // Weak password "123": short, only numbers, and no letters for the case row.
    const std::string weakLength = "Length: \x1b[31mWeak\x1b[0m (3 characters)";
    const std::string weakContent =
        "Content: \x1b[31mWeak\x1b[0m (\x1b[31mletters\x1b[0m, "
        "\x1b[32mnumbers\x1b[0m, \x1b[31msymbols\x1b[0m)";
    const std::string weakCase = "Case: \x1b[31mWeak\x1b[0m (no letters)";
    const std::string weakPattern = "Pattern: None";
    EXPECT_NE(result.output.find(weakLength), std::string::npos);
    EXPECT_NE(result.output.find(weakContent), std::string::npos);
    EXPECT_NE(result.output.find(weakCase), std::string::npos);
    EXPECT_NE(result.output.find(weakPattern), std::string::npos);

    // Opening an existing safe with a strong password must not show strength.
    const std::string strongLength = "Length: \x1b[32mGood\x1b[0m (13 characters)";
    const std::string strongContent =
        "Content: \x1b[32mStrong\x1b[0m (\x1b[32mletters\x1b[0m, "
        "\x1b[32mnumbers\x1b[0m, \x1b[32msymbols\x1b[0m)";
    const std::string strongCase =
        "Case: \x1b[32mStrong\x1b[0m (uppercase and lowercase)";
    EXPECT_EQ(result.output.find(strongLength), std::string::npos);
    EXPECT_EQ(result.output.find(strongContent), std::string::npos);
    EXPECT_EQ(result.output.find(strongCase), std::string::npos);

    // Only the initial new-password entry shows strength; confirmation and opening do not.
    EXPECT_EQ(countOccurrences(result.output, "Length: "), 1u);
    EXPECT_EQ(countOccurrences(result.output, "Content: "), 1u);
    EXPECT_EQ(countOccurrences(result.output, "Case: "), 1u);
    EXPECT_EQ(countOccurrences(result.output, "Pattern: "), 1u);

    const std::size_t createPrompt = result.output.find("Enter a password for the new safe: ");
    const std::size_t confirmPrompt = result.output.find("Confirm the password for the new safe: ");
    const std::size_t openPrompt = result.output.find("Enter the password for safe [Strong.vt]: ");
    ASSERT_NE(createPrompt, std::string::npos);
    ASSERT_NE(confirmPrompt, std::string::npos);
    ASSERT_NE(openPrompt, std::string::npos);

    const std::size_t weakLengthPosition = result.output.find(weakLength);
    const std::size_t weakContentPosition = result.output.find(weakContent);
    const std::size_t weakCasePosition = result.output.find(weakCase);
    const std::size_t weakPatternPosition = result.output.find(weakPattern);
    ASSERT_NE(weakPatternPosition, std::string::npos);
    EXPECT_LT(weakLengthPosition, weakContentPosition);
    EXPECT_LT(weakContentPosition, weakCasePosition);
    EXPECT_LT(weakCasePosition, weakPatternPosition);
    EXPECT_LT(weakPatternPosition, createPrompt);
    EXPECT_LT(createPrompt, confirmPrompt);
    EXPECT_LT(confirmPrompt, openPrompt);
    EXPECT_EQ(result.output.find("Length: ", createPrompt), std::string::npos);
    EXPECT_EQ(result.output.find("Content: ", createPrompt), std::string::npos);
    EXPECT_EQ(result.output.find("Case: ", createPrompt), std::string::npos);
    EXPECT_EQ(result.output.find("Pattern: ", createPrompt), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "Weak.vt", "123");
    EXPECT_TRUE(contents.apps.empty());
}

TEST_F(CliTest, ShowsLetterCaseStrengthForSingleAndMixedCasePasswords)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli(
        "2\n1\n1\nLower.vt\nabcdefgh\nabcdefgh\n"
        "1\nMixed.vt\nAbcdefgh\nAbcdefgh\n"
        "0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    ASSERT_TRUE(fs::is_regular_file(m_appDir / "Work" / "Lower.vt"));
    ASSERT_TRUE(fs::is_regular_file(m_appDir / "Work" / "Mixed.vt"));
    EXPECT_NE(result.output.find("Case: \x1b[31mWeak\x1b[0m (lowercase only)"),
        std::string::npos);
    EXPECT_NE(result.output.find("Case: \x1b[32mStrong\x1b[0m (uppercase and lowercase)"),
        std::string::npos);
}

TEST_F(CliTest, ShowsPatternWarningWithoutChangingStrength)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli(
        "2\n1\n1\nPattern.vt\npassword9876\npassword9876\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    ASSERT_TRUE(fs::is_regular_file(m_appDir / "Work" / "Pattern.vt"));
    EXPECT_NE(result.output.find("Created safe [Pattern.vt] in vault [Work]"), std::string::npos);

    const std::string length = "Length: \x1b[33mMedium\x1b[0m (12 characters)";
    const std::string content =
        "Content: \x1b[33mMedium\x1b[0m (\x1b[32mletters\x1b[0m, "
        "\x1b[32mnumbers\x1b[0m, \x1b[31msymbols\x1b[0m)";
    const std::string letterCase = "Case: \x1b[31mWeak\x1b[0m (lowercase only)";
    const std::string pattern =
        "Pattern: \x1b[33mWarning (Contains a common password or word (+1 more))\x1b[0m";

    const std::size_t lengthPosition = result.output.find(length);
    const std::size_t contentPosition = result.output.find(content);
    const std::size_t casePosition = result.output.find(letterCase);
    const std::size_t patternPosition = result.output.find(pattern);
    const std::size_t promptPosition =
        result.output.find("Enter a password for the new safe: ");
    ASSERT_NE(lengthPosition, std::string::npos);
    ASSERT_NE(contentPosition, std::string::npos);
    ASSERT_NE(casePosition, std::string::npos);
    ASSERT_NE(patternPosition, std::string::npos);
    ASSERT_NE(promptPosition, std::string::npos);
    EXPECT_LT(lengthPosition, contentPosition);
    EXPECT_LT(contentPosition, casePosition);
    EXPECT_LT(casePosition, patternPosition);
    EXPECT_LT(patternPosition, promptPosition);
    EXPECT_EQ(countOccurrences(result.output, "Pattern: "), 1u);
    EXPECT_EQ(result.output.find("Pattern: ", promptPosition), std::string::npos);
}

TEST_F(CliTest, MismatchedPasswordsAskToRetryAndSucceed)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli(
        "2\n1\n1\nRetry.vt\nfirst-pass\nsecond-pass\ny\nfirst-pass\nfirst-pass\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    ASSERT_TRUE(fs::is_regular_file(m_appDir / "Work" / "Retry.vt"));
    EXPECT_NE(result.output.find("Passwords do not match."), std::string::npos);
    EXPECT_NE(result.output.find("Do you want to retry entering the password? (y/n): "),
        std::string::npos);
    EXPECT_NE(result.output.find("Created safe [Retry.vt] in vault [Work]"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);

    // Each of the two attempts shows strength only for the initial entry, never confirmation.
    EXPECT_EQ(countOccurrences(result.output, "Length: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Content: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Case: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Pattern: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Confirm the password for the new safe: "), 2u);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "Retry.vt", "first-pass");
    EXPECT_TRUE(contents.apps.empty());
    EXPECT_THROW((void)Safe::SafeFile::load(m_appDir / "Work" / "Retry.vt", "second-pass"),
        Safe::AuthenticationError);
}

TEST_F(CliTest, MismatchedPasswordsDecliningRetryCancelsCreation)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli(
        "2\n1\n1\nCancelled.vt\nfirst-pass\nsecond-pass\nn\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_FALSE(fs::exists(m_appDir / "Work" / "Cancelled.vt"));
    EXPECT_TRUE(fs::is_empty(m_appDir / "Work"));
    EXPECT_NE(result.output.find("Passwords do not match."), std::string::npos);
    EXPECT_NE(result.output.find("Safe [Cancelled.vt] was not created."), std::string::npos);
    EXPECT_EQ(result.output.find("Created safe [Cancelled.vt]"), std::string::npos);
    EXPECT_NE(result.output.find("Folder: Work"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, RetryPromptRejectsNonYesNoAnswers)
{
    Safe::Safe{m_appDir, "Work"};

    const CliResult result = runCli(
        "2\n1\n1\nCancelled.vt\nfirst-pass\nsecond-pass\nmaybe\nno\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_FALSE(fs::exists(m_appDir / "Work" / "Cancelled.vt"));
    EXPECT_NE(result.output.find("Please answer yes or no."), std::string::npos);
    EXPECT_EQ(countOccurrences(result.output, "Do you want to retry entering the password? (y/n): "), 2u);
    EXPECT_NE(result.output.find("Safe [Cancelled.vt] was not created."), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, OpenedSafeOffersAppListAndAddApp)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "2\nGitHub\nalice\n1\napp-pass-123\napp-pass-123\n"
        "Work account used for code hosting and package access.\n"
        "1\nbogus\n9\n1\nbogus\n0\n0\n"
        "0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Decrypting safe ["), std::string::npos);
    EXPECT_NE(result.output.find("Encrypting safe ["), std::string::npos);
    EXPECT_NE(result.output.find("\r\x1b[2K"), std::string::npos);
    EXPECT_EQ(result.output.find("100%"), std::string::npos);
    EXPECT_NE(result.output.find("1. Check the safe app list"), std::string::npos);
    EXPECT_NE(result.output.find("2. Add a new app"), std::string::npos);
    EXPECT_NE(result.output.find("Enter a password for app [GitHub]: "), std::string::npos);
    EXPECT_NE(result.output.find("Confirm the password for app [GitHub]: "), std::string::npos);
    EXPECT_NE(result.output.find("Enter additional information for app [GitHub]: "),
        std::string::npos);
    EXPECT_NE(result.output.find("Added app [GitHub] to safe [safe.vt]"), std::string::npos);

    // App list screen keeps the folder and safe names in the title and lists the app.
    const std::string clear{"\x1b[2J\x1b[3J\x1b[H"};
    const std::string appListTitle =
        clear + "========================================\nFolder: Work > Safe: safe.vt > App list\n========================================\n";
    EXPECT_NE(result.output.find(appListTitle), std::string::npos);
    EXPECT_NE(result.output.find("1. GitHub"), std::string::npos);

    // Opening the app shows its username and password with a flush-left Go back option first.
    const std::string appEntryTitle =
        clear + "========================================\nFolder: Work > Safe: safe.vt > App: GitHub\n========================================\n";
    const std::size_t appEntryPosition = result.output.find(appEntryTitle);
    ASSERT_NE(appEntryPosition, std::string::npos);
    EXPECT_NE(result.output.find("Username: alice", appEntryPosition), std::string::npos);
    const std::size_t passwordPosition = result.output.find("Password: app-pass-123", appEntryPosition);
    ASSERT_NE(passwordPosition, std::string::npos);
    const std::size_t informationPosition = result.output.find(
        "Additional information: Work account used for code hosting and package access.",
        appEntryPosition);
    ASSERT_NE(informationPosition, std::string::npos);
    EXPECT_LT(passwordPosition, informationPosition);
    const std::size_t appEntryEnd = result.output.find("Choose an option: ", appEntryPosition);
    ASSERT_NE(appEntryEnd, std::string::npos);
    const std::string appEntryBlock = result.output.substr(appEntryPosition, appEntryEnd - appEntryPosition);
    EXPECT_NE(appEntryBlock.find("\n0. Go back\n"), std::string::npos);
    EXPECT_EQ(appEntryBlock.find("  0. Go back"), std::string::npos);

    // Invalid selections on the app list and the app entry screen are rejected.
    EXPECT_EQ(countOccurrences(result.output, "Invalid option"), 3u);

    // Strength is shown only when creating the new app password, not for confirmation
    // and not when opening the safe.
    EXPECT_EQ(countOccurrences(result.output, "Length: "), 1u);
    EXPECT_EQ(countOccurrences(result.output, "Content: "), 1u);
    EXPECT_EQ(countOccurrences(result.output, "Case: "), 1u);
    EXPECT_EQ(countOccurrences(result.output, "Pattern: "), 1u);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 1u);
    ASSERT_TRUE(contents.apps.contains("GitHub"));
    EXPECT_EQ(contents.apps.at("GitHub").username, "alice");
    EXPECT_EQ(contents.apps.at("GitHub").password, "app-pass-123");
    EXPECT_EQ(contents.apps.at("GitHub").additionalInformation,
        "Work account used for code hosting and package access.");

    // The added credentials are saved encrypted, not in plaintext.
    std::ifstream in(m_appDir / "Work" / "safe.vt", std::ios::binary);
    const std::string fileText((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    EXPECT_EQ(fileText.find("app-pass-123"), std::string::npos);
    EXPECT_EQ(fileText.find("alice"), std::string::npos);
    EXPECT_EQ(fileText.find("Work account used"), std::string::npos);
}

TEST_F(CliTest, CheckingEmptyAppListShowsNotice)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli("2\n1\n2\n1\nvault-pass\n1\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Safe [safe.vt] has no apps yet."), std::string::npos);
    EXPECT_EQ(result.output.find("App list"), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);
}

TEST_F(CliTest, AddingAppRejectsEmptyOrDuplicateFields)
{
    Safe::Safe work{m_appDir, "Work"};
    Safe::SafeContents initial;
    initial.apps["GitHub"] = {"alice", "hunter2", "Existing account"};
    Safe::SafeFile::save(work.vaultDir() / "safe.vt", initial, "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "2\n\n"
        "2\nGitHub\n"
        "2\nGitLab\n\n"
        "2\nBitbucket\nbob\n1\n\n"
        "0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("App name cannot be empty."), std::string::npos);
    EXPECT_NE(result.output.find("An app named [GitHub] already exists in safe [safe.vt]"), std::string::npos);
    EXPECT_NE(result.output.find("Username cannot be empty."), std::string::npos);
    EXPECT_NE(result.output.find("Password cannot be empty."), std::string::npos);
    EXPECT_EQ(result.output.find("Added app"), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    EXPECT_EQ(contents.apps.size(), 1u);
    EXPECT_EQ(contents.apps.at("GitHub"), (Safe::AppEntry{"alice", "hunter2", "Existing account"}));
}

TEST_F(CliTest, AddingAppAllowsEmptyAdditionalInformation)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "2\nGitHub\nalice\n1\napp-pass-123\napp-pass-123\n\n"
        "1\n1\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Enter additional information for app [GitHub]: "),
        std::string::npos);
    EXPECT_NE(result.output.find("Added app [GitHub] to safe [safe.vt]"), std::string::npos);
    EXPECT_NE(result.output.find("Additional information: \n"), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 1u);
    EXPECT_EQ(contents.apps.at("GitHub"), (Safe::AppEntry{"alice", "app-pass-123", ""}));
}

TEST_F(CliTest, MismatchedAppPasswordsAskToRetryAndSucceed)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "2\nGitHub\nalice\n1\nfirst-pass\nsecond-pass\ny\ncorrect-pass\ncorrect-pass\n"
        "Recovery codes are kept in the desk drawer.\n"
        "0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Passwords do not match."), std::string::npos);
    EXPECT_NE(result.output.find("Do you want to retry entering the password? (y/n): "),
        std::string::npos);
    EXPECT_NE(result.output.find("Added app [GitHub] to safe [safe.vt]"), std::string::npos);

    // Strength is shown for each initial entry attempt, never for confirmations.
    EXPECT_EQ(countOccurrences(result.output, "Length: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Content: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Case: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Pattern: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Enter a password for app [GitHub]: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Confirm the password for app [GitHub]: "), 2u);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 1u);
    EXPECT_EQ(contents.apps.at("GitHub"),
        (Safe::AppEntry{"alice", "correct-pass", "Recovery codes are kept in the desk drawer."}));
}

TEST_F(CliTest, MismatchedAppPasswordsDecliningRetryDoesNotAddApp)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "2\nGitHub\nalice\n1\nfirst-pass\nsecond-pass\nmaybe\nno\n"
        "0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Passwords do not match."), std::string::npos);
    EXPECT_NE(result.output.find("Please answer yes or no."), std::string::npos);
    EXPECT_EQ(countOccurrences(result.output, "Do you want to retry entering the password? (y/n): "), 2u);
    EXPECT_NE(result.output.find("Passwords do not match. App [GitHub] was not added to safe [safe.vt]."),
        std::string::npos);
    EXPECT_EQ(result.output.find("Added app"), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    EXPECT_TRUE(contents.apps.empty());
}

TEST_F(CliTest, EditingAppUpdatesFieldsWithoutChangingItsName)
{
    Safe::Safe work{m_appDir, "Work"};
    Safe::SafeContents initial;
    initial.apps["GitHub"] = {"alice", "hunter2", "Existing account"};
    Safe::SafeFile::save(work.vaultDir() / "safe.vt", initial, "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "1\n1\n"
        "1\n"
        "alice-new\n"
        "2\nnew-pass-456\nnew-pass-456\n"
        "n\nUpdated account note\n"
        "0\n0\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("1. Edit app"), std::string::npos);
    EXPECT_NE(result.output.find("Edit app [GitHub] (the app name cannot be changed)"),
        std::string::npos);
    EXPECT_NE(result.output.find("Updated app [GitHub] in safe [safe.vt]"), std::string::npos);
    EXPECT_NE(result.output.find("Username: alice-new"), std::string::npos);
    EXPECT_NE(result.output.find("Password: new-pass-456"), std::string::npos);
    EXPECT_NE(result.output.find("Additional information: Updated account note"),
        std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 1u);
    ASSERT_TRUE(contents.apps.contains("GitHub"));
    EXPECT_EQ(contents.apps.at("GitHub"),
        (Safe::AppEntry{"alice-new", "new-pass-456", "Updated account note"}));

    std::ifstream in(m_appDir / "Work" / "safe.vt", std::ios::binary);
    const std::string fileText((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    EXPECT_EQ(fileText.find("new-pass-456"), std::string::npos);
    EXPECT_EQ(fileText.find("alice-new"), std::string::npos);
    EXPECT_EQ(fileText.find("Updated account note"), std::string::npos);
}

TEST_F(CliTest, EditingAppCanKeepPasswordAndClearAdditionalInformation)
{
    Safe::Safe work{m_appDir, "Work"};
    Safe::SafeContents initial;
    initial.apps["GitHub"] = {"alice", "hunter2", "Existing account"};
    Safe::SafeFile::save(work.vaultDir() / "safe.vt", initial, "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "1\n1\n"
        "1\n"
        "\n"
        "9\n1\n"
        "n\n\n"
        "0\n0\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("1. Keep the current password"), std::string::npos);
    EXPECT_EQ(countOccurrences(result.output, "Set the password for app [GitHub]:"), 2u);
    EXPECT_NE(result.output.find("Updated app [GitHub] in safe [safe.vt]"), std::string::npos);
    EXPECT_NE(result.output.find("Additional information: \n"), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 1u);
    EXPECT_EQ(contents.apps.at("GitHub"), (Safe::AppEntry{"alice", "hunter2", ""}));
}

TEST_F(CliTest, EditingAppCancelAndPasswordMismatchLeaveEntryUnchanged)
{
    Safe::Safe work{m_appDir, "Work"};
    Safe::SafeContents initial;
    initial.apps["GitHub"] = {"alice", "hunter2", "Existing account"};
    Safe::SafeFile::save(work.vaultDir() / "safe.vt", initial, "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "1\n1\n"
        "1\nchanged-user\n0\n"
        "1\nchanged-user\n"
        "2\nfirst-pass\nsecond-pass\nmaybe\nno\n"
        "0\n0\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Passwords do not match."), std::string::npos);
    EXPECT_NE(result.output.find("Please answer yes or no."), std::string::npos);
    EXPECT_NE(result.output.find(
        "Passwords do not match. App [GitHub] was not updated in safe [safe.vt]."),
        std::string::npos);
    EXPECT_EQ(result.output.find("Updated app"), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 1u);
    EXPECT_EQ(contents.apps.at("GitHub"), (Safe::AppEntry{"alice", "hunter2", "Existing account"}));
}

TEST_F(CliTest, EditingAppCanGenerateNewPassword)
{
    Safe::Safe work{m_appDir, "Work"};
    Safe::SafeContents initial;
    initial.apps["GitHub"] = {"alice", "hunter2", "Existing account"};
    Safe::SafeFile::save(work.vaultDir() / "safe.vt", initial, "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "1\n1\n"
        "1\n"
        "\n"
        "3\n2\ny\n"
        "y\n"
        "0\n0\n0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("3. Generate a new password"), std::string::npos);
    EXPECT_NE(result.output.find("Updated app [GitHub] in safe [safe.vt]"), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 1u);
    const Safe::AppEntry& entry = contents.apps.at("GitHub");
    EXPECT_EQ(entry.username, "alice");
    EXPECT_EQ(entry.additionalInformation, "Existing account");
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength(entry.password);
    EXPECT_EQ(entry.password.size(), 10u);
    EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Medium);
    EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Medium);
    EXPECT_TRUE(strength.hasLetters);
    EXPECT_TRUE(strength.hasNumbers);
    EXPECT_FALSE(strength.hasSymbols);
}

TEST_F(CliTest, GeneratedPasswordsMatchSelectedDifficulty)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "2\nGenWeak\nalice\n2\n1\ny\nWeak app info\n"
        "2\nGenMedium\nbob\n2\n2\ny\nMedium app info\n"
        "2\nGenStrong\ncarol\n2\n3\ny\nStrong app info\n"
        "0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_EQ(countOccurrences(result.output, "Generated password: "), 3u);
    EXPECT_EQ(countOccurrences(result.output, "Accept this password? (y/n): "), 3u);
    EXPECT_EQ(countOccurrences(result.output, "Length: "), 3u);
    EXPECT_EQ(countOccurrences(result.output, "Content: "), 3u);
    EXPECT_EQ(countOccurrences(result.output, "Case: "), 3u);
    EXPECT_EQ(countOccurrences(result.output, "Pattern: "), 3u);
    EXPECT_EQ(countOccurrences(result.output, "Pattern: None"), 3u);
    EXPECT_EQ(countOccurrences(result.output, "Confirm the password for app ["), 0u);
    EXPECT_NE(result.output.find("Added app [GenWeak] to safe [safe.vt]"), std::string::npos);
    EXPECT_NE(result.output.find("Added app [GenMedium] to safe [safe.vt]"), std::string::npos);
    EXPECT_NE(result.output.find("Added app [GenStrong] to safe [safe.vt]"), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 3u);
    EXPECT_EQ(contents.apps.at("GenWeak").username, "alice");
    EXPECT_EQ(contents.apps.at("GenWeak").additionalInformation, "Weak app info");
    EXPECT_EQ(contents.apps.at("GenMedium").username, "bob");
    EXPECT_EQ(contents.apps.at("GenMedium").additionalInformation, "Medium app info");
    EXPECT_EQ(contents.apps.at("GenStrong").username, "carol");
    EXPECT_EQ(contents.apps.at("GenStrong").additionalInformation, "Strong app info");

    const std::string weak = contents.apps.at("GenWeak").password;
    const Core::PasswordStrength weakStrength = Core::evaluatePasswordStrength(weak);
    EXPECT_EQ(weak.size(), 7u);
    EXPECT_EQ(weakStrength.lengthLevel, Core::StrengthLevel::Weak);
    EXPECT_EQ(weakStrength.contentLevel, Core::StrengthLevel::Weak);
    EXPECT_EQ(weakStrength.caseLevel, Core::StrengthLevel::Weak);
    EXPECT_TRUE(weakStrength.hasLetters);
    EXPECT_FALSE(weakStrength.hasNumbers);
    EXPECT_FALSE(weakStrength.hasSymbols);
    EXPECT_NE(result.output.find("Generated password: " + weak), std::string::npos);
    EXPECT_NE(result.output.find("Case: \x1b[31mWeak\x1b[0m (lowercase only)"),
        std::string::npos);

    const std::string medium = contents.apps.at("GenMedium").password;
    const Core::PasswordStrength mediumStrength = Core::evaluatePasswordStrength(medium);
    EXPECT_EQ(medium.size(), 10u);
    EXPECT_EQ(mediumStrength.lengthLevel, Core::StrengthLevel::Medium);
    EXPECT_EQ(mediumStrength.contentLevel, Core::StrengthLevel::Medium);
    EXPECT_EQ(mediumStrength.caseLevel, Core::StrengthLevel::Strong);
    EXPECT_TRUE(mediumStrength.hasLetters);
    EXPECT_TRUE(mediumStrength.hasNumbers);
    EXPECT_FALSE(mediumStrength.hasSymbols);
    EXPECT_NE(result.output.find("Generated password: " + medium), std::string::npos);

    const std::string strong = contents.apps.at("GenStrong").password;
    const Core::PasswordStrength strongStrength = Core::evaluatePasswordStrength(strong);
    EXPECT_EQ(strong.size(), 16u);
    EXPECT_EQ(strongStrength.lengthLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(strongStrength.contentLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(strongStrength.caseLevel, Core::StrengthLevel::Strong);
    EXPECT_TRUE(strongStrength.hasLetters);
    EXPECT_TRUE(strongStrength.hasNumbers);
    EXPECT_TRUE(strongStrength.hasSymbols);
    EXPECT_NE(result.output.find("Generated password: " + strong), std::string::npos);
    EXPECT_EQ(countOccurrences(result.output,
        "Case: \x1b[32mStrong\x1b[0m (uppercase and lowercase)"), 2u);
}

TEST_F(CliTest, ComplexGenerationUsesCustomLengthAndCharacterTypes)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "2\nGenComplex\nalice\n2\n4\n"
        "9\n"
        "5\nabc\n"
        "5\n0\n"
        "1\n2\n3\n4\n"
        "5\n12\n"
        "6\n"
        "1\n3\n"
        "6\nn\n"
        "6\ny\n"
        "Complex app info\n"
        "0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("4. Complex generation (choose length and character types)"),
        std::string::npos);
    EXPECT_NE(result.output.find("Complex password generation for app [GenComplex]:"),
        std::string::npos);
    EXPECT_EQ(countOccurrences(result.output, "Invalid option. Please choose a number from the menu."), 1u);
    EXPECT_EQ(countOccurrences(result.output,
        "Invalid length. Please enter a number between 1 and 128."), 2u);
    EXPECT_NE(result.output.find("Could not generate password: Select at least one character type."),
        std::string::npos);
    EXPECT_NE(result.output.find("1. Lowercase letters [off]"), std::string::npos);
    EXPECT_NE(result.output.find("1. Lowercase letters [on]"), std::string::npos);
    EXPECT_NE(result.output.find("3. Numbers [on]"), std::string::npos);
    EXPECT_NE(result.output.find("2. Uppercase letters [off]"), std::string::npos);
    EXPECT_NE(result.output.find("4. Symbols [off]"), std::string::npos);
    EXPECT_NE(result.output.find("5. Password length: 12"), std::string::npos);
    EXPECT_EQ(countOccurrences(result.output, "Generated password: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Accept this password? (y/n): "), 2u);
    EXPECT_NE(result.output.find("Added app [GenComplex] to safe [safe.vt]"), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 1u);
    const Safe::AppEntry& entry = contents.apps.at("GenComplex");
    EXPECT_EQ(entry.username, "alice");
    EXPECT_EQ(entry.additionalInformation, "Complex app info");
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength(entry.password);
    EXPECT_EQ(entry.password.size(), 12u);
    EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Medium);
    EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Medium);
    EXPECT_EQ(strength.caseLevel, Core::StrengthLevel::Weak);
    EXPECT_TRUE(strength.hasLowercase);
    EXPECT_FALSE(strength.hasUppercase);
    EXPECT_TRUE(strength.hasNumbers);
    EXPECT_FALSE(strength.hasSymbols);
    for (const char character : entry.password)
    {
        const unsigned char byte = static_cast<unsigned char>(character);
        EXPECT_TRUE(std::islower(byte) != 0 || std::isdigit(byte) != 0);
    }
    EXPECT_NE(result.output.find("Generated password: " + entry.password), std::string::npos);
    EXPECT_NE(result.output.find("Length: \x1b[33mMedium\x1b[0m (12 characters)"),
        std::string::npos);
    EXPECT_NE(result.output.find("Content: \x1b[33mMedium\x1b[0m (\x1b[32mletters\x1b[0m, "
        "\x1b[32mnumbers\x1b[0m, \x1b[31msymbols\x1b[0m)"), std::string::npos);
    EXPECT_NE(result.output.find("Case: \x1b[31mWeak\x1b[0m (lowercase only)"),
        std::string::npos);
    EXPECT_EQ(countOccurrences(result.output, "Pattern: None"), 2u);
}

TEST_F(CliTest, GeneratedPasswordCanBeRejectedAndRegenerated)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "2\nGenRetry\nalice\n2\n1\nmaybe\nn\n3\ny\nStrong retry note\n"
        "0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_NE(result.output.find("Please answer yes or no."), std::string::npos);
    EXPECT_EQ(countOccurrences(result.output, "Generated password: "), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Pattern: None"), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Accept this password? (y/n): "), 3u);
    EXPECT_EQ(countOccurrences(result.output, "Confirm the password for app ["), 0u);
    EXPECT_NE(result.output.find("Added app [GenRetry] to safe [safe.vt]"), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    ASSERT_EQ(contents.apps.size(), 1u);
    EXPECT_EQ(contents.apps.at("GenRetry").additionalInformation, "Strong retry note");
    const std::string saved = contents.apps.at("GenRetry").password;
    const Core::PasswordStrength strength = Core::evaluatePasswordStrength(saved);
    EXPECT_EQ(saved.size(), 16u);
    EXPECT_EQ(strength.lengthLevel, Core::StrengthLevel::Strong);
    EXPECT_EQ(strength.contentLevel, Core::StrengthLevel::Strong);
}

TEST_F(CliTest, GeneratedPasswordMenusRejectInvalidChoicesAndGoBack)
{
    Safe::Safe work{m_appDir, "Work"};
    work.createNewSafeFile("safe.vt", "vault-pass");

    const CliResult result = runCli(
        "2\n1\n2\n1\nvault-pass\n"
        "2\nCancelGen\nalice\n9\n2\n9\n0\n0\n"
        "0\n0\n0\n");

    EXPECT_EQ(result.exitCode, 0);
    EXPECT_EQ(countOccurrences(result.output, "Invalid option. Please choose a number from the menu."), 2u);
    EXPECT_EQ(countOccurrences(result.output, "Generate a new password for app [CancelGen]:"), 2u);
    EXPECT_NE(result.output.find("Set the password for app [CancelGen]:"), std::string::npos);
    EXPECT_NE(result.output.find("Go back"), std::string::npos);
    EXPECT_EQ(result.output.find("Generated password: "), std::string::npos);
    EXPECT_NE(result.output.find("Goodbye."), std::string::npos);

    const Safe::SafeContents contents = Safe::SafeFile::load(m_appDir / "Work" / "safe.vt", "vault-pass");
    EXPECT_TRUE(contents.apps.empty());
}

TEST_F(CliTest, ProgressBarShowsFilledBarAndErasesAtCompletion)
{
    std::ostringstream out;
    {
        Cli::ProgressBar progress(out, "Encrypting safe");
        progress.update(0);
        progress.update(50);
        progress.update(100);
    }

    const std::string output = out.str();
    EXPECT_NE(output.find("Encrypting safe ["), std::string::npos);
    EXPECT_NE(output.find("]   0%"), std::string::npos);
    EXPECT_NE(output.find("############------------]  50%"), std::string::npos);
    EXPECT_EQ(output.find("100%"), std::string::npos);

    const std::string erase{"\r\x1b[2K"};
    const std::size_t lastErase = output.rfind(erase);
    ASSERT_NE(lastErase, std::string::npos);
    EXPECT_EQ(lastErase + erase.size(), output.size());
    EXPECT_EQ(countOccurrences(output, erase), 1u);
}

TEST_F(CliTest, ProgressBarErasesItselfWhenDestroyedBeforeCompletion)
{
    std::ostringstream out;
    {
        Cli::ProgressBar progress(out, "Decrypting safe");
        progress.update(25);
    }

    const std::string output = out.str();
    EXPECT_NE(output.find("Decrypting safe ["), std::string::npos);
    EXPECT_NE(output.find("]  25%"), std::string::npos);

    const std::string erase{"\r\x1b[2K"};
    ASSERT_GE(output.size(), erase.size());
    EXPECT_EQ(output.compare(output.size() - erase.size(), erase.size(), erase), 0);
}
