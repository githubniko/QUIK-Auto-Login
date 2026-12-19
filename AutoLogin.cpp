#include <windows.h>

#include <cstring>
#include <string>

#define LUA_BUILD_AS_DLL
#include "lua.hpp"

namespace {

const wchar_t* const kConnectTitles[] = {
    L"\u0423\u0441\u0442\u0430\u043d\u043e\u0432\u043a\u0430 \u0441\u0435\u0442\u0435\u0432\u043e\u0433\u043e \u0441\u043e\u0435\u0434\u0438\u043d\u0435\u043d\u0438\u044f",
    L"Network connection setting",
    nullptr
};

const wchar_t* const kLoginTitles[] = {
    L"\u0412\u043e\u0439\u0442\u0438 \u0432 \u0441\u0438\u0441\u0442\u0435\u043c\u0443",
    L"System login",
    L"Log in",
    nullptr
};

struct WindowSearch {
    DWORD pid;
    const wchar_t* const* titles;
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
    for (int i = 0; search->titles[i] != nullptr; ++i) {
        if (wcscmp(title, search->titles[i]) == 0) {
            search->found = hwnd;
            return FALSE;
        }
    }
    return TRUE;
}

HWND FindQuikWindow(const wchar_t* const* titles) {
    WindowSearch search = { GetCurrentProcessId(), titles, nullptr };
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

// Returns 1 if connected, 0 if waiting, -1 on error.
int AuthStepInternal(lua_State* L, const std::wstring& login,
        const std::wstring& password, AuthState& state, std::string& error) {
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

    HWND connect_window = FindQuikWindow(kConnectTitles);
    if (connect_window != nullptr) {
        if (connect_window != state.clicked_connect) {
            HWND enter_button = FindChildByIndex(
                connect_window, 3, L"Button");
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

    HWND login_window = FindQuikWindow(kLoginTitles);
    if (login_window != nullptr && login_window != state.submitted_login) {
        HWND login_edit = FindChildByIndex(login_window, 1, L"Edit");
        HWND password_edit = FindChildByIndex(login_window, 2, L"Edit");
        HWND ok_button = FindChildByIndex(login_window, 2, L"Button");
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

    AuthState state = { nullptr, nullptr };
    std::string error;
    const ULONGLONG deadline = GetTickCount64() +
        static_cast<ULONGLONG>(timeout_sec) * 1000ULL;
    int step = 0;
    while (GetTickCount64() < deadline) {
        step = AuthStepInternal(L, wide_login, wide_password, state, error);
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

    std::string error;
    int step = AuthStepInternal(L, wide_login, wide_password, state, error);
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
