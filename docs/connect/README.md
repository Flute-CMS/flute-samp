# FluteSampConnect

[Русский](README.ru.md)

Filterscript for SA-MP 0.3.7 / 0.3.DL and open.mp servers (CR:MP servers run on the same software) that connects the server to a [Flute CMS](https://flute-cms.com) site over the GameLink v1 protocol. The server calls the site over HTTP(S) and opens no ports of its own; the site never calls the server.

Version 1.0.0. It has not been run on a live server with real players or against a real Flute site yet, nor on SA-MP 0.3.7 or Windows.

## What it does

- Reports the server to the site: online players with ping, score, kills, deaths and time on the server; host name, version, map, tick rate.
- Runs what the site sends: console commands, kicks, chat and on-screen messages, bans and chat blocks, and anything your gamemode declares (money, VIP, items). Every command is answered and runs at most once, even after a restart.
- Tells the site what happens: joins, quits, deaths, and bans or blocks your admin system issues.
- Sends `player.stats` with what deaths do not say: `shots` and `hits` (bullets that hit a player or NPC; both from `OnPlayerWeaponShot`, which needs lag compensation and misses driver drive-by and shots at a player in a vehicle), `damage` dealt to other players, `suicides` (deaths with nobody to blame, falls and drowning included), `teamkills` (killer and victim on the same `SetPlayerTeam` team) and `npcs` (NPCs the site does not see as players). Each event holds what changed since the previous one for that player and goes once a minute, when the player leaves, before a gamemode change and when the filterscript unloads. Only players the site sees are counted. While the site is unreachable the numbers wait in memory and leave in one event. Deaths carry no `tags`: SA-MP has no rounds, scopes, smoke or flashbangs to tell them from.
- `/link CODE` links the nickname to a site account, `/sitelogin` gives a one-time sign-in link, `/sitebalance` shows the site balance.
- `/site` opens the site's menu in dialogs: pages, buttons with prices, switches, confirmations, links. `/sitesettings` opens its settings page. The menu itself is built on the site.
- `/report` lets a player report another player to the site's moderators: pick who in a list dialog (or `/report name`, part of a nickname or a player id), then why. The site gets `chat.report` with the target, the reason code, the target's kills, deaths and score, and the target's chat lines from the last 5 minutes (up to 10, oldest first). Chat is kept in memory only and dropped when the player leaves. One report on the same player per 5 minutes and at most 3 per 10 minutes from one nickname. There is no `map`, `match_id` or `round`: SA-MP has no matches.
- Messages to players in English, Russian or Ukrainian.

The commands are prefixed with `site` because a filterscript sees commands before the gamemode, and many gamemodes already have their own `/login`, `/balance` or `/menu`. `/report` keeps its usual name, so if the gamemode has its own `/report`, the filterscript takes it over: rename `cmd_report` or leave it empty. Rename any of them in the settings.

| Site action | On the server |
|---|---|
| `raw` | the console command (off by default; the first word of every part, split on `;` and line breaks, is checked against a blacklist) |
| `player.kick` | kick with the reason in chat |
| `message.player`, `message.broadcast` | chat |
| `message.title`, `notify.player` | on-screen text (`GameTextForPlayer`, style 3); `notify.player` also writes the text to chat |
| `ban.apply`, `ban.lift` | the filterscript's own ban list by nickname, with duration; checked on join |
| `comms.gag`, `comms.unblock` | the filterscript's own chat block by nickname, with duration |
| `menu.refresh` | drops the cached menu of one player or of everyone |
| `group.add`, `economy.deposit`, `samp.*` and any other name | only when the gamemode declares it (see [Gamemode integration](#gamemode-integration)) |

If the gamemode declares `ban.apply`, `comms.gag` or any other built-in name, the gamemode handles it instead of the filterscript. The plugin reports to the site only the actions it can run, so the site does not sell what the server cannot deliver. Anything else is answered `unsupported_action`.

## What it does not do yet

- The menu is text in dialogs: no images, no descriptions under items, no QR codes, no text input. Text from the site is converted to the server's code page: ₽ becomes `RUB`, emoji are dropped. A link is shown in chat and in a dialog; the game cannot open a browser, and SA-MP dialogs do not let the player copy text.
- No voice mute: `comms.mute` is answered `unsupported_action` unless the gamemode declares it (for example with SampVoice).
- No item or weapon delivery without the gamemode: `samp.weapon.give` and similar are left to `FluteLink_OnAction`.
- Players are known by nickname only (see [Identity](#identity)). Without the gamemode's login integration anyone can join under someone else's nickname.
- pawn-requests gives no response headers, so `Retry-After` is not read: after a `429` the filterscript waits a minute, after a `5xx` it backs off from 5 seconds up to 2 minutes. A `503` that is not JSON is taken for a site restart and sent again as is, up to 3 times a second apart.
- Selling for real money on GTA San Andreas servers may break Rockstar's mod rules; the plugin does not change that.

## Install

1. Install [pawn-requests 0.11.1](https://github.com/Southclaws/pawn-requests/releases/tag/v0.11.1) into `plugins/`: on Linux `plugins/requests.so` from the release archive, on Windows the stock `requests.dll`. The stock `requests.so` exports the C++ runtime it carries, binds to the one omp-server exports and aborts the server on the first request that fails (site down, refused connection, untrusted certificate). The archive's copy is the same file with every symbol it defines bound to itself (`tools/patch-requests.py`): a failed request is logged and retried.
   - SA-MP: add `requests` (`requests.so` on Linux) to `plugins` in `server.cfg`.
   - open.mp: add `"requests"` to `pawn.legacy_plugins` in `config.json`.
2. Copy `filterscripts/flute_link.amx` from the release archive to `filterscripts/` and load it: `filterscripts flute_link` in `server.cfg` (SA-MP) or `"filterscripts/flute_link"` in `pawn.side_scripts` (open.mp).
3. On the site: Admin > Servers > your server > **GameLink** > copy the token.
4. In the server console (or over remote RCON, with no RCON admin logged in in the game):

   ```
   flute_setup https://your-site.example flute_srv_xxxxxxxx
   ```

   `Connected to … (server #N)` means it works. `flute_status` shows the state at any time.

The address and token are saved to `scriptfiles/flute_link.ini`. The filterscript never prints the token, but the console log keeps the command you typed. If the log is shared, write the token into the file instead and run `reloadfs flute_link`.

`flute_setup` is refused while any player in the game is logged in as an RCON admin: the server does not tell a script where an RCON command came from, and an in-game admin could otherwise move the link to a site of their own. An `http://` address is refused unless `allow_http = 1`.

GameLink setup on the server page in the Flute admin (Servers → server → Plugins):

![GameLink setup in the Flute admin](../images/connect-en.webp)

Players link their game account in their profile: Settings → Linked accounts → Get code.

![Linking a game account in the profile](../images/profile-link-en.gif)

## Settings

`scriptfiles/flute_link.ini` is created on first start with every key and a comment. After a change: `reloadfs flute_link`.

| Key | Default | Meaning |
|---|---|---|
| `url`, `token` | empty | site address (a sub-directory works) and the server token |
| `allow_http` | `0` | allow an `http://` site address. Plain HTTP can be read and changed by anyone on the way; use it only for a site on the same machine |
| `realm` | `main` | name space of nicknames on the site, `a-z 0-9 _ -`, up to 32 characters. Servers sharing one account base share one realm |
| `language` | `en` | player messages: `en`, `ru` or `uk` |
| `codepage` | `1251` | code page of the game clients: `1251` (Cyrillic) or `1252` (Western European) |
| `allow_raw` | `0` | run console commands sent by the site |
| `raw_blacklist` | `rcon_password, password, rcon, exit, gmx, changemode, loadfs, unloadfs, reloadfs, loadplugin, exec, flute_setup` | first words the site may never run, in any part of the command. Case and blanks do not matter. A first word with anything other than `a-z 0-9 _` is always refused, and so are `rcon_password`, `password`, `rcon`, `exec`, `loadfs`, `unloadfs`, `reloadfs`, `loadplugin`, `gmx`, `changemode`, `exit`, `bind`, `alias` and the filterscript's own `flute_*` commands, whatever the list says |
| `report_deaths` | `1` | send `player.death` events |
| `report_stats` | `1` | send `player.stats` |
| `cmd_link`, `cmd_login`, `cmd_balance`, `cmd_menu`, `cmd_settings` | `link`, `sitelogin`, `sitebalance`, `site`, `sitesettings` | chat commands without the slash; empty switches one off |
| `cmd_report` | `report` | the report command; empty switches reports off (chat is then not kept either) |
| `report_reasons` | `cheat, abuse, grief, other` | reasons in the dialog, comma-separated: the code the site receives, optionally `:Label` (`rp:Breaking RP rules`). These four codes are the site's categories and have built-in labels in every language; any other code shows the label or the code itself. Up to 12 |
| `report_same_target_seconds` | `300` | one report on the same player per this many seconds |
| `report_max`, `report_window_seconds` | `3`, `600` | at most this many reports in this many seconds from one nickname |
| `report_chat_lines` | `10` | last chat lines of the target (from the last 5 minutes) sent with a report, 0-10 |
| `dialog_id` | `32700` | dialog id of the menu; change it if the gamemode uses it |
| `chat_prefix` | empty | prefix of the filterscript's chat lines; empty takes the language's `[Site]` |
| `platform_software` | empty | what the site shows as the server software; empty reports `open.mp …` or `SA-MP …` from the server version. Set `CR:MP` on a CR:MP server |

State (answered command ids for 24 hours, unsent acks and events, the ban and block lists) lives in `scriptfiles/flute_link.db` (SQLite).

## Identity

A player is `{"type": "samp", "value": "<realm>:<nickname>"}`: the realm from the settings, a colon, and the nickname in lower case. The nickname is converted from the server's code page to Unicode before lowering (A-Z, Latin-1 letters, Cyrillic А-Я and Ѐ-Џ, Ґ, Œ, Š, Ž, Ÿ), so `Вася_Пупкин` on a cp1251 server becomes `main:вася_пупкин`. A nickname the site would not accept (outside 3-24 characters of `0-9 A-Z a-z [ ] _ $ = ( ) @ .` and letters) is not reported, and its owner is told why.

The server has no way to prove a nickname belongs to a person, so the site treats the identity as unverified. A player who renames on the server is a new identity on the site.

The player check for this server is set in the same place, under "For power users":

![Player check settings](../images/auth-en.webp)

## Gamemode integration

Include `include/flute_link.inc` in the gamemode. Everything goes through `CallRemoteFunction`, so the gamemode works the same when the filterscript is not loaded.

```pawn
#include <flute_link>

public FluteLink_OnReady()
{
    FluteLink_UseLogin();                     // players reach the site only after FluteLink_PlayerLoggedIn
    FluteLink_DeclareAction("economy.deposit");
    FluteLink_DeclareAction("group.add");
    return 1;
}

// in your login code, after the password check:
FluteLink_PlayerLoggedIn(playerid);

public FluteLink_OnAction(commandid, playerid, const action[], const nick[], const args[])
{
    // playerid is INVALID_PLAYER_ID when the player is offline
    if (!strcmp(action, "economy.deposit"))
    {
        new cents = FluteLink_ArgCents(args, "amount");
        if (cents <= 0) return FLUTE_INVALID;
        // add cents / 100 to the account of nick, online or not
        return FLUTE_DONE;
    }
    return FLUTE_UNSUPPORTED;
}
```

| Function | What it does |
|---|---|
| `FluteLink_UseLogin()` | the gamemode has accounts: a player reaches the site only after `FluteLink_PlayerLoggedIn`. The site then shows the server's login as `login_integration: true` |
| `FluteLink_PlayerLoggedIn(playerid)`, `FluteLink_PlayerLoggedOut(playerid)` | login and logout (or a character switch) |
| `FluteLink_DeclareAction(name)` | an action the gamemode runs; call it in `FluteLink_OnReady`, which also runs after the filterscript is reloaded |
| `FluteLink_OnAction(...)` | return `FLUTE_DONE`, `FLUTE_FAILED`, `FLUTE_INVALID` (bad arguments, never retried), `FLUTE_UNSUPPORTED`, `FLUTE_DEFER_OFFLINE` / `FLUTE_DEFER_DEAD` / `FLUTE_DEFER_FULL` (try again later), or `FLUTE_PENDING` and finish within 4 minutes with `FluteLink_Complete` |
| `FluteLink_Complete(commandid, status, reason[] = "")` | the outcome of a pending action, or a failure reason (`"insufficient_funds"`) given right inside `FluteLink_OnAction` |
| `FluteLink_ReportSanction(nick, kind, issued, reason, duration, adminid, source)` | a ban, gag or mute your admin system issued or lifted; `kind` is `ban`, `gag`, `mute` (`all` when lifting) |
| `FluteLink_SendEvent(playerid, type, data)` | any event for site modules; `data` is a JSON object in the server's code page |
| `FluteLink_ArgString`, `FluteLink_ArgInt`, `FluteLink_ArgBool`, `FluteLink_ArgCents` | read top-level keys of `args`; `ArgCents` turns `"12.50"` into `1250` without floats |

A repeated delivery of a command that already ran is answered by the filterscript and never reaches the gamemode. Give everything or nothing inside one call: a command that failed halfway gets delivered again. When the gamemode itself carries out a sanction the site sent with a `ref`, report it with `FluteLink_ReportSanction` within 30 seconds, and the event carries that `ref` back so the site does not record it twice.

## Security

On Linux pawn-requests checks the site's TLS certificate against the system CA list (`/etc/ssl/certs/ca-certificates.crt`, `src/impl.cpp` of pawn-requests 0.11.1; cpprestsdk validates certificates by default). On Windows this is not confirmed, and pawn-requests takes `http://` addresses as well. So the filterscript does not rely on TLS:

- The token never leaves the server. A request names the server by its key id (the first 32 hex characters of sha256 of the token's key, one-way) and is signed with HMAC-SHA256 over the request and its fresh nonce. The site signs every answer with the token's key, and the filterscript runs nothing from an answer whose signature is missing or wrong. It treats such an answer as a network failure, keeps its queue and tries again later. A signed error (`401`, `429`) only makes it back off; nothing is dropped.
- A site that refuses the key id answers a plain `401`. The filterscript reports "reset the token" and runs nothing from it: a man in the middle can answer `401` as well.
- `http://` is refused unless `allow_http = 1`. `flute_setup` is refused while an RCON admin is logged in in the game.
- `raw` is off by default. When it is on, the command is split on `;`, line breaks, other control characters and DEL, and the first word of every part is checked against `raw_blacklist`. Control characters in the command become spaces. A kick or ban reason from the site loses its control characters and is cut to 128 characters.
- The game client reports its own death, so the killer and the weapon in `player.death` are the victim's word: a modified client can name anyone.

## Build from source

All tools are Linux x86 binaries; on macOS or Windows run them through `tools/docker.sh` (Docker with `linux/386` images).

- `tools/docker.sh tools/build.sh` compiles into `build/` and fails on any warning; `STDLIB=omp` compiles against the open.mp includes.
- `tools/docker.sh tools/test.sh` runs `tests/pure_test.pwn` (SHA-256, HMAC, the protocol's vectors, code pages, identity, argument parsing) in a headless open.mp server.
- `tools/docker.sh tools/integration.sh` runs the filterscript with a test gamemode against a stub site; `env TLS=1` does the same over HTTPS.
- `tools/docker.sh tools/site-down.sh` points the server at a closed port and expects it to stay up.
- `tools/docker.sh tools/package.sh` builds `dist/FluteSampConnect-<version>.zip`.

## License

GPL-3.0, see [LICENSE](https://github.com/Flute-CMS/flute-samp/blob/main/LICENSE).
