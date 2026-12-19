#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

#define LUA_BUILD_AS_DLL
#include "lua.hpp"

namespace {

const wchar_t* const kDefaultConnectTitles[] = {
    L"\u0423\u0441\u0442\u0430\u043d\u043e\u0432\u043a\u0430 \u0441\u0435\u0442\u0435\u0432\u043e\u0433\u043e \u0441\u043e\u0435\u0434\u0438\u043d\u0435\u043d\u0438\u044f",
    L"Network connection setting",
    nullptr
};

const wchar_t* const kDefaultLoginTitles[] = {
    L"\u0418\u0434\u0435\u043d\u0442\u0438\u0444\u0438\u043a\u0430\u0446\u0438\u044f \u043f\u043e\u043b\u044c\u0437\u043e\u0432\u0430\u0442\u0435\u043b\u044f",
    L"\u0412\u043e\u0439\u0442\u0438 \u0432 \u0441\u0438\u0441\u0442\u0435\u043c\u0443",
    L"System login",
    L"Log in",
    nullptr
};

const wchar_t* const kConnectButtonCaptions[] = {
    L"Ввод",
    L"Ввод данных",
    L"Установить соединение",
    L"Подключиться",
    L"Войти",
    L"ОК",
    L"OK",
    L"Enter",
    L"Connect",
    L"Login",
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

struct AuthState {
    HWND clicked_connect;
    HWND submitted_login;
};

void ResetAuthState(AuthState& state) {
    state.clicked_connect = nullptr;
    state.submitted_login = nullptr;
}

struct AuthTitles {
    std::vector<std::wstring> connect;
    std::vector<std::wstring> login;
    std::wstring connect_button;
    std::wstring login_button;
};

// Returns 1 if connected, 0 if waiting, -1 on error.
int AuthStepInternal(lua_State* L, const std::wstring& login,
        const std::wstring& password, const AuthTitles& titles,
        AuthState& state, std::string& error) {
    if (CallIsConnected(L)) {
        ResetAuthState(state);
        return 1;
    }

    if (state.clicked_connect != nullptr && !IsWindow(state.clicked_connect)) {
        state.clicked_connect = nullptr;
    }
    if (state.submitted_login != nullptr && !IsWindow(state.submitted_login)) {
        state.submitted_login = nullptr;
    }

    HWND connect_window = FindQuikWindow(titles.connect);
    if (connect_window != nullptr) {
        if (connect_window != state.clicked_connect) {
            HWND enter_button = FindActionButton(
                connect_window, kConnectButtonCaptions, titles.connect_button);
            if (enter_button == nullptr) {
                error = "QUIK connection window: Enter button not found";
                return -1;
            }
            if (!PostMessageW(enter_button, BM_CLICK, 0, 0)) {
                error = "QUIK connection window: failed to click Enter";
                return -1;
            }
            state.clicked_connect = connect_window;
        }
        return 0;
    }

    HWND login_window = FindQuikWindow(titles.login);
    if (login_window != nullptr && login_window != state.submitted_login) {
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
        state.submitted_login = login_window;
        state.clicked_connect = nullptr;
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

AuthTitles ReadTitles(lua_State* L, int login_index, int connect_index,
        int login_button_index, int connect_button_index) {
    AuthTitles titles;
    std::wstring login_title = ReadStringArg(L, login_index);
    std::wstring connect_title = ReadStringArg(L, connect_index);
    titles.login = MakeTitleList(login_title, kDefaultLoginTitles);
    titles.connect = MakeTitleList(connect_title, kDefaultConnectTitles);
    titles.login_button = NormalizeCaption(
        ReadStringArg(L, login_button_index));
    titles.connect_button = NormalizeCaption(
        ReadStringArg(L, connect_button_index));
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
    AuthTitles titles = ReadTitles(L, 4, 5, 6, 7);

    AuthState state = { nullptr, nullptr };
    std::string error;
    const ULONGLONG deadline = GetTickCount64() +
        static_cast<ULONGLONG>(timeout_sec) * 1000ULL;
    int step = 0;
    while (GetTickCount64() < deadline) {
        step = AuthStepInternal(L, wide_login, wide_password, titles, state, error);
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
    } else if (state.clicked_connect != nullptr) {
        error = "timeout waiting for QUIK login window";
    } else {
        error = "timeout waiting for QUIK connection/login window";
    }
    lua_pushboolean(L, 0);
    lua_pushstring(L, error.c_str());
    return 2;
}

int lua_auth_step(lua_State* L) {
    static AuthState state = { nullptr, nullptr };
    std::wstring wide_login;
    std::wstring wide_password;
    if (!ReadCredentials(L, wide_login, wide_password)) {
        lua_pushboolean(L, 0);
        lua_pushstring(L, "empty or invalid login/password");
        return 2;
    }
    AuthTitles titles = ReadTitles(L, 3, 4, 5, 6);

    std::string error;
    int step = AuthStepInternal(L, wide_login, wide_password, titles, state, error);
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
    return 2;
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
