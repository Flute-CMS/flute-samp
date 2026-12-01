// Server console / RCON: flute_setup <url> <token>, flute_status. The token is never printed back.

// OnRconCommand does not say who sent a command, and an in-game "/rcon" always comes from a logged-in RCON admin:
// refusing while one is in the game keeps setup to the console and remote RCON.
static stock bool:Rcon_AdminInGame()
{
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		if (IsPlayerConnected(i) && IsPlayerAdmin(i))
		{
			return true;
		}
	}
	return false;
}

stock bool:Rcon_Handle(const cmd[])
{
	if (!strcmp(cmd, "flute_status", true))
	{
		Rcon_Status();
		return true;
	}
	if (strcmp(cmd, "flute_setup", true, 11) || (cmd[11] != ' ' && cmd[11] != 0))
	{
		return false;
	}
	if (Rcon_AdminInGame())
	{
		print("[Flute] flute_setup refused: an RCON admin is logged in in the game, and the command may come from there. Run it in the server console with no RCON admin in the game, or edit " FLUTE_INI " and reloadfs flute_link.");
		return true;
	}
	new url[256], token[96], i = 11, o = 0;
	while (cmd[i] == ' ')
	{
		i++;
	}
	while (cmd[i] != 0 && cmd[i] != ' ' && o < sizeof url - 1)
	{
		url[o++] = cmd[i++];
	}
	url[o] = 0;
	while (cmd[i] == ' ')
	{
		i++;
	}
	o = 0;
	while (cmd[i] != 0 && cmd[i] != ' ' && o < sizeof token - 1)
	{
		token[o++] = cmd[i++];
	}
	token[o] = 0;
	if (!url[0] || !token[0])
	{
		print("[Flute] Usage: flute_setup <site url> <server token>");
		return true;
	}
	format(g_Url, sizeof g_Url, "%s", url);
	format(g_Token, sizeof g_Token, "%s", token);
	g_Connected = false;
	if (!Config_Connect())
	{
		return true;
	}
	if (!Config_SaveLink(g_Url, g_Token))
	{
		print("[Flute] Could not write scriptfiles/" FLUTE_INI "; the link works until the server restarts.");
	}
	print("[Flute] Saved. Connecting...");
	Sync_Schedule(1);
	return true;
}

static stock Rcon_Status()
{
	new tokenHead[20], software[64];
	strmid(tokenHead, g_Token, 0, 16, sizeof tokenHead);
	Platform_Software(software);
	printf("[Flute] " FLUTE_PLUGIN " on %s", software);
	if (!g_Configured)
	{
		print("[Flute] Site: not configured (flute_setup <url> <token>).");
		return;
	}
	printf("[Flute] Site: %s, token %s..., server #%d", g_Url, tokenHead, g_ServerId);
	if (g_LastSyncAt)
	{
		printf("[Flute] Last sync: %d s ago", gettime() - g_LastSyncAt);
	}
	else
	{
		print("[Flute] Last sync: never");
	}
	if (g_LastError[0])
	{
		printf("[Flute] Last error: %s", g_LastError);
	}
	printf("[Flute] Realm: %s, logins from the gamemode: %s, menu: %s", g_Realm, g_ModLogin ? ("yes") : ("no"), g_MenuEnabled ? ("on") : ("off"));
	printf("[Flute] Waiting to send: %d acks, %d events; %d actions pending in the gamemode", State_CountAcks(), State_CountEvents(), Commands_Running());
	new list[640];
	for (new i = 0; i < g_ModActionCount; i++)
	{
		if (i)
		{
			strcat(list, ", ");
		}
		strcat(list, g_ModActions[i]);
	}
	printf("[Flute] Actions from the gamemode: %s", list[0] ? list : ("none"));
}
