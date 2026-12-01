// Who the site sees. Without a gamemode login integration a player is reported on connect; once the gamemode
// calls FluteLink_UseLogin, only after FluteLink_PlayerLoggedIn (protocol 2.1, offline_protected).

new g_Serial[MAX_PLAYERS], bool:g_PlayersDirty = true;

stock Player_Name(playerid, nick[], maxlen = sizeof nick)
{
	GetPlayerName(playerid, nick, maxlen);
}

static stock Player_KickLater(playerid)
{
	SetTimerEx("FL_Kick", 500, false, "ii", playerid, g_Serial[playerid]);
}

forward FL_Kick(playerid, serial);
public FL_Kick(playerid, serial)
{
	if (IsPlayerConnected(playerid) && g_Serial[playerid] == serial)
	{
		Kick(playerid);
	}
}

stock Player_Kick(playerid, const reasonLocal[])
{
	new reason[128];
	if (reasonLocal[0])
	{
		format(reason, sizeof reason, "%s", reasonLocal);
	}
	else
	{
		Utf8ToLocal(T(T_NO_REASON), reason);
	}
	SendLocalT(playerid, T_KICKED, reason);
	Player_KickLater(playerid);
}

// A banned player is told why and kicked; true when that happened.
stock bool:Player_EnforceBanNow(playerid)
{
	new until, reason[256], when[24];
	if (!State_GetSanction(g_Ident[playerid], "ban", until, reason))
	{
		return false;
	}
	if (!reason[0])
	{
		Utf8ToLocal(T(T_NO_REASON), reason);
	}
	if (until)
	{
		FormatUtc(until, when);
		SendLocalT(playerid, T_BANNED, when, reason);
	}
	else
	{
		SendLocalT(playerid, T_BANNED_PERM, reason);
	}
	Player_KickLater(playerid);
	return true;
}

stock Player_Report(playerid)
{
	if (g_Reported[playerid] || !g_Ident[playerid][0] || Player_EnforceBanNow(playerid))
	{
		return;
	}
	g_Reported[playerid] = true;
	g_JoinedAt[playerid] = gettime();
	g_Kills[playerid] = 0;
	g_Deaths[playerid] = 0;
	Stats_Reset(playerid);
	g_PlayersDirty = true;
	Event_Queue("player.join", g_Ident[playerid], g_Nick[playerid], "{}");
	Sync_Soon();
}

stock Player_Unreport(playerid, const reason[])
{
	if (!g_Reported[playerid])
	{
		return;
	}
	new data[96];
	Stats_Cut(playerid);
	format(data, sizeof data, "{\"seconds\":%d,\"reason\":\"%s\"}", gettime() - g_JoinedAt[playerid], reason);
	Event_Queue("player.quit", g_Ident[playerid], g_Nick[playerid], data);
	g_Reported[playerid] = false;
	g_PlayersDirty = true;
	Menu_Forget(playerid);
}

// Re-reads the nick: a gamemode may rename a player (character choice) without any callback.
stock bool:Player_Refresh(playerid)
{
	new nick[MAX_PLAYER_NAME + 1], ident[IDENT_LEN];
	Player_Name(playerid, nick);
	if (!strcmp(nick, g_Nick[playerid]) && nick[0] == g_Nick[playerid][0])
	{
		return g_Ident[playerid][0] != 0;
	}
	new bool:valid = BuildIdentity(g_Realm, nick, ident);
	if (g_Reported[playerid] && strcmp(ident, g_Ident[playerid]))
	{
		Player_Unreport(playerid, "rename");
	}
	format(g_Nick[playerid], MAX_PLAYER_NAME + 1, "%s", nick);
	format(g_Ident[playerid], IDENT_LEN, "%s", ident);
	if (!valid)
	{
		printf("[Flute] Nick \"%s\" is outside the SA-MP alphabet, the site will not see this player.", nick);
	}
	return valid;
}

stock bool:Player_ShouldReport(playerid)
{
	return g_ModLogin ? g_LoggedIn[playerid] : !IsPlayerNPC(playerid);
}

stock Player_OnConnect(playerid)
{
	g_Serial[playerid]++;
	g_Reported[playerid] = false;
	g_LoggedIn[playerid] = false;
	g_Nick[playerid][0] = 0;
	g_Ident[playerid][0] = 0;
	g_HitBy[playerid] = INVALID_PLAYER_ID;
	g_LastCall[playerid] = 0;
	if (Player_Refresh(playerid) && Player_ShouldReport(playerid))
	{
		Player_Report(playerid);
	}
}

stock Player_OnDisconnect(playerid, reason)
{
	Player_Unreport(playerid, reason == 0 ? ("timeout") : reason == 2 ? ("kick") : ("quit"));
	Http_ForgetPlayer(playerid);
	Menu_Forget(playerid);
	Report_ForgetChat(playerid);
	g_LoggedIn[playerid] = false;
	g_Ident[playerid][0] = 0;
	g_Nick[playerid][0] = 0;
	g_Serial[playerid]++;
}

stock Player_LoggedIn(playerid)
{
	if (!IsPlayerConnected(playerid))
	{
		return 0;
	}
	g_LoggedIn[playerid] = true;
	if (Player_Refresh(playerid))
	{
		Player_Report(playerid);
	}
	return g_Reported[playerid];
}

stock Player_LoggedOut(playerid)
{
	if (IsPlayerConnected(playerid))
	{
		g_LoggedIn[playerid] = false;
		Player_Unreport(playerid, "logout");
	}
}

// The online player a command is for: identity value in the server's code page.
stock Player_ByIdent(const ident[])
{
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		if (g_Reported[i] && !strcmp(g_Ident[i], ident) && ident[0])
		{
			return i;
		}
	}
	return INVALID_PLAYER_ID;
}

// Chat from a player under the plugin's own block: false = swallow the message.
stock bool:Player_MayChat(playerid)
{
	if (!g_Ident[playerid][0])
	{
		return true;
	}
	new until, reason[256];
	if (!State_GetSanction(g_Ident[playerid], "gag", until, reason))
	{
		return true;
	}
	if (until)
	{
		SendTInt(playerid, T_GAG_LEFT, (until - gettime() + 59) / 60);
	}
	else
	{
		if (!reason[0])
		{
			Utf8ToLocal(T(T_NO_REASON), reason);
		}
		SendLocalT(playerid, T_GAGGED, reason);
	}
	return false;
}
