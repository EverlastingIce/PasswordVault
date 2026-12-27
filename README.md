# PasswordVault

A C++23 Windows password vault with a command-line interface and a native Win32 GUI. Organize encrypted `.vt` safes inside vault folders, manage app credentials, and generate passwords with live strength and pattern feedback.

<p align="center">
  <img src="docs/images/gui-main-menu.png" alt="Password Vault GUI main menu" width="460">
</p>

## Features

- **Vaults, safes, and apps** — create/open vault folders, create/unlock `.vt` safes, and add, view, or edit app entries with a username, password, and optional additional information.
- **Password input and generator** — masked fields, four-row strength and pattern display, plus Simple (Weak/Medium/Strong) and Complex (custom length 1–128 and character types) generation. In the GUI, the generated password can be edited before accepting.
- **Pattern warnings** — warning-only checks for common words, sequential runs, keyboard walks, repeated characters/chunks, and years/dates; strength levels are not changed by pattern warnings.
- **GUI** — native Win32 interface with dark/light theme, clipboard copy buttons, progress reporting during encryption/decryption, and deferred quit while busy.
- **CLI** — mirrored menu-driven flow with clear terminal redraws, masked password entry, and the same validation and strength feedback.

## GUI preview

| New safe | Password generator |
| :---: | :---: |
| <img src="docs/images/gui-new-safe.png" alt="New safe screen with strength and pattern rows" width="340"> | <img src="docs/images/gui-password-generator.png" alt="Complex password generator screen" width="340"> |
| **App entry** | **Edit app** |
| <img src="docs/images/gui-app-entry.png" alt="App entry screen with copy buttons and additional information" width="340"> | <img src="docs/images/gui-edit-app.png" alt="Edit app screen with read-only app name" width="340"> |

### GUI screen flow

<img src="docs/images/gui-flow.png" alt="Diagram of all GUI screens and navigation arrows" width="820">

Double arrows navigate and return; dashed arrows are back-only. `QUIT` and the dark/light theme toggle are available on every screen.

## Build and run

Prerequisites: Windows, CMake 3.25+ (for the included presets), Ninja, and an MSVC C++23 toolchain. Run the configure command from a Visual Studio developer prompt; the first test configure downloads GoogleTest.

```powershell
cmake --preset ninja
cmake --build --preset release
```

- GUI: `build\Vault\Gui\Release\VaultApp.exe`
- CLI: `build\Vault\Release\VaultCli.exe`

Both frontends build by default. Build only one with `-DVAULT_BUILD_CLI=OFF` or `-DVAULT_BUILD_GUI=OFF` when configuring. Vault folders are created directly beside the executable; safes are `.vt` files inside a vault folder.

## Safe files and security

- Safe file format `0.2` derives the key with Argon2id using a random 16-byte salt, 256 MiB memory, 3 iterations, and parallelism 1.
- Payloads are encrypted with XChaCha20-Poly1305 using a random 24-byte nonce; the 16-byte authentication tag is stored with the ciphertext, and header metadata is authenticated as additional data.
- Each decrypted app entry contains `username`, `password`, and `additionalInformation` (an empty string is valid).

## Tests

```powershell
ctest --test-dir build -C Release --output-on-failure
```

The GoogleTest suite covers password strength, pattern and generator logic, safe persistence and validation, and CLI flows.

## Project layout

- `Vault/Core` — password strength, pattern, generator, secure random, and shared text helpers
- `Vault/Safe` — safe file format, encryption, Base64, and validation
- `Vault/Cli` — command-line frontend
- `Vault/Gui` — Win32 GUI frontend
- `tests` — GoogleTest test suite
