<a href="https://flute-cms.com">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset=".github/banner-dark.png">
    <img alt="flute-samp, plugin for Flute CMS" src=".github/banner-light.png">
  </picture>
</a>

<p align="center">
  Connects a SA-MP or open.mp server (CR:MP too) to a Flute CMS site. A filterscript: the server calls the site over HTTP(S) and opens no ports.
</p>

<p align="center">
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-blue"></a>
  <a href="https://sa-mp.mp"><img alt="SA-MP" src="https://img.shields.io/badge/SA--MP-0.3.7%20%7C%200.3.DL-555"></a>
  <a href="https://open.mp"><img alt="open.mp" src="https://img.shields.io/badge/open.mp-1.6.7-555"></a>
</p>

<p align="center"><b>English</b> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <img src=".github/demo.gif" width="720" alt="Linking a game account in the profile of a Flute CMS site">
</p>

> Not run on a live server with players or against a real Flute site yet.

## Features

- <img src=".github/icons/server-square.svg" width="18" height="18" align="top"> Sends the site the online players with ping, score, kills, deaths and time on the server, plus host name, version, map and tick rate.
- <img src=".github/icons/programming.svg" width="18" height="18" align="top"> Runs site commands: console commands, kicks, chat and on-screen messages, bans and chat blocks, and anything your gamemode declares (money, VIP, items). Each one is answered and runs at most once.
- <img src=".github/icons/bell.svg" width="18" height="18" align="top"> Reports joins, quits, deaths, bans and blocks from your admin system, and `player.stats`.
- <img src=".github/icons/link-round.svg" width="18" height="18" align="top"> `/link CODE` links the nickname to the site, `/sitelogin` gives a one-time sign-in link, `/sitebalance` shows the site balance.
- <img src=".github/icons/flag.svg" width="18" height="18" align="top"> `/report` sends a report with the target's kills, deaths, score and last chat lines.
- <img src=".github/icons/widget.svg" width="18" height="18" align="top"> `/site` opens the site menu in dialogs. Messages in English, Russian or Ukrainian.

## What the site needs

| Plugin feature | Site module | Price |
|---|---|---|
| Account linking, sign-in link, site balance, site menu, online players | Flute core | free |
| Bans and chat blocks | [Sentinel](https://flute-cms.com) | paid |
| Player statistics | [Stats](https://flute-cms.com) | free |
| Player reports | [Reports](https://flute-cms.com) | paid |

## Install

1. Install [pawn-requests 0.11.1](https://github.com/Southclaws/pawn-requests/releases/tag/v0.11.1) into `plugins/`: on Linux take `plugins/requests.so` from the release archive below (the stock one aborts an open.mp server when the site is unreachable), on Windows the stock `requests.dll`. Then add `requests` to `plugins` in `server.cfg` (SA-MP) or `"requests"` to `pawn.legacy_plugins` in `config.json` (open.mp).
2. Download `flute-samp-filterscript-1.0.0.zip` from [Releases](https://github.com/Flute-CMS/flute-samp/releases), copy `filterscripts/flute_link.amx` to `filterscripts/` and load it: `filterscripts flute_link` (SA-MP) or `"filterscripts/flute_link"` in `pawn.side_scripts` (open.mp).
3. On the site: Admin → Servers → your server → **GameLink** → copy the token.
4. In the server console or over RCON:

   ```
   flute_setup https://your-site.example flute_srv_xxxxxxxx
   ```

   `Connected to … (server #N)` means it works, `flute_status` shows the state at any time.

## Settings

`scriptfiles/flute_link.ini`, created on first start with every key and a comment. Run `reloadfs flute_link` after a change. The keys you change first:

| Key | Default | Meaning |
|---|---|---|
| `realm` | `main` | name space of nicknames on the site; servers sharing one account base share one realm |
| `language` | `en` | player messages: `en`, `ru` or `uk` |
| `codepage` | `1251` | code page of the game clients: `1251` (Cyrillic) or `1252` (Western European) |
| `allow_raw` | `0` | run console commands sent by the site |
| `allow_http` | `0` | allow an `http://` site address (only for a site on this machine) |
| `cmd_link`, `cmd_login`, `cmd_balance`, `cmd_menu`, `cmd_settings` | `link`, `sitelogin`, `sitebalance`, `site`, `sitesettings` | chat commands without the slash; empty switches one off |

The token never leaves the server: every request carries the key id and a signature, and the plugin runs nothing from an unsigned answer. `flute_setup` works only in the server console.

Every key, identity, gamemode integration, security and what is not supported yet: [docs/connect](docs/connect/README.md).

## Links

[Flute CMS](https://flute-cms.com) · [All plugins](https://github.com/Flute-CMS) · [Full documentation](docs/connect/README.md) · License: [GPL-3.0](LICENSE)
