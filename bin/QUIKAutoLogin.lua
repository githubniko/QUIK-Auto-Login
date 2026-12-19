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

local function parse_bool(value)
    if value == nil then
        return false
    end
    local text = string.lower(trim(value))
    if text == "" or text == "0" or text == "false" or text == "no"
        or text == "off" then
        return false
    end
    if text == "1" or text == "true" or text == "yes" or text == "on" then
        return true
    end
    return nil, "invalid boolean value: " .. tostring(value)
end

local function parse_nonneg_int(value, default_value)
    if value == nil or trim(value) == "" then
        return default_value
    end
    local number = tonumber(trim(value))
    if not number or number < 0 or number % 1 ~= 0 then
        return nil, "invalid non-negative integer value: " .. tostring(value)
    end
    return math.floor(number)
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
    local send_ctrl_q, bool_err = parse_bool(cfg.send_ctrl_q_on_disconnect)
    if send_ctrl_q == nil then
        return nil, bool_err
    end
    local retry_sec, retry_err = parse_nonneg_int(
        cfg.send_ctrl_q_retry_sec, 120)
    if retry_sec == nil then
        return nil, retry_err
    end
    local debug, debug_err = parse_bool(cfg.debug)
    if debug == nil then
        return nil, debug_err
    end
    return {
        login = login,
        password = password,
        login_window = login_window,
        login_button = cfg.login_button or "",
        connect_menu_item = cfg.connect_menu_item or "",
        send_ctrl_q_on_disconnect = send_ctrl_q,
        send_ctrl_q_retry_sec = retry_sec,
        debug = debug,
    }
end

function main()
    local last_error = nil
    local last_config = nil

    message("AutoLogin: script started", 1)
    while not g_stopped do
        local settings, load_err = load_settings()
        if not settings then
            if load_err ~= last_error then
                last_error = load_err
                message("AutoLogin: " .. tostring(load_err), 3)
            end
        else
            local config_key = tostring(settings.login_window) .. "|"
                .. tostring(settings.login_button) .. "|"
                .. tostring(settings.connect_menu_item) .. "|"
                .. tostring(settings.send_ctrl_q_on_disconnect) .. "|"
                .. tostring(settings.send_ctrl_q_retry_sec) .. "|"
                .. tostring(settings.debug)
            if config_key ~= last_config then
                last_config = config_key
                message(string.format(
                    "AutoLogin: config loaded (ctrl_q=%s, retry=%ss)",
                    tostring(settings.send_ctrl_q_on_disconnect),
                    tostring(settings.send_ctrl_q_retry_sec)), 1)
            end

            local ok, err, fatal = AuthStep(
                settings.login,
                settings.password,
                settings.login_window,
                settings.login_button,
                settings.send_ctrl_q_on_disconnect,
                settings.send_ctrl_q_retry_sec,
                settings.connect_menu_item,
                settings.debug)
            if ok == nil then
                if err ~= last_error then
                    last_error = err
                    message("AutoLogin: " .. tostring(err), 3)
                end
                if fatal then
                    message("AutoLogin: fatal error, stopping script", 3)
                    g_stopped = true
                end
            else
                last_error = nil
            end
        end
        sleep(500)
    end
    message("AutoLogin: script stopped", 1)
end
