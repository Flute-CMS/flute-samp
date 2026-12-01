// Public functions the gamemode reaches through include/flute_link.inc (CallRemoteFunction). SA-MP crashes on an
// empty string passed that way, so the include sends "\1" for "" and Unmark turns it back.

static stock Unmark(const src[], dest[], maxlen = sizeof dest)
{
	if (src[0] == 1 && src[1] == 0)
	{
		dest[0] = 0;
	}
	else
	{
		format(dest, maxlen, "%s", src);
	}
}

forward FLI_UseLogin();
public FLI_UseLogin()
{
	if (!g_ModLogin)
	{
		g_ModLogin = true;
		print("[Flute] The gamemode reports logins: players reach the site only after FluteLink_PlayerLoggedIn.");
		for (new i = 0; i < MAX_PLAYERS; i++)
		{
			if (g_Reported[i] && !g_LoggedIn[i])
			{
				Player_Unreport(i, "logout");
			}
		}
	}
	return 1;
}

forward FLI_PlayerLoggedIn(playerid);
public FLI_PlayerLoggedIn(playerid)
{
	return Player_LoggedIn(playerid);
}

forward FLI_PlayerLoggedOut(playerid);
public FLI_PlayerLoggedOut(playerid)
{
	Player_LoggedOut(playerid);
	return 1;
}

forward FLI_DeclareAction(const action[]);
public FLI_DeclareAction(const action[])
{
	return Mod_Declare(action);
}

forward FLI_Complete(commandid, status, const reason[]);
public FLI_Complete(commandid, status, const reason[])
{
	new why[64];
	Unmark(reason, why);
	Result_FromMod(status, why);
	if (commandid == g_InModCallId)
	{
		g_EarlyId = commandid;
		g_EarlyStatus = g_ResStatus;
		format(g_EarlyReason, sizeof g_EarlyReason, "%s", g_ResReason);
		return 1;
	}
	if (g_ResStatus == ACK_PENDING)
	{
		return 0;
	}
	return Command_Complete(commandid, g_ResStatus, g_ResReason);
}

forward FLI_ReportSanction(const nick[], const kind[], issued, const reason[], duration, adminid, const source[]);
public FLI_ReportSanction(const nick[], const kind[], issued, const reason[], duration, adminid, const source[])
{
	new ident[IDENT_LEN], why[256], from[33], data[1024], pos = 0, type[16], echo;
	if (!BuildIdentity(g_Realm, nick, ident))
	{
		return 0;
	}
	if (strcmp(kind, "ban") && strcmp(kind, "gag") && strcmp(kind, "mute") && (issued || strcmp(kind, "all")))
	{
		return 0;
	}
	Unmark(reason, why);
	Unmark(source, from);
	if ((echo = Echo_Match(ident, kind, bool:issued)) >= 0)
	{
		if (!g_EchoRef[echo][0])
		{
			return 0;
		}
	}
	format(type, sizeof type, "%s.%s", strcmp(kind, "ban") ? ("comms") : ("ban"), issued ? ("issued") : ("lifted"));
	J_Raw(data, pos, "{");
	if (strcmp(kind, "ban"))
	{
		J_Key(data, pos, "type");
		J_Str(data, pos, kind);
	}
	if (issued)
	{
		J_Key(data, pos, "reason");
		J_Str(data, pos, why);
		J_Key(data, pos, "duration");
		J_Int(data, pos, duration < 0 ? 0 : duration);
	}
	if (adminid != INVALID_PLAYER_ID && adminid >= 0 && adminid < MAX_PLAYERS && IsPlayerConnected(adminid))
	{
		if (g_Reported[adminid])
		{
			J_Key(data, pos, "admin");
			J_Identity(data, pos, g_Ident[adminid]);
		}
		J_Key(data, pos, "admin_name");
		J_Str(data, pos, g_Nick[adminid]);
	}
	J_Key(data, pos, "source");
	J_Str(data, pos, from[0] ? from : ("gamemode"));
	if (echo >= 0)
	{
		J_Key(data, pos, "ref");
		J_Str(data, pos, g_EchoRef[echo]);
		g_EchoUntil[echo] = 0;
	}
	J_Raw(data, pos, "}");
	Event_Queue(type, ident, nick, data);
	Sync_Soon();
	return 1;
}

forward FLI_SendEvent(playerid, const type[], const data[]);
public FLI_SendEvent(playerid, const type[], const data[])
{
	new json[2048], o = 0, Node:check;
	static const hex[] = "0123456789abcdef";
	new len = strlen(type);
	if (len < 1 || len > 64)
	{
		return 0;
	}
	for (new i = 0, c, u; (c = data[i] & 0xFF) != 0 && o < sizeof json - 8; i++)
	{
		if (c < 0x80)
		{
			json[o++] = c;
			continue;
		}
		u = LocalToUnicode(c);
		json[o++] = '\\';
		json[o++] = 'u';
		json[o++] = hex[(u >> 12) & 0xF];
		json[o++] = hex[(u >> 8) & 0xF];
		json[o++] = hex[(u >> 4) & 0xF];
		json[o++] = hex[u & 0xF];
	}
	json[o] = 0;
	if (data[0] == 1 && data[1] == 0)
	{
		json = "{}";
	}
	if (JsonParse(json, check) != 0 || JsonNodeType(check) != JSON_NODE_OBJECT)
	{
		printf("[Flute] FluteLink_SendEvent(\"%s\"): data is not a JSON object.", type);
		return 0;
	}
	new bool:withPlayer = playerid >= 0 && playerid < MAX_PLAYERS && g_Reported[playerid];
	Event_Queue(type, withPlayer ? g_Ident[playerid] : (""), withPlayer ? g_Nick[playerid] : (""), json);
	return 1;
}
