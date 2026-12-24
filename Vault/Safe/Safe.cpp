#include "Safe.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "SafeFile.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace Safe
{
    ////////////////////////////////////////////////////////////////////////////////
    static bool hasInvalidNameCharacters(const std::string& name)
    {
        constexpr std::string_view invalidCharacters{"<>:\"/\\|?*"};
        for (const char character : name)
        {
            const auto unsignedCharacter = static_cast<unsigned char>(character);
            if (unsignedCharacter < 0x20 || invalidCharacters.find(character) != std::string_view::npos)
            {
                return true;
            }
        }
        return false;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool isReservedDeviceName(const std::string& name)
    {
        std::string baseName = name;
        const auto dotPosition = baseName.find('.');
        if (dotPosition != std::string::npos)
        {
            baseName.resize(dotPosition);
        }
        std::transform(baseName.begin(), baseName.end(), baseName.begin(),
            [](unsigned char character) { return static_cast<char>(std::toupper(character)); });

        constexpr std::array<std::string_view, 4> reservedNames{"CON", "PRN", "AUX", "NUL"};
        for (const std::string_view reserved : reservedNames)
        {
            if (baseName == reserved)
            {
                return true;
            }
        }
        return baseName.size() == 4 && (baseName.rfind("COM", 0) == 0 || baseName.rfind("LPT", 0) == 0) &&
            baseName[3] >= '1' && baseName[3] <= '9';
    }

    ////////////////////////////////////////////////////////////////////////////////
    Safe::Safe() : Safe(getExecutableDirectory()) {}

    ////////////////////////////////////////////////////////////////////////////////
    Safe::Safe(std::filesystem::path baseDir)
        : Safe(std::move(baseDir), std::string(VAULT_DIR_NAME)) {}

    ////////////////////////////////////////////////////////////////////////////////
    Safe::Safe(std::filesystem::path baseDir, std::string vaultFolderName)
    {
        if (!isValidVaultFolderName(vaultFolderName))
        {
            throw std::invalid_argument(
                "Invalid vault folder name [" + vaultFolderName +
                "]: expected a single folder name without path separators or reserved characters");
        }

        m_vaultDir = std::move(baseDir) / vaultFolderName;
        createNewDirectory(m_vaultDir);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Safe::createNewSafeFile(const std::string& newFileName, const std::string& password,
        const ProgressCallback& progress)
    {
        if (!isValidVaultFileName(newFileName))
        {
            throw std::invalid_argument(
                "Invalid vault file name [" + newFileName + "]: expected a plain file name ending in " +
                std::string(INPUT_FILE_EXTENSION));
        }

        createNewDirectory(m_vaultDir);

        const std::filesystem::path filePath = m_vaultDir / newFileName;

        std::error_code ec;
        if (std::filesystem::exists(filePath, ec))
        {
            if (ec)
            {
                throw std::runtime_error("Could not check vault file [" + filePath.string() + "]: " + ec.message());
            }

            m_safeFile = filePath;
            return;
        }

        SafeFile::save(filePath, SafeFile::create(), password, progress);
        m_safeFile = filePath;
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool Safe::isValidVaultFileName(const std::string& fileName)
    {
        if (fileName.empty())
        {
            return false;
        }

        const std::filesystem::path namePath(fileName);
        if (namePath.is_absolute() || namePath.has_root_name() || namePath.has_root_directory())
        {
            return false;
        }
        if (namePath.has_parent_path())
        {
            return false;
        }
        if (namePath.extension() != std::filesystem::path(INPUT_FILE_EXTENSION))
        {
            return false;
        }
        if (namePath.stem().empty())
        {
            return false;
        }
        if (hasInvalidNameCharacters(fileName) || isReservedDeviceName(namePath.stem().string()))
        {
            return false;
        }

        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool Safe::isValidVaultFolderName(const std::string& folderName)
    {
        if (folderName.empty() || folderName == "." || folderName == "..")
        {
            return false;
        }

        const std::filesystem::path namePath(folderName);
        if (namePath.is_absolute() || namePath.has_root_name() || namePath.has_root_directory() ||
            namePath.has_parent_path())
        {
            return false;
        }

        if (hasInvalidNameCharacters(folderName))
        {
            return false;
        }

        // Windows does not allow folder names ending with a space or a dot.
        if (folderName.back() == ' ' || folderName.back() == '.')
        {
            return false;
        }

        return !isReservedDeviceName(folderName);
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::vector<std::filesystem::path> Safe::listVaultFolders(const std::filesystem::path& baseDir)
    {
        std::vector<std::filesystem::path> folders;

        std::error_code ec;
        std::filesystem::directory_iterator iterator(baseDir, std::filesystem::directory_options::skip_permission_denied, ec);
        if (ec)
        {
            return folders;
        }

        for (const std::filesystem::directory_entry& entry : iterator)
        {
            std::error_code entryEc;
            if (!entry.is_directory(entryEc) || entryEc)
            {
                continue;
            }
            const std::string folderName = entry.path().filename().string();
            if (folderName.empty() || folderName.front() == '.')
            {
                continue;
            }
            folders.push_back(entry.path());
        }

        std::sort(folders.begin(), folders.end(),
            [](const std::filesystem::path& left, const std::filesystem::path& right)
            {
                return left.filename().string() < right.filename().string();
            });

        return folders;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::vector<std::filesystem::path> Safe::listSafeFiles(const std::filesystem::path& vaultDir)
    {
        std::vector<std::filesystem::path> safes;

        std::error_code ec;
        std::filesystem::directory_iterator iterator(
            vaultDir, std::filesystem::directory_options::skip_permission_denied, ec);
        if (ec)
        {
            return safes;
        }

        for (const std::filesystem::directory_entry& entry : iterator)
        {
            std::error_code entryEc;
            if (!entry.is_regular_file(entryEc) || entryEc)
            {
                continue;
            }
            if (entry.path().extension() == std::filesystem::path(INPUT_FILE_EXTENSION))
            {
                safes.push_back(entry.path());
            }
        }

        std::sort(safes.begin(), safes.end(),
            [](const std::filesystem::path& left, const std::filesystem::path& right)
            {
                return left.filename().string() < right.filename().string();
            });

        return safes;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Safe::createNewDirectory(const std::filesystem::path& dirPath)
    {
        std::error_code ec;
        std::filesystem::create_directories(dirPath, ec);
        if (ec)
        {
            throw std::runtime_error("Failed to create vault folder [" + dirPath.string() + "]: " + ec.message());
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::filesystem::path Safe::getExecutableDirectory()
    {
#ifdef _WIN32
        std::array<wchar_t, 32768> buffer{};
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0 || length >= buffer.size())
        {
            throw std::runtime_error("Failed to determine the path of the running executable");
        }
        return std::filesystem::path(std::wstring_view(buffer.data(), length)).parent_path();
#else
        return std::filesystem::current_path();
#endif
    }
}
