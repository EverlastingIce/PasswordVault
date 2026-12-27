#include "VaultApp.h"

#include <algorithm>
#include <commctrl.h>
#include <exception>
#include <string>
#include <utility>

#include "GuiText.h"
#include "GuiTheme.h"
#include "VaultAppConstants.h"

namespace Gui
{
    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::startWorker(WorkerResult::Kind kind, std::string_view busyLabel,
        std::function<void(WorkerResult&, const Safe::ProgressCallback&)> task)
    {
        if (m_busy)
        {
            return;
        }

        m_busy = true;
        m_notice.clear();
        setNotice({});
        addBusyControls(busyLabel);
        setInteractiveControlsEnabled(false);

        if (m_worker.joinable())
        {
            m_worker.join();
        }

        const HWND hwnd = m_hwnd;
        try
        {
            m_worker = std::thread([this, hwnd, kind, task = std::move(task)]()
            {
                WorkerResult result;
                result.kind = kind;
                const Safe::ProgressCallback progress = [hwnd](int percent)
                {
                    if (hwnd != nullptr)
                    {
                        PostMessageW(hwnd, WM_APP_WORK_PROGRESS, static_cast<WPARAM>(percent), 0);
                    }
                };

                try
                {
                    task(result, progress);
                    result.succeeded = true;
                }
                catch (const Safe::AuthenticationError&)
                {
                    result.authenticationFailed = true;
                    result.errorMessage = "Incorrect password or corrupted safe file.";
                }
                catch (const std::exception& error)
                {
                    result.errorMessage = error.what();
                }
                catch (...)
                {
                    result.errorMessage = "Unexpected error.";
                }

                m_workerResult = std::move(result);
                if (hwnd != nullptr)
                {
                    PostMessageW(hwnd, WM_APP_WORK_DONE, 0, 0);
                }
            });
        }
        catch (...)
        {
            m_busy = false;
            removeBusyControls();
            setInteractiveControlsEnabled(true);
            throw;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::startAppSaveWorker(WorkerResult::Kind kind, const std::string& safeName,
        const std::string& appName, const Safe::AppEntry& entry)
    {
        startWorker(kind, "Encrypting safe",
            [safePath = m_currentSafePath, safeName, appName, entry, contents = m_contents,
                safePassword = m_safePassword, kind](WorkerResult& result,
                const Safe::ProgressCallback& progress)
            {
                result.safeName = safeName;
                result.appName = appName;
                result.contents = kind == WorkerResult::Kind::UpdateApp
                    ? Safe::SafeFile::updateApp(safePath, contents, appName, entry,
                        safePassword, progress)
                    : Safe::SafeFile::addApp(safePath, contents, appName, entry,
                        safePassword, progress);
            });
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::handleWorkerProgress(int percent)
    {
        if (!m_busy)
        {
            return;
        }

        const int clamped = std::clamp(percent, 0, 100);
        if (m_busyProgressCtrl != nullptr)
        {
            SendMessageW(m_busyProgressCtrl, PBM_SETPOS, static_cast<WPARAM>(clamped), 0);
        }
        if (m_busyLabelCtrl != nullptr)
        {
            std::string label = m_busyPrefix + " " + std::to_string(clamped) + "%";
            if (m_quitWhenDone)
            {
                label += " (quitting after completion)";
            }
            setControlText(m_busyLabelCtrl, label);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::handleWorkerDone()
    {
        if (m_worker.joinable())
        {
            m_worker.join();
        }
        m_busy = false;
        removeBusyControls();
        setInteractiveControlsEnabled(true);

        WorkerResult result = std::move(m_workerResult);
        m_workerResult = WorkerResult{};

        if (m_quitWhenDone)
        {
            m_quitWhenDone = false;
            PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
            return;
        }

        switch (result.kind)
        {
        case WorkerResult::Kind::CreateSafe:
            if (result.succeeded)
            {
                m_notice = "Created safe [" + result.safeName + "] in vault [" +
                    result.vaultName + "]";
                showScreen(Screen::OpenedFolder);
            }
            else
            {
                setNotice("Could not create safe: " + result.errorMessage);
            }
            break;
        case WorkerResult::Kind::OpenSafe:
            if (result.succeeded)
            {
                m_currentSafePath = result.safePath;
                m_safePassword = std::move(result.safePassword);
                m_contents = std::move(result.contents);
                showScreen(Screen::OpenedSafe);
            }
            else if (result.authenticationFailed)
            {
                m_notice = "Incorrect password for safe [" + result.safeName + "]";
                showScreen(Screen::SafeList);
            }
            else
            {
                m_notice = "Could not open safe [" + result.safeName + "]: " + result.errorMessage;
                showScreen(Screen::SafeList);
            }
            break;
        case WorkerResult::Kind::AddApp:
            if (result.succeeded)
            {
                m_contents = std::move(result.contents);
                m_notice = "Added app [" + result.appName + "] to safe [" + result.safeName + "]";
                clearAppDraft();
                showScreen(Screen::OpenedSafe);
            }
            else
            {
                setNotice("Could not add app: " + result.errorMessage);
            }
            break;
        case WorkerResult::Kind::UpdateApp:
            if (result.succeeded)
            {
                m_contents = std::move(result.contents);
                m_notice = "Updated app [" + result.appName + "] in safe [" + result.safeName + "]";
                clearAppDraft();
                showScreen(Screen::AppEntry);
            }
            else
            {
                setNotice("Could not update app: " + result.errorMessage);
            }
            break;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::addBusyControls(std::string_view label)
    {
        m_busyPrefix = std::string(label);
        m_busyLabelCtrl = addLabel(m_busyPrefix + " 0%", MARGIN, BUSY_LABEL_Y,
            CLIENT_WIDTH - 2 * MARGIN, 18);
        m_busyProgressCtrl = addControl(0, PROGRESS_CLASSW, {}, PBS_SMOOTH, MARGIN,
            BUSY_PROGRESS_Y, CLIENT_WIDTH - 2 * MARGIN, BUSY_PROGRESS_HEIGHT);
        if (m_busyProgressCtrl != nullptr)
        {
            SendMessageW(m_busyProgressCtrl, PBM_SETRANGE32, 0, 100);
            SendMessageW(m_busyProgressCtrl, PBM_SETPOS, 0, 0);
            styleProgressBar(m_busyProgressCtrl, themeColors(m_darkMode));
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::removeBusyControls()
    {
        const HWND controls[] = {m_busyLabelCtrl, m_busyProgressCtrl};
        for (const HWND control : controls)
        {
            if (control == nullptr)
            {
                continue;
            }
            DestroyWindow(control);
            m_controls.erase(std::remove(m_controls.begin(), m_controls.end(), control),
                m_controls.end());
        }
        m_busyLabelCtrl = nullptr;
        m_busyProgressCtrl = nullptr;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::setInteractiveControlsEnabled(bool enabled)
    {
        for (const HWND control : m_controls)
        {
            if (control == nullptr)
            {
                continue;
            }

            const int controlId = GetDlgCtrlID(control);
            if (controlId != 0 && controlId != ID_QUIT)
            {
                EnableWindow(control, enabled ? TRUE : FALSE);
            }
        }
    }
}
