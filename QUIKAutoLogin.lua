package.cpath = getScriptPath() .. "\\QUIK?.dll"

require("AutoLogin")

local g_stopped = false

function OnStop(flag)
    g_stopped = true
    return 3000
end

function main()
    local login = "ваш логин"
    local passwd = "пароль"
    local last_error = nil

    while not g_stopped do
        local ok, err = AuthStep(login, passwd)
        if ok == nil then
            if err ~= last_error then
                last_error = err
                message("AutoLogin: " .. tostring(err), 3)
            end
        else
            last_error = nil
        end
        sleep(500)
    end
end
