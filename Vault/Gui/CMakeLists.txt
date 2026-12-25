add_executable(VaultApp WIN32
    VaultApp.cpp
    VaultAppActions.cpp
    VaultAppControls.cpp
    VaultAppScreens.cpp
    VaultAppWorker.cpp
    GuiPainting.cpp
    GuiText.cpp
    GuiTheme.cpp
    main.cpp
)
target_compile_definitions(VaultApp PRIVATE UNICODE _UNICODE)
target_link_libraries(VaultApp PRIVATE Safe Core user32 gdi32 comctl32 dwmapi uxtheme)
