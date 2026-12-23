#include <exception>
#include <iostream>

#include "Cli/Cli.h"
#include "Safe/Safe.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

////////////////////////////////////////////////////////////////////////////////
static void enableAnsiEscapes()
{
    const HANDLE outputHandle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (outputHandle == nullptr || outputHandle == INVALID_HANDLE_VALUE)
    {
        return;
    }

    DWORD mode = 0;
    if (GetConsoleMode(outputHandle, &mode))
    {
        SetConsoleMode(outputHandle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
}
#endif

////////////////////////////////////////////////////////////////////////////////
int main()
{
    try
    {
#ifdef _WIN32
        enableAnsiEscapes();
#endif

        Cli::Cli cli(std::cin, std::cout, Safe::Safe::getExecutableDirectory());
        return cli.run();
    }
    catch (const std::exception& error)
    {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
