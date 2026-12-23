#include <exception>

#include "Safe.h"
#include "VaultApp.h"

////////////////////////////////////////////////////////////////////////////////
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand)
{
    try
    {
        Gui::VaultApp app(instance, Safe::Safe::getExecutableDirectory());
        if (!app.create(showCommand))
        {
            MessageBoxA(nullptr, "Failed to create the main window.", "Password Vault", MB_OK | MB_ICONERROR);
            return 1;
        }
        return app.run();
    }
    catch (const std::exception& error)
    {
        MessageBoxA(nullptr, error.what(), "Password Vault", MB_OK | MB_ICONERROR);
        return 1;
    }
}
