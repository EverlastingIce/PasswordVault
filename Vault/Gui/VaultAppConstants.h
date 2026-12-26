#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace Gui
{
    constexpr wchar_t WINDOW_CLASS_NAME[] = L"PasswordVaultGuiWindow";
    constexpr int CLIENT_WIDTH{680};
    constexpr int CLIENT_HEIGHT{560};
    constexpr int MARGIN{24};
    constexpr int TITLE_WIDTH{380};
    constexpr int TITLE_X{(CLIENT_WIDTH - TITLE_WIDTH) / 2};
    constexpr int TITLE_Y{16};
    constexpr int TITLE_HEIGHT{34};
    constexpr int NOTICE_Y{92};
    constexpr int NOTICE_HEIGHT{38};
    constexpr int CONTENT_TOP{144};
    constexpr int BUTTON_HEIGHT{32};
    constexpr int BUTTON_SPACING{40};
    constexpr int ITEM_HEIGHT{30};
    constexpr int ITEM_SPACING{36};
    constexpr int FIELD_HEIGHT{26};
    constexpr int NAV_BUTTON_WIDTH{84};
    constexpr int NAV_BUTTON_HEIGHT{28};
    constexpr int THEME_BUTTON_WIDTH{110};
    constexpr int QUIT_Y{16};
    constexpr int BACK_Y{54};
    constexpr int BUSY_LABEL_Y{CLIENT_HEIGHT - 64};
    constexpr int BUSY_PROGRESS_Y{CLIENT_HEIGHT - 42};
    constexpr int BUSY_PROGRESS_HEIGHT{16};

    constexpr UINT WM_APP_WORK_PROGRESS{WM_APP + 1};
    constexpr UINT WM_APP_WORK_DONE{WM_APP + 2};

    enum ControlId : int
    {
        ID_BACK = 1,
        ID_QUIT = 2,
        ID_NEW_VAULT = 3,
        ID_OPEN_FOLDER = 4,
        ID_CREATE_SAFE = 5,
        ID_OPEN_SAFE = 6,
        ID_VIEW_APPS = 7,
        ID_ADD_APP = 8,
        ID_CONFIRM = 9,
        ID_COPY_USERNAME = 10,
        ID_COPY_PASSWORD = 11,
        ID_THEME = 12,
        ID_GENERATE_PASSWORD = 13,
        ID_DIFFICULTY_WEAK = 14,
        ID_DIFFICULTY_MEDIUM = 15,
        ID_DIFFICULTY_STRONG = 16,
        ID_ACCEPT_GENERATED = 17,
        ID_EDIT_APP = 18,
        ID_GENERATOR_TAB_SIMPLE = 19,
        ID_GENERATOR_TAB_COMPLEX = 20,
        ID_GENERATOR_GENERATE = 21,
        ID_GENERATOR_LOWERCASE = 22,
        ID_GENERATOR_UPPERCASE = 23,
        ID_GENERATOR_NUMBERS = 24,
        ID_GENERATOR_SYMBOLS = 25,
        ID_NAME_EDIT = 200,
        ID_USERNAME_EDIT = 201,
        ID_PASSWORD_EDIT = 202,
        ID_CONFIRM_EDIT = 203,
        ID_GENERATED_PASSWORD_EDIT = 204,
        ID_ADDITIONAL_INFO_EDIT = 205,
        ID_GENERATOR_LENGTH_EDIT = 206,
        ID_ITEM_BASE = 1000
    };
}
