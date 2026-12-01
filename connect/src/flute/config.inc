// scriptfiles/flute_link.ini: key = value lines, '#' starts a comment. Written with defaults on first start;
// flute_setup rewrites only the url and token lines.

static const DEFAULT_INI[][] =
{
	"# FluteSampConnect settings. Change a value, then: reloadfs flute_link",
	"# Site address and the server token from Admin > Servers > server > GameLink (or in the server console: flute_setup <url> <token>).",
	"url =",
	"token =",
	"# Allow an http:// site address. Anyone on the way reads and changes plain http; only for a site on this machine.",
	"allow_http = 0",
	"# Name space of nicknames on the site: servers sharing one account base share one realm. a-z 0-9 _ -, up to 32.",
	"realm = main",
	"# Player messages: en, ru or uk.",
	"language = en",
	"# Code page of the game clients: 1251 (Cyrillic) or 1252 (Western European).",
	"codepage = 1251",
	"# Run console commands sent by the site. The first word of every part (split on ; and line breaks) is checked against raw_blacklist;",
	"# rcon_password, password, rcon, exec, loadfs, unloadfs, reloadfs, loadplugin, gmx, changemode, exit, bind, alias and flute_* are refused always.",
	"allow_raw = 0",
	"raw_blacklist = rcon_password,password,rcon,exit,gmx,changemode,loadfs,unloadfs,reloadfs,loadplugin,exec,flute_setup",
	"report_deaths = 1",
	"# Send player.stats: shots, hits, damage, suicides, teamkills and NPC kills, once a minute and on leaving.",
	"report_stats = 1",
	"# Chat commands without the slash. Leave a value empty to switch the command off.",
	"cmd_link = link",
	"cmd_login = sitelogin",
	"cmd_balance = sitebalance",
	"cmd_menu = site",
	"cmd_settings = sitesettings",
	"# /report: a player reports a player to the site's moderators. Empty switches it off; rename it if the gamemode has its own /report.",
	"cmd_report = report",
	"# Reasons offered, comma-separated: a code the site receives, optionally :Label. Known codes: cheat, abuse, grief, other.",
	"report_reasons = cheat, abuse, grief, other",
	"# One report on the same player per report_same_target_seconds; at most report_max reports per report_window_seconds.",
	"report_same_target_seconds = 300",
	"report_max = 3",
	"report_window_seconds = 600",
	"# Last chat lines of the reported player (from the last 5 minutes) sent with a report: 0-10.",
	"report_chat_lines = 10",
	"# Dialog id of the site menu; change it if the gamemode uses 32700.",
	"dialog_id = 32700",
	"# Chat prefix of the plugin's messages; empty takes the language's default.",
	"chat_prefix =",
	"# platform.software shown on the site; empty reports the server version (set e.g. CRMP on a CR:MP server).",
	"platform_software ="
};

static stock TrimInPlace(s[])
{
	new len = strlen(s), start = 0;
	while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' || s[len - 1] == ' ' || s[len - 1] == '\t'))
	{
		s[--len] = 0;
	}
	while (s[start] == ' ' || s[start] == '\t')
	{
		start++;
	}
	if (start > 0)
	{
		strdel(s, 0, start);
	}
}

// Splits "key = value"; false for comments and blank lines.
static stock bool:SplitIniLine(const line[], key[], value[], keyLen = sizeof key, valueLen = sizeof value)
{
	new eq = strfind(line, "=");
	if (line[0] == '#' || eq < 1)
	{
		return false;
	}
	strmid(key, line, 0, eq, keyLen);
	strmid(value, line, eq + 1, strlen(line), valueLen);
	TrimInPlace(key);
	TrimInPlace(value);
	return key[0] != 0;
}

static stock bool:IniBool(const value[])
{
	return value[0] == '1' || !strcmp(value, "true", true) || !strcmp(value, "on", true) || !strcmp(value, "yes", true);
}

static stock ApplySetting(const key[], const value[])
{
	if (!strcmp(key, "url")) format(g_Url, sizeof g_Url, "%s", value);
	else if (!strcmp(key, "token")) format(g_Token, sizeof g_Token, "%s", value);
	else if (!strcmp(key, "allow_http")) g_AllowHttp = IniBool(value);
	else if (!strcmp(key, "allow_raw")) g_AllowRaw = IniBool(value);
	else if (!strcmp(key, "report_deaths")) g_ReportDeaths = IniBool(value);
	else if (!strcmp(key, "report_stats")) g_ReportStats = IniBool(value);
	else if (!strcmp(key, "raw_blacklist")) NormalizeWordList(value, g_RawBlacklist);
	else if (!strcmp(key, "cmd_link")) format(g_CmdLink, sizeof g_CmdLink, "%s", value);
	else if (!strcmp(key, "cmd_login")) format(g_CmdLogin, sizeof g_CmdLogin, "%s", value);
	else if (!strcmp(key, "cmd_balance")) format(g_CmdBalance, sizeof g_CmdBalance, "%s", value);
	else if (!strcmp(key, "cmd_menu")) format(g_CmdMenu, sizeof g_CmdMenu, "%s", value);
	else if (!strcmp(key, "cmd_settings")) format(g_CmdSettings, sizeof g_CmdSettings, "%s", value);
	else if (!strcmp(key, "cmd_report")) format(g_CmdReport, sizeof g_CmdReport, "%s", value);
	else if (!strcmp(key, "report_same_target_seconds")) g_ReportSameSeconds = max(0, strval(value));
	else if (!strcmp(key, "report_max")) g_ReportMax = max(1, strval(value));
	else if (!strcmp(key, "report_window_seconds")) g_ReportWindow = max(0, strval(value));
	else if (!strcmp(key, "report_chat_lines")) g_ReportChatLines = clamp(strval(value), 0, REPORT_MAX_LINES);
	else if (!strcmp(key, "report_reasons"))
	{
		if (!Report_SetReasons(value))
		{
			print("[Flute] report_reasons has no valid code (a-z 0-9 _ - ., up to 24), keeping the defaults");
			Report_SetReasons(REPORT_DEFAULT_REASONS);
		}
	}
	else if (!strcmp(key, "chat_prefix")) format(g_ChatPrefix, sizeof g_ChatPrefix, "%s", value);
	else if (!strcmp(key, "platform_software")) format(g_Software, sizeof g_Software, "%s", value);
	else if (!strcmp(key, "dialog_id"))
	{
		new id = strval(value);
		if (id > 0 && id < 32768) g_DialogId = id;
		else printf("[Flute] dialog_id must be 1-32767, keeping %d", g_DialogId);
	}
	else if (!strcmp(key, "codepage"))
	{
		g_Codepage = (strval(value) == 1252) ? 1252 : 1251;
	}
	else if (!strcmp(key, "language"))
	{
		g_Lang = !strcmp(value, "ru", true) ? 1 : (!strcmp(value, "uk", true) || !strcmp(value, "ua", true)) ? 2 : 0;
	}
	else if (!strcmp(key, "realm"))
	{
		if (IsValidRealm(value)) format(g_Realm, sizeof g_Realm, "%s", value);
		else printf("[Flute] realm \"%s\" is not a-z 0-9 _ - (1-32 chars), keeping \"%s\"", value, g_Realm);
	}
	else printf("[Flute] unknown setting \"%s\" in " FLUTE_INI, key);
}

stock Config_Load()
{
	if (!fexist(FLUTE_INI))
	{
		new File:out = fopen(FLUTE_INI, io_write);
		if (out)
		{
			for (new i = 0; i < sizeof DEFAULT_INI; i++)
			{
				fwrite(out, DEFAULT_INI[i]);
				fwrite(out, "\r\n");
			}
			fclose(out);
		}
	}
	Report_SetReasons(REPORT_DEFAULT_REASONS);
	format(g_RawBlacklist, sizeof g_RawBlacklist, ",rcon_password,password,rcon,exit,gmx,changemode,loadfs,unloadfs,reloadfs,loadplugin,exec,flute_setup,");
	new File:f = fopen(FLUTE_INI, io_read), line[640], key[32], value[512];
	if (f)
	{
		while (fread(f, line))
		{
			TrimInPlace(line);
			if (SplitIniLine(line, key, value))
			{
				ApplySetting(key, value);
			}
		}
		fclose(f);
	}
	Config_Connect();
}

// Validates url/token and (re)creates the HTTP client. Prints why the link is off.
stock bool:Config_Connect()
{
	g_Configured = false;
	if (!g_Url[0] || !g_Token[0])
	{
		print("[Flute] Not connected to a site yet: flute_setup <site url> <server token> in the server console.");
		return false;
	}
	if (strfind(g_Token, "flute_srv_") != 0)
	{
		print("[Flute] The token must start with flute_srv_ (Admin > Servers > server > GameLink).");
		return false;
	}
	new scheme = SiteUrlScheme(g_Url);
	if (scheme == URL_INVALID)
	{
		print("[Flute] The site address must start with https://");
		return false;
	}
	if (scheme == URL_HTTP && !g_AllowHttp)
	{
		print("[Flute] http:// is refused: use https://, or set allow_http = 1 in " FLUTE_INI " if the site is on this machine.");
		return false;
	}
	scheme = strfind(g_Url, "://");
	new len = strlen(g_Url);
	while (len > 0 && g_Url[len - 1] == '/')
	{
		g_Url[--len] = 0;
	}
	new slash = strfind(g_Url, "/", false, scheme + 3);
	if (slash < 0)
	{
		format(g_Endpoint, sizeof g_Endpoint, "%s", g_Url);
		g_Prefix[0] = 0;
	}
	else
	{
		strmid(g_Endpoint, g_Url, 0, slash, sizeof g_Endpoint);
		strmid(g_Prefix, g_Url, slash, len, sizeof g_Prefix);
	}
	Sha256Hex(g_Token, g_Key);
	KeyIdHex(g_Key, g_KeyId);
	g_Client = RequestsClient(g_Endpoint);
	if (!IsValidRequestsClient(g_Client))
	{
		print("[Flute] pawn-requests refused the site address.");
		return false;
	}
	g_Configured = true;
	return true;
}

// Rewrites the url and token lines of the ini, keeping everything else.
stock Config_SaveLink(const url[], const token[])
{
	new lines[64][640], count = 0, key[32], value[512], bool:hasUrl, bool:hasToken;
	new File:f = fopen(FLUTE_INI, io_read);
	if (f)
	{
		while (count < sizeof lines && fread(f, lines[count]))
		{
			TrimInPlace(lines[count]);
			if (SplitIniLine(lines[count], key, value))
			{
				if (!strcmp(key, "url"))
				{
					format(lines[count], 640, "url = %s", url);
					hasUrl = true;
				}
				else if (!strcmp(key, "token"))
				{
					format(lines[count], 640, "token = %s", token);
					hasToken = true;
				}
			}
			count++;
		}
		fclose(f);
	}
	if (!hasUrl && count < sizeof lines) format(lines[count++], 640, "url = %s", url);
	if (!hasToken && count < sizeof lines) format(lines[count++], 640, "token = %s", token);
	f = fopen(FLUTE_INI, io_write);
	if (!f)
	{
		return false;
	}
	for (new i = 0; i < count; i++)
	{
		fwrite(f, lines[i]);
		fwrite(f, "\r\n");
	}
	fclose(f);
	return true;
}
