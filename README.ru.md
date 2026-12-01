<a href="https://flute-cms.com">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset=".github/banner-dark.png">
    <img alt="flute-samp, плагин для Flute CMS" src=".github/banner-light.png">
  </picture>
</a>

<p align="center">
  Связывает сервер SA-MP или open.mp (и CR:MP) с сайтом на Flute CMS. Это filterscript: сервер сам ходит на сайт по HTTP(S) и не открывает портов.
</p>

<p align="center">
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-blue"></a>
  <a href="https://sa-mp.mp"><img alt="SA-MP" src="https://img.shields.io/badge/SA--MP-0.3.7%20%7C%200.3.DL-555"></a>
  <a href="https://open.mp"><img alt="open.mp" src="https://img.shields.io/badge/open.mp-1.6.7-555"></a>
</p>

<p align="center"><a href="README.md">English</a> · <b>Русский</b></p>

<p align="center">
  <img src=".github/demo.gif" width="720" alt="Привязка игрового аккаунта в профиле сайта на Flute CMS">
</p>

> На живом сервере с игроками и с настоящим сайтом Flute filterscript ещё не запускался.

## Что умеет

- <img src=".github/icons/server-square.svg" width="18" height="18" align="top"> Передаёт сайту игроков онлайн с пингом, счётом, убийствами, смертями и временем на сервере, а также название, версию, карту и тикрейт.
- <img src=".github/icons/programming.svg" width="18" height="18" align="top"> Выполняет команды сайта: консольные команды, кик, сообщения в чат и на экран, баны и блокировки чата и всё, что объявит ваш режим (деньги, VIP, предметы). На каждую уходит ответ, выполняется она не больше одного раза.
- <img src=".github/icons/bell.svg" width="18" height="18" align="top"> Сообщает о входах, выходах, смертях, банах и блокировках вашей админ-системы и шлёт `player.stats`.
- <img src=".github/icons/link-round.svg" width="18" height="18" align="top"> `/link КОД` привязывает ник к сайту, `/sitelogin` даёт одноразовую ссылку для входа, `/sitebalance` показывает баланс на сайте.
- <img src=".github/icons/flag.svg" width="18" height="18" align="top"> `/report` отправляет жалобу с убийствами, смертями, счётом и последними строками чата игрока.
- <img src=".github/icons/widget.svg" width="18" height="18" align="top"> `/site` открывает меню сайта в диалогах. Сообщения на английском, русском или украинском.

## Что нужно на сайте

| Функция плагина | Модуль сайта | Цена |
|---|---|---|
| Привязка аккаунта, ссылка для входа, баланс, меню сайта, игроки онлайн | Ядро Flute | бесплатный |
| Баны и блокировки чата | [Sentinel](https://flute-cms.com) | платный |
| Статистика игроков | [Stats](https://flute-cms.com) | бесплатный |
| Жалобы на игроков | [Reports](https://flute-cms.com) | платный |

## Установка

1. Установите [pawn-requests 0.11.1](https://github.com/Southclaws/pawn-requests/releases/tag/v0.11.1) в `plugins/`: на Linux возьмите `plugins/requests.so` из архива релиза ниже (стандартный роняет сервер open.mp, когда сайт недоступен), на Windows стандартный `requests.dll`. Затем добавьте `requests` в `plugins` в `server.cfg` (SA-MP) или `"requests"` в `pawn.legacy_plugins` в `config.json` (open.mp).
2. Скачайте `flute-samp-filterscript-1.0.0.zip` из [Releases](https://github.com/Flute-CMS/flute-samp/releases), скопируйте `filterscripts/flute_link.amx` в `filterscripts/` и загрузите: `filterscripts flute_link` (SA-MP) или `"filterscripts/flute_link"` в `pawn.side_scripts` (open.mp).
3. На сайте: Админка → Серверы → ваш сервер → **GameLink** → скопируйте токен.
4. В консоли сервера или через RCON:

   ```
   flute_setup https://ваш-сайт.example flute_srv_xxxxxxxx
   ```

   Ответ `Connected to … (server #N)` значит, что всё работает, `flute_status` показывает состояние в любой момент.

## Настройки

`scriptfiles/flute_link.ini` создаётся при первом запуске со всеми ключами и комментариями. После правки: `reloadfs flute_link`. Что меняют в первую очередь:

| Ключ | По умолчанию | Смысл |
|---|---|---|
| `realm` | `main` | пространство ников на сайте; серверы с общей базой аккаунтов используют один realm |
| `language` | `en` | язык сообщений игрокам: `en`, `ru` или `uk` |
| `codepage` | `1251` | кодовая страница клиентов: `1251` (кириллица) или `1252` (западноевропейская) |
| `allow_raw` | `0` | выполнять консольные команды сайта |
| `allow_http` | `0` | разрешить адрес сайта с `http://` (только для сайта на этой же машине) |
| `cmd_link`, `cmd_login`, `cmd_balance`, `cmd_menu`, `cmd_settings` | `link`, `sitelogin`, `sitebalance`, `site`, `sitesettings` | команды чата без косой черты; пусто отключает команду |

Токен не покидает сервер: в каждом запросе id ключа и подпись, а из неподписанного ответа плагин ничего не выполняет. `flute_setup` работает только в консоли сервера.

Все ключи, идентичность, интеграция с режимом, безопасность и чего пока нет: [docs/connect](docs/connect/README.ru.md).

## Ссылки

[Flute CMS](https://flute-cms.com) · [Все плагины](https://github.com/Flute-CMS) · [Полная документация](docs/connect/README.ru.md) · Лицензия: [GPL-3.0](LICENSE)
