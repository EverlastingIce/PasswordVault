#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "PasswordGenerator.h"
#include "PasswordPattern.h"
#include "PasswordStrength.h"
#include "SafeFile.h"

namespace Gui
{
    class VaultApp
    {
    public:
        VaultApp(HINSTANCE instance, std::filesystem::path appDir);
        ~VaultApp();

        VaultApp(const VaultApp&) = delete;
        VaultApp& operator=(const VaultApp&) = delete;

        bool create(int showCommand);
        int run();

    private:
        enum class Screen
        {
            MainMenu,
            NewVault,
            FolderList,
            OpenedFolder,
            NewSafe,
            SafeList,
            OpenSafe,
            OpenedSafe,
            AppList,
            AppEntry,
            AddApp,
            EditApp,
            GeneratePassword
        };

        enum class AppFormMode
        {
            Add,
            Edit
        };

        enum class GeneratorTab
        {
            Simple,
            Complex
        };

        enum class PasswordConfirmationResult
        {
            Matched,
            RetryRequested,
            Declined
        };

        enum class AppFormResult
        {
            Ready,
            StayOnForm,
            PasswordMismatch
        };

        struct WorkerResult
        {
            enum class Kind
            {
                CreateSafe,
                OpenSafe,
                AddApp,
                UpdateApp
            };

            Kind kind{Kind::CreateSafe};
            bool succeeded{false};
            bool authenticationFailed{false};
            std::string errorMessage{};
            std::string vaultName{};
            std::string safeName{};
            std::string appName{};
            std::string safePassword{};
            std::filesystem::path safePath{};
            Safe::SafeContents contents{};
        };

        static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
        LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
        LRESULT handleStaticColor(HDC deviceContext, HWND control) const;
        LRESULT handleDrawItem(const DRAWITEMSTRUCT& item) const;
        void handleCommand(int commandId);
        void handleGeneratorCommand(int commandId);
        void toggleGeneratorOption(int commandId);
        [[nodiscard]] bool isGeneratorOptionSelected(int commandId) const;
        void handleBack();
        void handleItem(std::size_t index);
        void requestQuit();
        void toggleTheme();
        void updateThemeBrushes();
        void handleWorkerDone();
        void handleWorkerProgress(int percent);
        void startWorker(WorkerResult::Kind kind, std::string_view busyLabel,
            std::function<void(WorkerResult&, const Safe::ProgressCallback&)> task);
        void startAppSaveWorker(WorkerResult::Kind kind, const std::string& safeName,
            const std::string& appName, const Safe::AppEntry& entry);
        void addBusyControls(std::string_view label);
        void removeBusyControls();
        void setInteractiveControlsEnabled(bool enabled);
        void updateStrengthDisplay();
        void updateGeneratedPasswordDisplay();
        void applyGeneratedPassword(std::string_view password);
        [[nodiscard]] PasswordConfirmationResult confirmPasswordEntry(std::string_view password);
        [[nodiscard]] AppFormResult readAppFormEntry(Safe::AppEntry& entry);
        void clearAppDraft();

        void clearControls();
        bool hasBackNavigation() const;
        void addNavigation();
        HWND addControl(DWORD exStyle, LPCWSTR className, std::string_view text, DWORD style,
            int x, int y, int width, int height, int id = 0);
        HWND addTitle(std::string_view text);
        HWND addLabel(std::string_view text, int x, int y, int width, int height);
        HWND addContentStrengthLabel(int x, int y, int width, int height);
        void addStrengthDisplay(int& y, int rowHeight);
        void addItemButton(std::string_view label, std::size_t index, int& y);
        HWND addButton(std::string_view text, int id, int x, int y, int width, int height,
            bool defaultButton = false);
        HWND addEdit(int id, int x, int y, int width, int height, bool password = false);
        HWND addMultilineEdit(int id, int x, int y, int width, int height, bool readOnly = false);
        HWND addNoticeLabel();
        std::string editText(int id) const;
        void setNotice(std::string_view text);
        void setEditText(int id, std::string_view text);
        void showScreen(Screen screen);

        void buildMainMenu();
        void buildNewVault();
        void buildFolderList();
        void buildOpenedFolder();
        void buildNewSafe();
        void buildSafeList();
        void buildOpenSafe();
        void buildOpenedSafe();
        void buildAppList();
        void buildAppEntry();
        void buildAddApp();
        void buildEditApp();
        void buildAppForm(bool editing);
        void buildGeneratePassword();

        void openFolderList();
        void createVault();
        void openSafeList();
        void createSafe();
        void openSafe();
        void openAppList();
        void addApp();
        void openEditApp();
        void updateApp();
        void openPasswordGenerator();
        void switchGeneratorTab(GeneratorTab tab);
        void generateNewPassword(Core::StrengthLevel difficulty);
        void generateComplexPassword();
        void acceptGeneratedPassword();
        void copyAppField(bool password);

        HINSTANCE m_instance;
        std::filesystem::path m_appDir;
        HWND m_hwnd{nullptr};
        HFONT m_titleFont{nullptr};
        HBRUSH m_windowBrush{nullptr};
        HBRUSH m_editBrush{nullptr};
        bool m_darkMode{true};
        bool m_keyboardNavigation{false};
        std::vector<HWND> m_controls;
        std::vector<HWND> m_primaryButtons;
        HWND m_noticeCtrl{nullptr};
        HWND m_lengthStrengthCtrl{nullptr};
        HWND m_contentStrengthCtrl{nullptr};
        HWND m_caseStrengthCtrl{nullptr};
        HWND m_patternWarningCtrl{nullptr};
        HWND m_busyLabelCtrl{nullptr};
        HWND m_busyProgressCtrl{nullptr};
        HWND m_initialFocus{nullptr};
        HWND m_defaultButton{nullptr};
        std::thread m_worker;
        WorkerResult m_workerResult;
        bool m_busy{false};
        bool m_quitWhenDone{false};
        std::string m_busyPrefix;
        Core::PasswordStrength m_strength;
        Core::PasswordPatternResult m_patterns;
        Screen m_screen{Screen::MainMenu};
        std::string m_notice;
        std::filesystem::path m_currentFolder;
        std::filesystem::path m_selectedSafePath;
        std::filesystem::path m_currentSafePath;
        std::string m_safePassword;
        Safe::SafeContents m_contents;
        std::vector<std::filesystem::path> m_folders;
        std::vector<std::filesystem::path> m_safes;
        std::vector<std::string> m_appNames;
        std::string m_currentAppName;
        AppFormMode m_appFormMode{AppFormMode::Add};
        std::string m_appDraftName;
        std::string m_appDraftUsername;
        std::string m_appDraftPassword;
        std::string m_appDraftConfirmation;
        std::string m_appDraftAdditionalInformation;
        bool m_restoreAppDraft{false};
        GeneratorTab m_generatorTab{GeneratorTab::Simple};
        Core::PasswordGenerationOptions m_generatorOptions;
        std::string m_generatorLengthInput{"16"};
        std::string m_generatorPreview;
    };
}
