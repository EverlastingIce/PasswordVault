#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Progress.h"

namespace Safe
{
    class Safe
    {
    public:
        static constexpr std::string_view VAULT_DIR_NAME{"Vault"};
        static constexpr std::string_view INPUT_FILE_EXTENSION{".vt"};

        // Creates an empty vault folder next to the running executable.
        Safe();

        // Creates an empty "Vault" folder inside baseDir.
        explicit Safe(std::filesystem::path baseDir);

        // Creates an empty vault folder named vaultFolderName inside baseDir.
        Safe(std::filesystem::path baseDir, std::string vaultFolderName);

        // Leaves an existing file untouched. Throws std::invalid_argument for an
        // invalid *.vt file name and std::runtime_error when the filesystem fails.
        void createNewSafeFile(const std::string& newFileName, const std::string& password,
            const ProgressCallback& progress = {});

        [[nodiscard]] const std::filesystem::path& vaultDir() const noexcept { return m_vaultDir; }
        [[nodiscard]] const std::filesystem::path& vaultFile() const noexcept { return m_safeFile; }

        // Sorted by name; hidden folders (names starting with '.') are ignored.
        [[nodiscard]] static std::vector<std::filesystem::path> listVaultFolders(
            const std::filesystem::path& baseDir);

        // Sorted by file name.
        [[nodiscard]] static std::vector<std::filesystem::path> listSafeFiles(
            const std::filesystem::path& vaultDir);

        // Rejects path separators, invalid Windows filename characters and reserved device names.
        [[nodiscard]] static bool isValidVaultFolderName(const std::string& folderName);

        // Requires a plain file name ending in .vt.
        [[nodiscard]] static bool isValidVaultFileName(const std::string& fileName);

        [[nodiscard]] static std::filesystem::path getExecutableDirectory();

    private:
        std::filesystem::path m_vaultDir{};
        std::filesystem::path m_safeFile{};

        void createNewDirectory(const std::filesystem::path& dirPath);
    };
}
