# QUIK Auto Login

Плагин для QUIK (x64, Lua 5.4), который постоянно работает в фоне: следит за появлением окон подключения/входа QUIK и автоматически вводит логин и пароль.

## Требования

- 64-битный QUIK для Windows.
- Скрипты QLua запускаются на Lua 5.4 (в QUIK 11 это режим по умолчанию).
- Рядом с QUIK доступна `lua54.dll` (поставляется вместе с QUIK).

## Сборка

- Visual Studio 2022, конфигурация `Release|x64` (проект собирает только x64 DLL).
- Заголовки Lua 5.4.1: `include/lua`.
- Импорт-библиотека: `lib/lua54.lib`.
- Результат сборки: `bin\QUIKAutoLogin.dll`.

## Установка

1. Скопировать в папку скриптов QUIK:
   - `bin\QUIKAutoLogin.dll`
   - `bin\QUIKAutoLogin.lua`
   - `bin\QUIKAutoLogin.cfg`
   - `bin\QUIKAutoLogin.credentials.txt`
2. В `QUIKAutoLogin.cfg` указать точные заголовки окон QUIK и при необходимости названия кнопок:
   ```ini
   login_window = Идентификация пользователя
   connect_window = Установка сетевого соединения
   login_button =
   connect_button =
   ```
   Если `login_button` / `connect_button` пустые, DLL перебирает стандартные названия кнопок; если заданы — ищется только указанная кнопка.
3. В `QUIKAutoLogin.credentials.txt` указать логин и пароль:
   ```ini
   login = ваш логин
   password = пароль
   ```
4. В QUIK: «Сервис → Lua-скрипты…» → добавить `QUIKAutoLogin.lua` → запустить.

Скрипт остаётся запущенным и каждые 500 мс проверяет окна QUIK. Файлы конфигурации перечитываются на ходу: если файла нет или в нём не заполнены данные, скрипт пишет ошибку в окно QUIK и продолжает ждать, не останавливаясь.

После успешного входа скрипт продолжает работать и снова выполнит вход, если окно появится при следующем обрыве/перезапуске сессии.

## API DLL

```lua
local ok, err = Auth(login, password, timeout_sec, login_window, connect_window, login_button, connect_button)
local state, err = AuthStep(login, password, login_window, connect_window, login_button, connect_button)
```

- `login`, `password` — строки; поддерживается UTF-8 и локальная ANSI-кодировка (CP_ACP).
- `login_window`, `connect_window` — необязательные заголовки окон; если не заданы, используются встроенные варианты (включая «Идентификация пользователя»).
- `login_button`, `connect_button` — необязательные точные названия кнопок; если пустые, перебираются стандартные варианты.
- `Auth`: `timeout_sec` по умолчанию 120 (допустимо 1..3600); возвращает `true` или `false, ошибка`.
- `AuthStep`: `true` — подключено, `false` — ждём, `nil, ошибка` — ошибка UI.

## Безопасность

Логин и пароль хранятся в `QUIKAutoLogin.credentials.txt` в открытом виде. Ограничьте доступ к файлу и не коммитьте его с реальными учётными данными.
