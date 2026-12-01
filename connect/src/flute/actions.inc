// Actions (protocol 5). A name the gamemode declared goes to its FluteLink_OnAction; the rest run here or are
// answered unsupported_action. Every handler ends in Result().

#define ECHO_SLOTS (16)

new g_EchoIdent[ECHO_SLOTS][IDENT_LEN], g_EchoKind[ECHO_SLOTS][8], bool:g_EchoIssued[ECHO_SLOTS];
new g_EchoRef[ECHO_SLOTS][72], g_EchoUntil[ECHO_SLOTS];
// A FluteLink_Complete made inside FluteLink_OnAction for the same id wins over the return value.
new g_InModCallId, g_EarlyId, g_EarlyStatus, g_EarlyReason[64];

stock bool:IsNativeAction(const action[])
{
	static const names[][] =
	{
		"player.kick", "message.player", "message.broadcast", "message.title", "notify.player", "menu.refresh",
		"ban.apply", "ban.lift", "comms.gag", "comms.unblock"
	};
	for (new i = 0; i < sizeof names; i++)
	{
		if (!strcmp(action, names[i]))
		{
			return true;
		}
	}
	return false;
}

stock bool:Mod_Declares(const action[])
{
	for (new i = 0; i < g_ModActionCount; i++)
	{
		if (!strcmp(g_ModActions[i], action) && action[0])
		{
			return true;
		}
	}
	return false;
}

stock Mod_Declare(const action[])
{
	if (!action[0] || strlen(action) >= 48 || Mod_Declares(action) || g_ModActionCount >= MAX_MOD_ACTIONS)
	{
		return 0;
	}
	format(g_ModActions[g_ModActionCount++], 48, "%s", action);
	return 1;
}

// String argument in the server's code page; "" when missing or not a string.
static stock ArgStr(args, const key[], out[], maxlen = sizeof out)
{
	new utf8[1024];
	out[0] = 0;
	if (JsonGetString(Node:args, key, utf8) == 0)
	{
		Utf8ToLocal(utf8, out, maxlen);
	}
}

static stock ArgInt(args, const key[], fallback = 0)
{
	new value, Float:f, text[24];
	if (JsonGetInt(Node:args, key, value) == 0)
	{
		return value;
	}
	if (JsonGetFloat(Node:args, key, f) == 0)
	{
		return floatround(f, floatround_floor);
	}
	if (JsonGetString(Node:args, key, text) == 0 && text[0])
	{
		return strval(text);
	}
	return fallback;
}

static stock StripTilde(s[])
{
	for (new i = 0; s[i] != 0; i++)
	{
		if (s[i] == '~')
		{
			s[i] = '-';
		}
	}
}

stock Action_Raw(const utf8[])
{
	if (!g_AllowRaw)
	{
		Result(ACK_FAILED, "unsupported_action");
		return;
	}
	new command[512];
	Utf8ToLocal(utf8, command);
	if (!IsRawCommandAllowed(command, g_RawBlacklist))
	{
		CleanSiteText(command, 64);
		printf("[Flute] Console command \"%s\" refused by raw_blacklist.", command);
		Result(ACK_FAILED, "invalid_args");
		return;
	}
	CleanSiteText(command, sizeof command);
	SendRconCommand(command);
	Result(ACK_DONE);
}

stock Echo_Remember(const ident[], const kind[], bool:issued, const ref[])
{
	new slot = 0;
	for (new i = 0; i < ECHO_SLOTS; i++)
	{
		if (g_EchoUntil[i] < g_EchoUntil[slot])
		{
			slot = i;
		}
	}
	format(g_EchoIdent[slot], IDENT_LEN, "%s", ident);
	format(g_EchoKind[slot], 8, "%s", kind);
	g_EchoIssued[slot] = issued;
	format(g_EchoRef[slot], 72, "%s", ref);
	g_EchoUntil[slot] = gettime() + 30;
}

// -1: not an echo; otherwise the slot whose ref (possibly empty) the event takes.
stock Echo_Match(const ident[], const kind[], bool:issued)
{
	for (new i = 0; i < ECHO_SLOTS; i++)
	{
		if (g_EchoUntil[i] >= gettime() && g_EchoIssued[i] == issued && !strcmp(g_EchoIdent[i], ident) && ident[0]
			&& (!strcmp(g_EchoKind[i], kind) || (!issued && !strcmp(g_EchoKind[i], "all"))))
		{
			return i;
		}
	}
	return -1;
}

static stock Action_RememberEcho(args, const action[], const ident[])
{
	new ref[72], type[8];
	ArgStr(args, "ref", ref);
	if (!strcmp(action, "ban.apply")) Echo_Remember(ident, "ban", true, ref);
	else if (!strcmp(action, "ban.lift")) Echo_Remember(ident, "ban", false, ref);
	else if (!strcmp(action, "comms.gag")) Echo_Remember(ident, "gag", true, ref);
	else if (!strcmp(action, "comms.mute")) Echo_Remember(ident, "mute", true, ref);
	else if (!strcmp(action, "comms.unblock"))
	{
		ArgStr(args, "type", type);
		Echo_Remember(ident, type[0] ? type : ("all"), false, ref);
	}
}

static stock Mod_Call(command, id, const action[], playerid, const ident[], const name[])
{
	new Node:args, json[1024], local[1024], nick[MAX_PLAYER_NAME + 1];
	if (JsonChild(command, "args", args) == 0)
	{
		JsonStringify(args, json);
	}
	Utf8ToLocal(json, local);
	if (!local[0])
	{
		local = "{}";
	}
	if (name[0])
	{
		format(nick, sizeof nick, "%s", name);
	}
	else if (ident[0])
	{
		format(nick, sizeof nick, "%s", ident[strfind(ident, ":") + 1]);
	}
	else
	{
		nick = "-";
	}
	Action_RememberEcho(_:args, action, ident);
	g_EarlyId = 0;
	g_InModCallId = id;
	new r = CallRemoteFunction("FluteLink_OnAction", "iisss", id, playerid, action, nick, local);
	g_InModCallId = 0;
	if (g_EarlyId == id)
	{
		g_EarlyId = 0;
		Result(g_EarlyStatus, g_EarlyReason, g_EarlyStatus == ACK_DEFERRED ? 60 : 0);
		return;
	}
	Result_FromMod(r, "");
}

stock Result_FromMod(code, const reason[])
{
	switch (code)
	{
		case FLUTE_DONE: Result(ACK_DONE);
		case FLUTE_PENDING: Result(ACK_PENDING);
		case FLUTE_DEFER_OFFLINE: Result(ACK_DEFERRED, "player_offline", 60);
		case FLUTE_DEFER_DEAD: Result(ACK_DEFERRED, "player_dead", 30);
		case FLUTE_DEFER_FULL: Result(ACK_DEFERRED, "inventory_full", 60);
		case FLUTE_INVALID: Result(ACK_FAILED, "invalid_args");
		case FLUTE_FAILED: Result(ACK_FAILED, reason[0] ? reason : ("failed"));
		default: Result(ACK_FAILED, "unsupported_action");
	}
}

stock Action_Run(command, id, const action[], playerid, const ident[], const name[])
{
	if (Mod_Declares(action))
	{
		Mod_Call(command, id, action, playerid, ident, name);
		return;
	}
	new Node:argsNode, args, text[1024], title[256];
	JsonChild(command, "args", argsNode);
	args = _:argsNode;

	if (!strcmp(action, "player.kick"))
	{
		if (playerid != INVALID_PLAYER_ID)
		{
			ArgStr(args, "reason", text);
			CleanSiteText(text, 128);
			Player_Kick(playerid, text);
		}
		Result(ACK_DONE);
	}
	else if (!strcmp(action, "message.broadcast"))
	{
		ArgStr(args, "text", text);
		SendLocalText(INVALID_PLAYER_ID, text);
		Result(ACK_DONE);
	}
	else if (!strcmp(action, "menu.refresh"))
	{
		if (playerid != INVALID_PLAYER_ID)
		{
			Menu_Forget(playerid);
		}
		else
		{
			Menu_DropAll();
		}
		Result(ACK_DONE);
	}
	else if (!strcmp(action, "message.player") || !strcmp(action, "message.title") || !strcmp(action, "notify.player"))
	{
		if (playerid == INVALID_PLAYER_ID)
		{
			Result(ACK_DEFERRED, "player_offline", 60);
			return;
		}
		if (!strcmp(action, "message.player"))
		{
			ArgStr(args, "text", text);
			SendLocalText(playerid, text);
		}
		else
		{
			new sub[256], screen[512], stay = ArgInt(args, "stay", 5);
			ArgStr(args, "title", title);
			ArgStr(args, strcmp(action, "notify.player") ? ("subtitle") : ("text"), sub);
			StripTilde(title);
			StripTilde(sub);
			if (!strcmp(action, "notify.player"))
			{
				format(screen, sizeof screen, "%s: %s", title, sub);
				SendLocalText(playerid, screen);
				format(screen, sizeof screen, "%s", title);
			}
			else
			{
				format(screen, sizeof screen, sub[0] ? ("%s~n~%s") : ("%s"), title, sub);
			}
			if (stay < 1 || stay > 30)
			{
				stay = 5;
			}
			GameTextForPlayer(playerid, screen, stay * 1000, 3);
		}
		Result(ACK_DONE);
	}
	else if (!strcmp(action, "ban.apply") || !strcmp(action, "comms.gag"))
	{
		new bool:ban = !strcmp(action, "ban.apply"), duration = ArgInt(args, "duration");
		if (!ident[0])
		{
			Result(ACK_FAILED, "invalid_args");
			return;
		}
		ArgStr(args, "reason", text);
		CleanSiteText(text, 128);
		State_SetSanction(ident, ban ? ("ban") : ("gag"), duration > 0 ? gettime() + duration : 0, text);
		if (playerid != INVALID_PLAYER_ID)
		{
			if (ban)
			{
				Player_Unreport(playerid, "kick");
				Player_EnforceBanNow(playerid);
			}
			else
			{
				if (!text[0])
				{
					Utf8ToLocal(T(T_NO_REASON), text);
				}
				SendLocalT(playerid, T_GAGGED, text);
			}
		}
		Result(ACK_DONE);
	}
	else if (!strcmp(action, "ban.lift"))
	{
		if (!ident[0])
		{
			Result(ACK_FAILED, "invalid_args");
			return;
		}
		State_ClearSanction(ident, "ban");
		Result(ACK_DONE);
	}
	else if (!strcmp(action, "comms.unblock"))
	{
		new type[8];
		if (!ident[0])
		{
			Result(ACK_FAILED, "invalid_args");
			return;
		}
		ArgStr(args, "type", type);
		if (strcmp(type, "mute") || !type[0])
		{
			State_ClearSanction(ident, "gag");
			if (playerid != INVALID_PLAYER_ID)
			{
				SendT(playerid, T_GAG_LIFTED);
			}
		}
		Result(ACK_DONE);
	}
	else
	{
		Result(ACK_FAILED, "unsupported_action");
	}
}
