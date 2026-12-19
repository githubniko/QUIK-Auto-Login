package.cpath = getScriptPath() .. "\\QUIK?.dll"

require("AutoLogin")

local g_stopped = false

function OnStop(flag)
    g_stopped = true
    return 3000
end

local function trim(text)
    return (text:gsub("^%s+", ""):gsub("%s+$", ""))
end

local function read_values(path)
    local file = io.open(path, "rb")
    if not file then
        return nil, "file not found: " .. path
    end
    local values = {}
    local first_line = true
    for line in file:lines() do
        line = line:gsub("\r$", "")
        if first_line then
            first_line = false
            line = line:gsub("^\239\187\191", "")
        end
        if not line:match("^%s*[#;]") and trim(line) ~= "" then
            local key, value = line:match("^%s*([^=]-)%s*=%s*(.-)%s*$")
            if key and key ~= "" then
                values[string.lower(trim(key))] = trim(value)
            end
        end
    end
    file:close()
    return values
end

local function load_settings()
    local script_dir = getScriptPath()
    local cfg, cfg_err = read_values(script_dir .. "\\QUIKAutoLogin.cfg")
    if not cfg then
        return nil, cfg_err
    end
    local creds, creds_err = read_values(
        script_dir .. "\\QUIKAutoLogin.credentials.txt")
    if not creds then
        return nil, creds_err
    end
    local login = creds.login
    local password = creds.password
    if not login or login == "" or not password or password == "" then
        return nil, "login/password not set in QUIKAutoLogin.credentials.txt"
    end
    local login_window = cfg.login_window
    if not login_window or login_window == "" then
        login_window = "Идентификация пользователя"
    end
    local connect_window = cfg.connect_window
    if not connect_window or connect_window == "" then
        connect_window = "Установка сетевого соединения"
    end
    return {
        login = login,
        password = password,
        login_window = login_window,
        connect_window = connect_window,
        login_button = cfg.login_button or "",
        connect_button = cfg.connect_button or "",
    }
end

function main()
    local last_error = nil

    while not g_stopped do
        local settings, load_err = load_settings()
        if not settings then
            if load_err ~= last_error then
                last_error = load_err
                message("AutoLogin: " .. tostring(load_err), 3)
            end
        else
            local ok, err = AuthStep(
                settings.login,
                settings.password,
                settings.login_window,
                settings.connect_window,
                settings.login_button,
                settings.connect_button)
            if ok == nil then
                if err ~= last_error then
                    last_error = err
                    message("AutoLogin: " .. tostring(err), 3)
                end
            else
                last_error = nil
            end
        end
        sleep(500)
    end
end
