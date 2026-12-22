#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Safe
{
    class Safe
    {
    public:
        static constexpr std::string_view VAULT_DIR_NAME{"Vault"};
        static constexpr std::string_view INPUT_FILE_EXTENSION{".vt"};

        // Creates the default, empty vault folder next to the running executable.
        Safe();

        // Same as the default constructor, but treats baseDir as the folder
        // "where the app is". Used by tests and for embedding.
        explicit Safe(std::filesystem::path baseDir);

        // Creates a vault folder named vaultFolderName inside baseDir.
        // New vault folders start empty; safes are created after opening the vault.
        Safe(std::filesystem::path baseDir, std::string vaultFolderName);

        // Creates newFileName inside the vault folder as a JSON safe file protected
        // by password. If the file already exists it is left untouched. Throws
        // std::invalid_argument when the name is not a plain *.vt file name and
        // std::runtime_error when the filesystem fails.
        void createNewSafeFile(const std::string& newFileName, const std::string& password);

        [[nodiscard]] const std::filesystem::path& vaultDir() const noexcept { return m_vaultDir; }
        [[nodiscard]] const std::filesystem::path& vaultFile() const noexcept { return m_safeFile; }

        // Returns the vault folders directly inside baseDir, sorted by folder name.
        // Hidden folders (names starting with '.') are ignored.
        [[nodiscard]] static std::vector<std::filesystem::path> listVaultFolders(
            const std::filesystem::path& baseDir);

        // Returns the .vt files directly inside vaultDir, sorted by file name.
        [[nodiscard]] static std::vector<std::filesystem::path> listSafeFiles(
            const std::filesystem::path& vaultDir);

        // A vault folder name is a single folder name without path separators,
        // invalid Windows filename characters or reserved device names.
        [[nodiscard]] static bool isValidVaultFolderName(const std::string& folderName);

        // A safe file name is a single file name ending in .vt.
        [[nodiscard]] static bool isValidVaultFileName(const std::string& fileName);

        // Folder containing the running executable.
        [[nodiscard]] static std::filesystem::path getExecutableDirectory();

    private:
        std::filesystem::path m_vaultDir{};
        std::filesystem::path m_safeFile{};

        void createNewDirectory(const std::filesystem::path& dirPath);
    };
}
