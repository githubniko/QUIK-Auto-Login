#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

#define LUA_BUILD_AS_DLL
#include "lua.hpp"

namespace {

const wchar_t* const kDefaultLoginTitles[] = {
    L"\u0418\u0434\u0435\u043d\u0442\u0438\u0444\u0438\u043a\u0430\u0446\u0438\u044f \u043f\u043e\u043b\u044c\u0437\u043e\u0432\u0430\u0442\u0435\u043b\u044f",
    L"\u0412\u043e\u0439\u0442\u0438 \u0432 \u0441\u0438\u0441\u0442\u0435\u043c\u0443",
    L"System login",
    L"Log in",
    nullptr
};

const wchar_t* const kLoginButtonCaptions[] = {
    L"Войти",
    L"Вход",
    L"Войти в систему",
    L"Подключиться",
    L"ОК",
    L"OK",
    L"Login",
    L"Log in",
    L"Sign in",
    L"Enter",
    nullptr
};

struct WindowSearch {
    DWORD pid;
    const std::vector<std::wstring>* titles;
    HWND found;
};

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    WindowSearch* search = reinterpret_cast<WindowSearch*>(lParam);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != search->pid || !IsWindowVisible(hwnd)) {
        return TRUE;
    }

    wchar_t title[256] = { 0 };
    if (GetWindowTextW(hwnd, title, 256) <= 0) {
        return TRUE;
    }
    for (const std::wstring& candidate : *search->titles) {
        if (!candidate.empty() && wcscmp(title, candidate.c_str()) == 0) {
            search->found = hwnd;
            return FALSE;
        }
    }
    return TRUE;
}

std::vector<std::wstring> MakeTitleList(const std::wstring& configured,
        const wchar_t* const* defaults) {
    std::vector<std::wstring> titles;
    if (!configured.empty()) {
        titles.push_back(configured);
        return titles;
    }
    for (int i = 0; defaults[i] != nullptr; ++i) {
        titles.push_back(std::wstring(defaults[i]));
    }
    return titles;
}

HWND FindQuikWindow(const std::vector<std::wstring>& titles) {
    if (titles.empty()) {
        return nullptr;
    }
    WindowSearch search = { GetCurrentProcessId(), &titles, nullptr };
    EnumWindows(&EnumWindowsProc, reinterpret_cast<LPARAM>(&search));
    return search.found;
}

HWND FindChildByIndex(HWND parent, int index, LPCWSTR type) {
    if (parent == nullptr || index <= 0) {
        return nullptr;
    }
    int count = 0;
    HWND child = nullptr;
    while ((child = FindWindowExW(parent, child, type, nullptr)) != nullptr) {
        ++count;
        if (count == index) {
            return child;
        }
    }
    return nullptr;
}

std::wstring GetWindowCaption(HWND hwnd) {
    wchar_t buffer[256] = { 0 };
    int length = GetWindowTextW(hwnd, buffer, 256);
    if (length <= 0) {
        return std::wstring();
    }
    return std::wstring(buffer, static_cast<size_t>(length));
}

std::wstring NormalizeCaption(const std::wstring& caption) {
    std::wstring result;
    for (wchar_t ch : caption) {
        if (ch == L'&') {
            continue;
        }
        result.push_back(ch);
    }
    size_t start = 0;
    while (start < result.size() && iswspace(result[start])) {
        ++start;
    }
    size_t end = result.size();
    while (end > start && iswspace(result[end - 1])) {
        --end;
    }
    return result.substr(start, end - start);
}

bool CaptionEquals(HWND hwnd, const wchar_t* const* captions) {
    std::wstring normalized = NormalizeCaption(GetWindowCaption(hwnd));
    if (normalized.empty()) {
        return false;
    }
    for (int i = 0; captions[i] != nullptr; ++i) {
        if (_wcsicmp(normalized.c_str(), captions[i]) == 0) {
            return true;
        }
    }
    return false;
}

HWND FindButtonByCaption(HWND parent, const wchar_t* const* captions) {
    HWND child = nullptr;
    while ((child = FindWindowExW(parent, child, L"Button", nullptr)) != nullptr) {
        if (CaptionEquals(child, captions)) {
            return child;
        }
    }
    return nullptr;
}

HWND GetDefaultDialogButton(HWND dialog) {
    DWORD_PTR result = 0;
    if (!SendMessageTimeoutW(dialog, DM_GETDEFID, 0, 0,
            SMTO_ABORTIFHUNG, 1000, &result)) {
        return nullptr;
    }
    if (HIWORD(result) != DC_HASDEFID) {
        return nullptr;
    }
    HWND button = GetDlgItem(dialog, LOWORD(result));
    if (button == nullptr) {
        return nullptr;
    }
    wchar_t class_name[64] = { 0 };
    if (GetClassNameW(button, class_name, 64) > 0
        && _wcsicmp(class_name, L"Button") == 0) {
        return button;
    }
    return nullptr;
}

HWND FindButtonByExplicitCaption(HWND parent, const std::wstring& caption) {
    if (caption.empty()) {
        return nullptr;
    }
    HWND child = nullptr;
    while ((child = FindWindowExW(parent, child, L"Button", nullptr)) != nullptr) {
        std::wstring normalized = NormalizeCaption(GetWindowCaption(child));
        if (!normalized.empty()
            && _wcsicmp(normalized.c_str(), caption.c_str()) == 0) {
            return child;
        }
    }
    return nullptr;
}

HWND FindActionButton(HWND parent, const wchar_t* const* preferred,
        const std::wstring& explicit_caption) {
    if (!explicit_caption.empty()) {
        // Если кнопка задана в конфиге — используем только её, без fallback.
        return FindButtonByExplicitCaption(parent, explicit_caption);
    }

    HWND button = FindButtonByCaption(parent, preferred);
    if (button != nullptr) {
        return button;
    }

    button = GetDefaultDialogButton(parent);
    if (button != nullptr) {
        return button;
    }

    const wchar_t* const cancel_captions[] = {
        L"Отмена", L"Отменить", L"Закрыть", L"Выход", L"Справка",
        L"Cancel", L"Close", L"Exit", L"Help", nullptr
    };
    HWND child = nullptr;
    while ((child = FindWindowExW(parent, child, L"Button", nullptr)) != nullptr) {
        if (!CaptionEquals(child, cancel_captions)) {
            return child;
        }
    }
    return nullptr;
}

struct MainWindowSearch {
    DWORD pid;
    HWND best;
    LONG best_area;
    bool best_has_menu;
};

BOOL CALLBACK EnumMainWindowProc(HWND hwnd, LPARAM lParam) {
    MainWindowSearch* search = reinterpret_cast<MainWindowSearch*>(lParam);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != search->pid || !IsWindowVisible(hwnd)) {
        return TRUE;
    }
    if (GetWindow(hwnd, GW_OWNER) != nullptr) {
        return TRUE;
    }
    wchar_t title[256] = { 0 };
    if (GetWindowTextW(hwnd, title, 256) <= 0) {
        return TRUE;
    }
    RECT rect = { 0 };
    if (!GetWindowRect(hwnd, &rect)) {
        return TRUE;
    }
    LONG width = rect.right - rect.left;
    LONG height = rect.bottom - rect.top;
    if (width <= 0 || height <= 0) {
        return TRUE;
    }
    LONG area = width * height;
    bool has_menu = GetMenu(hwnd) != nullptr;
    bool better = search->best == nullptr
        || (has_menu && !search->best_has_menu)
        || (has_menu == search->best_has_menu && area > search->best_area);
    if (better) {
        search->best = hwnd;
        search->best_area = area;
        search->best_has_menu = has_menu;
    }
    return TRUE;
}

HWND FindMainQuikWindow() {
    MainWindowSearch search = { GetCurrentProcessId(), nullptr, 0, false };
    EnumWindows(&EnumMainWindowProc, reinterpret_cast<LPARAM>(&search));
    return search.best;
}

void ForceForeground(HWND target) {
    if (target == nullptr || GetForegroundWindow() == target) {
        return;
    }
    HWND foreground = GetForegroundWindow();
    DWORD current_thread = GetCurrentThreadId();
    DWORD foreground_thread = foreground
        ? GetWindowThreadProcessId(foreground, nullptr) : 0;
    DWORD target_thread = GetWindowThreadProcessId(target, nullptr);
    bool attached_foreground = false;
    bool attached_target = false;
    if (foreground_thread != 0 && foreground_thread != current_thread) {
        attached_foreground =
            AttachThreadInput(current_thread, foreground_thread, TRUE) != FALSE;
    }
    if (target_thread != 0 && target_thread != current_thread) {
        attached_target =
            AttachThreadInput(current_thread, target_thread, TRUE) != FALSE;
    }
    BringWindowToTop(target);
    SetForegroundWindow(target);
    if (attached_target) {
        AttachThreadInput(current_thread, target_thread, FALSE);
    }
    if (attached_foreground) {
        AttachThreadInput(current_thread, foreground_thread, FALSE);
    }
}

bool ContainsIgnoreCase(const std::wstring& haystack,
        const wchar_t* needle) {
    if (needle == nullptr || needle[0] == L'\0') {
        return true;
    }
    size_t needle_length = wcslen(needle);
    if (haystack.size() < needle_length) {
        return false;
    }
    for (size_t i = 0; i + needle_length <= haystack.size(); ++i) {
        if (_wcsnicmp(haystack.c_str() + i, needle, needle_length) == 0) {
            return true;
        }
    }
    return false;
}

std::wstring NormalizeMenuTitle(const std::wstring& caption) {
    std::wstring result;
    for (wchar_t ch : caption) {
        if (ch != L'&') {
            result.push_back(ch);
        }
    }
    size_t tab = result.find(L'\t');
    if (tab != std::wstring::npos) {
        result = result.substr(0, tab);
    }
    size_t start = 0;
    while (start < result.size() && iswspace(result[start])) {
        ++start;
    }
    size_t end = result.size();
    while (end > start && iswspace(result[end - 1])) {
        --end;
    }
    result = result.substr(start, end - start);
    while (!result.empty()
        && (result.back() == L'.' || result.back() == L'\u2026')) {
        result.pop_back();
        while (!result.empty() && iswspace(result.back())) {
            result.pop_back();
        }
    }
    return result;
}

std::wstring NormalizeMenuFull(const std::wstring& caption) {
    std::wstring result;
    for (wchar_t ch : caption) {
        if (ch != L'&') {
            result.push_back(ch);
        }
    }
    return result;
}

bool MenuCaptionMatches(const std::wstring& caption,
        const std::wstring& needle) {
    if (needle.empty()) {
        return false;
    }
    std::wstring title = NormalizeMenuTitle(caption);
    std::wstring full = NormalizeMenuFull(caption);
    std::wstring clean_needle = NormalizeMenuTitle(needle);
    if (ContainsIgnoreCase(needle.c_str(), L"Ctrl+")
        || ContainsIgnoreCase(needle.c_str(), L"Alt+")) {
        return ContainsIgnoreCase(full, needle.c_str());
    }
    if (!clean_needle.empty()
        && _wcsicmp(title.c_str(), clean_needle.c_str()) == 0) {
        return true;
    }
    return false;
}

UINT FindMenuCommandByText(HMENU menu, const std::wstring& needle) {
    if (menu == nullptr || needle.empty()) {
        return 0;
    }
    int count = GetMenuItemCount(menu);
    if (count <= 0) {
        return 0;
    }
    for (int i = 0; i < count; ++i) {
        wchar_t caption[512] = { 0 };
        int length = GetMenuStringW(menu, i, caption, 512, MF_BYPOSITION);
        if (length > 0 && MenuCaptionMatches(
                std::wstring(caption, static_cast<size_t>(length)), needle)) {
            UINT command_id = GetMenuItemID(menu, i);
            if (command_id != 0 && command_id != static_cast<UINT>(-1)) {
                return command_id;
            }
        }
        HMENU submenu = GetSubMenu(menu, i);
        if (submenu != nullptr) {
            UINT command_id = FindMenuCommandByText(submenu, needle);
            if (command_id != 0) {
                return command_id;
            }
        }
    }
    return 0;
}

UINT FindCtrlQMenuCommandInMenu(HMENU menu,
        const std::wstring& configured_caption) {
    if (menu == nullptr) {
        return 0;
    }
    if (!configured_caption.empty()) {
        UINT command_id = FindMenuCommandByText(menu, configured_caption);
        if (command_id != 0) {
            return command_id;
        }
    }
    const wchar_t* const needles[] = {
        L"Ctrl+Q",
        L"Установить соединение",
        L"Установка соединения",
        L"Подключиться",
        L"Establish connection",
        L"Connect",
        L"Connection setup",
        nullptr
    };
    for (int i = 0; needles[i] != nullptr; ++i) {
        UINT command_id = FindMenuCommandByText(menu, needles[i]);
        if (command_id != 0) {
            return command_id;
        }
    }
    return 0;
}

struct MenuWindowSearch {
    DWORD pid;
    const std::wstring* configured_caption;
    HWND window;
    UINT command_id;
};

BOOL CALLBACK EnumMenuWindowProc(HWND hwnd, LPARAM lParam) {
    MenuWindowSearch* search = reinterpret_cast<MenuWindowSearch*>(lParam);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != search->pid) {
        return TRUE;
    }
    HMENU menu = GetMenu(hwnd);
    if (menu == nullptr) {
        return TRUE;
    }
    UINT command_id = FindCtrlQMenuCommandInMenu(
        menu, *search->configured_caption);
    if (command_id != 0) {
        search->window = hwnd;
        search->command_id = command_id;
        return FALSE;
    }
    return TRUE;
}

bool FindCtrlQMenuCommand(HWND main_window,
        const std::wstring& configured_caption,
        HWND& target_window, UINT& command_id) {
    target_window = nullptr;
    command_id = 0;
    if (main_window != nullptr) {
        command_id = FindCtrlQMenuCommandInMenu(
            GetMenu(main_window), configured_caption);
        if (command_id != 0) {
            target_window = main_window;
            return true;
        }
    }

    MenuWindowSearch search = {
        GetCurrentProcessId(), &configured_caption, nullptr, 0
    };
    EnumWindows(&EnumMenuWindowProc, reinterpret_cast<LPARAM>(&search));
    if (search.command_id != 0) {
        target_window = search.window;
        command_id = search.command_id;
        return true;
    }
    return false;
}

bool CallIsConnected(lua_State* L);
void EmitMessage(lua_State* L, const std::wstring& text, int icon);

bool WaitForLoginOrConnected(lua_State* L,
        const std::vector<std::wstring>& login_titles, int timeout_ms) {
    const ULONGLONG deadline = GetTickCount64()
        + static_cast<ULONGLONG>(timeout_ms);
    do {
        if (CallIsConnected(L)) {
            return true;
        }
        if (FindQuikWindow(login_titles) != nullptr) {
            return true;
        }
        Sleep(100);
    } while (GetTickCount64() < deadline);
    return CallIsConnected(L)
        || FindQuikWindow(login_titles) != nullptr;
}

bool SendCtrlQ(lua_State* L, bool repeat,
        const std::vector<std::wstring>& login_titles,
        const std::wstring& connect_menu_item, bool debug, bool& fatal,
        std::string& error) {
    fatal = false;
    HWND main_window = FindMainQuikWindow();
    if (main_window == nullptr) {
        fatal = true;
        error = "QUIK main window not found";
        EmitMessage(L, L"QUIK Auto Login: главное окно QUIK не найдено", 3);
        return false;
    }

    HWND menu_window = nullptr;
    UINT command_id = 0;
    if (!FindCtrlQMenuCommand(main_window, connect_menu_item,
            menu_window, command_id)) {
        // Пункт меню не найден (например, в RDP меню недоступно для чтения).
        // Пробуем известный ID команды QUIK "Установить соединение".
        if (debug) {
            EmitMessage(L, connect_menu_item.empty()
                ? L"QUIK Auto Login: пункт меню Ctrl+Q не найден, пробую WM_COMMAND ID 100"
                : L"QUIK Auto Login: пункт меню \"" + connect_menu_item
                    + L"\" не найден, пробую WM_COMMAND ID 100", 2);
        }
        if (!PostMessageW(main_window, WM_COMMAND, MAKEWPARAM(100, 0), 0)) {
            fatal = true;
            error = "QUIK menu item not found; check connect_menu_item in QUIKAutoLogin.cfg";
            return false;
        }
        if (WaitForLoginOrConnected(L, login_titles, 1500)) {
            if (debug) {
                EmitMessage(L, L"QUIK Auto Login: Ctrl+Q сработал через WM_COMMAND ID 100", 1);
            }
            return true;
        }
        fatal = true;
        error = "QUIK menu item not found; check connect_menu_item in QUIKAutoLogin.cfg";
        EmitMessage(L, connect_menu_item.empty()
            ? L"QUIK Auto Login: пункт меню Ctrl+Q не найден"
            : L"QUIK Auto Login: пункт меню \"" + connect_menu_item
                + L"\" не найден", 3);
        return false;
    }
    if (!PostMessageW(menu_window, WM_COMMAND,
            MAKEWPARAM(command_id, 0), 0)) {
        error = "PostMessage WM_COMMAND Ctrl+Q failed";
        return false;
    }
    EmitMessage(L, std::wstring(repeat
            ? L"QUIK Auto Login: повторно отправляю Ctrl+Q (пункт меню ID "
            : L"QUIK Auto Login: отправляю Ctrl+Q (пункт меню ID ")
        + std::to_wstring(command_id) + L")", 1);
    if (WaitForLoginOrConnected(L, login_titles, 1500)) {
        return true;
    }

    ForceForeground(main_window);
    if (GetForegroundWindow() != main_window) {
        error = "QUIK menu command did not open login window; "
            "failed to activate QUIK main window for keyboard fallback";
        return false;
    }

    INPUT inputs[4] = {};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = VK_CONTROL;
    inputs[0].ki.wScan = static_cast<WORD>(
        MapVirtualKeyW(VK_CONTROL, MAPVK_VK_TO_VSC));
    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = 'Q';
    inputs[1].ki.wScan = static_cast<WORD>(
        MapVirtualKeyW('Q', MAPVK_VK_TO_VSC));
    inputs[2].type = INPUT_KEYBOARD;
    inputs[2].ki.wVk = 'Q';
    inputs[2].ki.wScan = inputs[1].ki.wScan;
    inputs[2].ki.dwFlags = KEYEVENTF_KEYUP;
    inputs[3].type = INPUT_KEYBOARD;
    inputs[3].ki.wVk = VK_CONTROL;
    inputs[3].ki.wScan = inputs[0].ki.wScan;
    inputs[3].ki.dwFlags = KEYEVENTF_KEYUP;

    UINT sent = SendInput(4, inputs, sizeof(INPUT));
    if (sent != 4) {
        error = "SendInput Ctrl+Q failed";
        return false;
    }
    EmitMessage(L, repeat
        ? L"QUIK Auto Login: повторно отправляю Ctrl+Q (эмуляция клавиш)"
        : L"QUIK Auto Login: отправляю Ctrl+Q (эмуляция клавиш)", 1);
    if (WaitForLoginOrConnected(L, login_titles, 1500)) {
        return true;
    }
    error = "Ctrl+Q sent but QUIK login window did not appear";
    return false;
}

bool CallIsConnected(lua_State* L) {
    int top = lua_gettop(L);
    lua_getglobal(L, "isConnected");
    if (!lua_isfunction(L, -1)) {
        lua_settop(L, top);
        return false;
    }
    if (lua_pcall(L, 0, 1, 0) != LUA_OK) {
        lua_settop(L, top);
        return false;
    }

    bool connected = false;
    int is_number = 0;
    lua_Integer value = lua_tointegerx(L, -1, &is_number);
    if (is_number) {
        connected = (value != 0);
    } else if (lua_isboolean(L, -1)) {
        connected = (lua_toboolean(L, -1) != 0);
    }
    lua_settop(L, top);
    return connected;
}

std::wstring BytesToWide(const char* data, size_t length) {
    if (data == nullptr || length == 0 || length > 0x7fffffff) {
        return std::wstring();
    }

    const int input_length = static_cast<int>(length);
    UINT codepage = CP_UTF8;
    DWORD flags = MB_ERR_INVALID_CHARS;
    int wide_length = MultiByteToWideChar(
        codepage, flags, data, input_length, nullptr, 0);
    if (wide_length <= 0) {
        codepage = CP_ACP;
        flags = 0;
        wide_length = MultiByteToWideChar(
            codepage, flags, data, input_length, nullptr, 0);
    }
    if (wide_length <= 0) {
        return std::wstring();
    }

    std::wstring result(static_cast<size_t>(wide_length), L'\0');
    if (MultiByteToWideChar(codepage, flags, data, input_length,
            &result[0], wide_length) <= 0) {
        return std::wstring();
    }
    return result;
}

void SecureClear(std::wstring& value) {
    if (!value.empty()) {
        SecureZeroMemory(&value[0], value.size() * sizeof(wchar_t));
    }
    value.clear();
}

std::string WideToAnsi(const std::wstring& text) {
    if (text.empty() || text.size() > 0x7fffffff) {
        return std::string();
    }
    int length = WideCharToMultiByte(CP_ACP, 0, text.c_str(),
        static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return std::string();
    }
    std::string result(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_ACP, 0, text.c_str(),
        static_cast<int>(text.size()), &result[0], length, nullptr, nullptr);
    return result;
}

void EmitMessage(lua_State* L, const std::wstring& text, int icon) {
    if (L == nullptr) {
        return;
    }
    int top = lua_gettop(L);
    lua_getglobal(L, "message");
    if (!lua_isfunction(L, -1)) {
        lua_settop(L, top);
        return;
    }
    std::string ansi = WideToAnsi(text);
    lua_pushlstring(L, ansi.data(), ansi.size());
    lua_pushinteger(L, icon);
    if (lua_pcall(L, 2, 1, 0) != LUA_OK) {
        lua_settop(L, top);
        return;
    }
    lua_settop(L, top);
}

struct AuthState {
    bool initialized;
    bool connected;
    HWND submitted_login;
    HWND logged_login_window;
    ULONGLONG ctrl_q_last_sent;
};

void ResetAuthState(AuthState& state) {
    state.submitted_login = nullptr;
    state.logged_login_window = nullptr;
    state.ctrl_q_last_sent = 0;
}

struct AuthTitles {
    std::vector<std::wstring> login;
    std::wstring login_button;
    std::wstring connect_menu_item;
};

// Returns 1 if connected, 0 if waiting, -1 on error.
int AuthStepInternal(lua_State* L, const std::wstring& login,
        const std::wstring& password, const AuthTitles& titles,
        bool send_ctrl_q, int ctrl_q_retry_sec, bool debug,
        AuthState& state, bool& fatal, std::string& error) {
    fatal = false;
    const bool connected = CallIsConnected(L);
    if (!state.initialized) {
        state.initialized = true;
        state.connected = connected;
        EmitMessage(L, connected
            ? L"QUIK Auto Login: подключение к серверу уже установлено"
            : L"QUIK Auto Login: нет подключения к серверу QUIK — ожидание входа",
            connected ? 1 : 2);
    } else if (connected != state.connected) {
        state.connected = connected;
        EmitMessage(L, connected
            ? L"QUIK Auto Login: подключение к серверу QUIK восстановлено"
            : L"QUIK Auto Login: соединение с сервером QUIK потеряно",
            connected ? 1 : 2);
    }

    if (connected) {
        ResetAuthState(state);
        return 1;
    }

    if (state.logged_login_window != nullptr
        && !IsWindow(state.logged_login_window)) {
        HWND closed_window = state.logged_login_window;
        state.logged_login_window = nullptr;
        if (state.submitted_login == closed_window) {
            state.submitted_login = nullptr;
        }
        EmitMessage(L, L"QUIK Auto Login: окно входа закрыто", 1);
    }
    if (state.submitted_login != nullptr && !IsWindow(state.submitted_login)) {
        state.submitted_login = nullptr;
    }

    HWND login_window = FindQuikWindow(titles.login);
    if (login_window != nullptr) {
        if (login_window != state.logged_login_window) {
            state.logged_login_window = login_window;
            EmitMessage(L, L"QUIK Auto Login: найдено окно входа \""
                + NormalizeCaption(GetWindowCaption(login_window)) + L"\"", 1);
        }
        if (login_window != state.submitted_login) {
            HWND login_edit = FindChildByIndex(login_window, 1, L"Edit");
            HWND password_edit = FindChildByIndex(login_window, 2, L"Edit");
            HWND ok_button = FindActionButton(
                login_window, kLoginButtonCaptions, titles.login_button);
            if (login_edit == nullptr || password_edit == nullptr
                || ok_button == nullptr) {
                error = "QUIK login window: controls not found";
                return -1;
            }
            if (!SetWindowTextW(login_edit, login.c_str())) {
                error = "QUIK login window: failed to set login";
                return -1;
            }
            if (!SetWindowTextW(password_edit, password.c_str())) {
                error = "QUIK login window: failed to set password";
                return -1;
            }
            if (!PostMessageW(ok_button, BM_CLICK, 0, 0)) {
                error = "QUIK login window: failed to click OK";
                return -1;
            }
            EmitMessage(L,
                L"QUIK Auto Login: логин и пароль введены, нажимаю кнопку \""
                + NormalizeCaption(GetWindowCaption(ok_button)) + L"\"", 1);
            state.submitted_login = login_window;
        }
        return 0;
    }

    if (send_ctrl_q) {
        const ULONGLONG now = GetTickCount64();
        bool should_send = (state.ctrl_q_last_sent == 0);
        if (!should_send && ctrl_q_retry_sec > 0) {
            const ULONGLONG interval =
                static_cast<ULONGLONG>(ctrl_q_retry_sec) * 1000ULL;
            if (now >= state.ctrl_q_last_sent
                && now - state.ctrl_q_last_sent >= interval) {
                should_send = true;
            }
        }
        if (should_send) {
            const bool repeat = state.ctrl_q_last_sent != 0;
            if (!SendCtrlQ(L, repeat, titles.login,
                    titles.connect_menu_item, debug, fatal, error)) {
                if (!fatal) {
                    state.ctrl_q_last_sent = now;
                }
                return -1;
            }
            state.ctrl_q_last_sent = now;
        }
    }
    return 0;
}

std::wstring ReadStringArg(lua_State* L, int index) {
    if (lua_isnoneornil(L, index)) {
        return std::wstring();
    }
    size_t length = 0;
    const char* value = luaL_checklstring(L, index, &length);
    return BytesToWide(value, length);
}

bool ReadBoolArg(lua_State* L, int index) {
    if (lua_isnoneornil(L, index)) {
        return false;
    }
    if (lua_isboolean(L, index)) {
        return lua_toboolean(L, index) != 0;
    }
    if (lua_isnumber(L, index)) {
        return lua_tonumber(L, index) != 0.0;
    }
    if (lua_isstring(L, index)) {
        std::string text = lua_tostring(L, index);
        for (char& ch : text) {
            if (ch >= 'A' && ch <= 'Z') {
                ch = static_cast<char>(ch - 'A' + 'a');
            }
        }
        return text == "1" || text == "true" || text == "yes"
            || text == "on";
    }
    return false;
}

int ReadIntArg(lua_State* L, int index, int default_value) {
    if (lua_isnoneornil(L, index)) {
        return default_value;
    }
    lua_Integer value = luaL_checkinteger(L, index);
    if (value < 0 || value > 86400) {
        luaL_argerror(L, index, "value must be 0..86400 seconds");
        return default_value;
    }
    return static_cast<int>(value);
}

bool ReadCredentials(lua_State* L, std::wstring& wide_login,
        std::wstring& wide_password) {
    if (lua_gettop(L) < 2) {
        luaL_error(L, "Auth expects login and password");
        return false;
    }
    size_t login_length = 0;
    size_t password_length = 0;
    const char* login = luaL_checklstring(L, 1, &login_length);
    const char* password = luaL_checklstring(L, 2, &password_length);
    wide_login = BytesToWide(login, login_length);
    wide_password = BytesToWide(password, password_length);
    if (wide_login.empty() || wide_password.empty()) {
        SecureClear(wide_password);
        return false;
    }
    return true;
}

AuthTitles ReadTitles(lua_State* L, int login_index, int login_button_index,
        int connect_menu_item_index) {
    AuthTitles titles;
    std::wstring login_title = ReadStringArg(L, login_index);
    titles.login = MakeTitleList(login_title, kDefaultLoginTitles);
    titles.login_button = NormalizeCaption(
        ReadStringArg(L, login_button_index));
    titles.connect_menu_item = NormalizeCaption(
        ReadStringArg(L, connect_menu_item_index));
    return titles;
}

int lua_auth(lua_State* L) {
    int timeout_sec = 120;
    if (!lua_isnoneornil(L, 3)) {
        lua_Integer value = luaL_checkinteger(L, 3);
        if (value <= 0 || value > 3600) {
            return luaL_argerror(L, 3, "timeout must be 1..3600 seconds");
        }
        timeout_sec = static_cast<int>(value);
    }

    std::wstring wide_login;
    std::wstring wide_password;
    if (!ReadCredentials(L, wide_login, wide_password)) {
        lua_pushboolean(L, 0);
        lua_pushstring(L, "empty or invalid login/password");
        return 2;
    }
    AuthTitles titles = ReadTitles(L, 4, 5, 8);
    bool send_ctrl_q = ReadBoolArg(L, 6);
    int ctrl_q_retry_sec = ReadIntArg(L, 7, 120);
    bool debug = ReadBoolArg(L, 9);

    AuthState state = { false, false, nullptr, nullptr, 0 };
    bool fatal = false;
    std::string error;
    const ULONGLONG deadline = GetTickCount64() +
        static_cast<ULONGLONG>(timeout_sec) * 1000ULL;
    int step = 0;
    while (GetTickCount64() < deadline) {
        step = AuthStepInternal(L, wide_login, wide_password, titles, send_ctrl_q, ctrl_q_retry_sec, debug, state, fatal, error);
        if (step == 1) {
            SecureClear(wide_password);
            lua_pushboolean(L, 1);
            lua_pushstring(L, "");
            return 2;
        }
        if (step == -1) {
            SecureClear(wide_password);
            lua_pushboolean(L, 0);
            lua_pushstring(L, error.c_str());
            return 2;
        }
        Sleep(500);
    }

    SecureClear(wide_password);
    if (state.submitted_login != nullptr) {
        error = "timeout waiting for connection after login";
    } else {
        error = "timeout waiting for QUIK login window";
    }
    lua_pushboolean(L, 0);
    lua_pushstring(L, error.c_str());
    return 2;
}

int lua_auth_step(lua_State* L) {
    static AuthState state = { false, false, nullptr, nullptr, 0 };
    std::wstring wide_login;
    std::wstring wide_password;
    if (!ReadCredentials(L, wide_login, wide_password)) {
        lua_pushboolean(L, 0);
        lua_pushstring(L, "empty or invalid login/password");
        return 2;
    }
    AuthTitles titles = ReadTitles(L, 3, 4, 7);
    bool send_ctrl_q = ReadBoolArg(L, 5);
    int ctrl_q_retry_sec = ReadIntArg(L, 6, 120);
    bool debug = ReadBoolArg(L, 8);

    bool fatal = false;
    std::string error;
    int step = AuthStepInternal(L, wide_login, wide_password, titles,
        send_ctrl_q, ctrl_q_retry_sec, debug, state, fatal, error);
    SecureClear(wide_password);

    if (step == 1) {
        lua_pushboolean(L, 1);
        return 1;
    }
    if (step == 0) {
        lua_pushboolean(L, 0);
        return 1;
    }
    lua_pushnil(L);
    lua_pushstring(L, error.c_str());
    lua_pushboolean(L, fatal ? 1 : 0);
    return 3;
}

} // namespace

extern "C" __declspec(dllexport) int luaopen_AutoLogin(lua_State* L) {
    lua_pushcfunction(L, &lua_auth);
    lua_setglobal(L, "Auth");
    lua_pushcfunction(L, &lua_auth_step);
    lua_setglobal(L, "AuthStep");
    lua_pushboolean(L, 1);
    return 1;
}
