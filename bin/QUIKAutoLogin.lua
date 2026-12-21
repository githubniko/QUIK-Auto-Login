package.cpath = getScriptPath() .. "\\QUIK?.dll"

require("AutoLogin")

local g_stopped = false

--- Устанавливает флаг остановки скрипта по запросу QUIK.
--- @param flag number признак остановки, переданный терминалом QUIK
--- @return number timeout задержка остановки в миллисекундах
function OnStop(flag)
    g_stopped = true
    return 3000
end

--- Удаляет пробельные символы в начале и конце строки.
--- @param text string исходная строка
--- @return string trimmed строка без крайних пробелов
local function trim(text)
    return (text:gsub("^%s+", ""):gsub("%s+$", ""))
end

--- Читает пары "ключ = значение" из текстового файла.
--- @param path string полный путь к файлу
--- @return table|nil values словарь значений или nil при ошибке
--- @return string|nil err описание ошибки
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

--- Преобразует текстовое значение конфигурации в boolean.
--- @param value string|nil значение из конфигурации
--- @return boolean|nil result распознанное значение или nil при ошибке
--- @return string|nil err описание ошибки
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

--- Преобразует неотрицательное целое из конфигурации с проверкой верхней границы.
--- @param value string|nil значение из конфигурации
--- @param default_value number значение по умолчанию для пустого значения
--- @param max_value number максимально допустимое значение
--- @return number|nil result целое число или nil при ошибке
--- @return string|nil err описание ошибки
local function parse_nonneg_int(value, default_value, max_value)
    if value == nil or trim(value) == "" then
        return default_value
    end
    local number = tonumber(trim(value))
    if not number or number < 0 or number > max_value or number % 1 ~= 0 then
        return nil, "invalid integer value (0.." .. tostring(max_value) .. "): "
            .. tostring(value)
    end
    return math.floor(number)
end

local DEFAULT_TRADE_SESSION_WORKDAYS = "6:50 - 23:50"
local DEFAULT_TRADE_SESSION_WEEKEND = "9:50 - 19:00"

--- Разбирает время суток в формате ЧЧ:ММ или ЧЧ.ММ.
--- @param value string текст времени
--- @return number|nil minutes минуты от начала суток или nil при ошибке
local function parse_time_of_day(value)
    local text = trim(value)
    local hours, minutes = text:match("^(%d%d?)%s*[:%.]%s*(%d%d)$")
    if not hours then
        return nil
    end
    hours = tonumber(hours)
    minutes = tonumber(minutes)
    if not hours or not minutes or hours > 23 or minutes > 59 then
        return nil
    end
    return hours * 60 + minutes
end

--- Разбирает интервал "ЧЧ:ММ - ЧЧ:ММ"; конец меньше начала означает переход через полночь.
--- @param value string текст интервала
--- @return table|nil range интервал { start, finish, text } или nil
--- @return string|nil err описание ошибки
local function parse_time_range(value)
    local text = trim(value or "")
    local start_text, end_text = text:match("^(.-)%s*%-%s*(.-)$")
    if not start_text then
        return nil, "invalid time range (expected HH:MM - HH:MM): "
            .. tostring(value)
    end
    local start_minutes = parse_time_of_day(start_text)
    local end_minutes = parse_time_of_day(end_text)
    if not start_minutes or not end_minutes then
        return nil, "invalid time range (expected HH:MM - HH:MM): "
            .. tostring(value)
    end
    if start_minutes == end_minutes then
        return nil, "time range start and end must differ: " .. tostring(value)
    end
    return {
        start = start_minutes,
        finish = end_minutes,
        text = text,
    }
end

--- Читает интервал из конфига или использует значение по умолчанию.
--- @param value string|nil значение из конфига
--- @param default_value string значение по умолчанию
--- @return table|nil range интервал { start, finish, text } или nil
--- @return string|nil err описание ошибки
local function read_time_range(value, default_value)
    if value == nil or trim(value) == "" then
        value = default_value
    end
    return parse_time_range(value)
end

--- Проверяет, входит ли время в интервал (границы включительно).
--- @param minutes number минуты от начала суток
--- @param range table интервал { start, finish }
--- @return boolean active true, если время внутри интервала
local function is_time_in_range(minutes, range)
    if range.start < range.finish then
        return minutes >= range.start and minutes <= range.finish
    end
    return minutes >= range.start or minutes <= range.finish
end

--- Определяет, разрешён ли автовход по локальному времени компьютера.
--- @param settings table настройки с интервалами торговых сессий
--- @return boolean active true, если автовход разрешён сейчас
local function is_trade_session_active(settings)
    local now = os.date("*t")
    local is_weekend = now.wday == 1 or now.wday == 7
    local range = is_weekend and settings.trade_session_weekend
        or settings.trade_session_workdays
    return is_time_in_range(now.hour * 60 + now.min, range)
end

--- Загружает и проверяет настройки из конфигурации и файла учётных данных.
--- @return table|nil settings проверенные настройки или nil при ошибке
--- @return string|nil err описание ошибки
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
        cfg.send_ctrl_q_retry_sec, 120, 86400)
    if retry_sec == nil then
        return nil, retry_err
    end
    local debug, debug_err = parse_bool(cfg.debug)
    if debug == nil then
        return nil, debug_err
    end
    local use_trade_session_hours, session_bool_err = parse_bool(
        cfg.use_trade_session_hours)
    if use_trade_session_hours == nil then
        return nil, "use_trade_session_hours: " .. session_bool_err
    end
    local workdays_range = nil
    local weekend_range = nil
    if use_trade_session_hours then
        local range_err = nil
        workdays_range, range_err = read_time_range(
            cfg.trade_session_workdays, DEFAULT_TRADE_SESSION_WORKDAYS)
        if not workdays_range then
            return nil, "trade_session_workdays: " .. range_err
        end
        weekend_range, range_err = read_time_range(
            cfg.trade_session_weekend, DEFAULT_TRADE_SESSION_WEEKEND)
        if not weekend_range then
            return nil, "trade_session_weekend: " .. range_err
        end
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
        use_trade_session_hours = use_trade_session_hours,
        trade_session_workdays = workdays_range,
        trade_session_weekend = weekend_range,
    }
end

--- Запускает основной цикл наблюдения за подключением и окном входа QUIK.
--- @return nil
function main()
    local last_load_error = nil
    local last_auth_error = nil
    local last_config = nil
    local last_session_monitoring = nil
    local last_session_active = nil

    message("AutoLogin: script started", 1)
    while not g_stopped do
        local settings, load_err = load_settings()
        if not settings then
            if load_err ~= last_load_error then
                last_load_error = load_err
                message("AutoLogin: " .. tostring(load_err), 3)
            end
        else
            last_load_error = nil
            local workdays_text = settings.trade_session_workdays
                and settings.trade_session_workdays.text or ""
            local weekend_text = settings.trade_session_weekend
                and settings.trade_session_weekend.text or ""
            local config_key = tostring(settings.login_window) .. "|"
                .. tostring(settings.login_button) .. "|"
                .. tostring(settings.connect_menu_item) .. "|"
                .. tostring(settings.send_ctrl_q_on_disconnect) .. "|"
                .. tostring(settings.send_ctrl_q_retry_sec) .. "|"
                .. tostring(settings.debug) .. "|"
                .. tostring(settings.use_trade_session_hours) .. "|"
                .. workdays_text .. "|" .. weekend_text
            if config_key ~= last_config then
                last_config = config_key
                message(string.format(
                    "AutoLogin: config loaded (ctrl_q=%s, retry=%ss, sessions=%s)",
                    tostring(settings.send_ctrl_q_on_disconnect),
                    tostring(settings.send_ctrl_q_retry_sec),
                    settings.use_trade_session_hours
                        and (workdays_text .. " / " .. weekend_text)
                        or "off"), 1)
            end

            local session_active = true
            if settings.use_trade_session_hours then
                session_active = is_trade_session_active(settings)
            end
            if settings.use_trade_session_hours ~= last_session_monitoring then
                last_session_monitoring = settings.use_trade_session_hours
                if not settings.use_trade_session_hours then
                    message("AutoLogin: режим торговых сессий отключён"
                        .. " — автовход работает круглосуточно", 1)
                else
                    message(string.format(
                        "AutoLogin: режим торговых сессий включён"
                        .. " (будни %s, выходные %s, время компьютера)",
                        workdays_text, weekend_text), 1)
                end
            end
            if session_active ~= last_session_active then
                last_session_active = session_active
                if settings.use_trade_session_hours then
                    message(session_active
                        and "AutoLogin: торговая сессия активна"
                            .. " — автовход разрешён"
                        or "AutoLogin: вне торговой сессии"
                            .. " — автовход приостановлен", 1)
                end
            end

            if session_active then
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
                    if err ~= last_auth_error then
                        last_auth_error = err
                        message("AutoLogin: " .. tostring(err), 3)
                    end
                    if fatal then
                        message("AutoLogin: fatal error, stopping script", 3)
                        g_stopped = true
                    end
                else
                    last_auth_error = nil
                end
            end
        end
        sleep(500)
    end
    message("AutoLogin: script stopped", 1)
end
