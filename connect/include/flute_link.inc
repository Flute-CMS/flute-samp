// FluteSampConnect gamemode API. Include it in the gamemode; the filterscript flute_link.amx must be loaded.
// Every function is a CallRemoteFunction into the filterscript and does nothing when it is not loaded.
//
//   public FluteLink_OnReady()                 the filterscript started or the gamemode loaded: declare here
//   {
//       FluteLink_UseLogin();                  players reach the site only after FluteLink_PlayerLoggedIn
//       FluteLink_DeclareAction("economy.deposit");
//       // after a filterscript reload, report players who are already logged in:
//       // for (...) if (IsLoggedIn(i)) FluteLink_PlayerLoggedIn(i);
//   }
//
//   public FluteLink_OnAction(commandid, playerid, const action[], const nick[], const args[])
//   {
//       // playerid is INVALID_PLAYER_ID when the player is offline; nick is "-" when the action has no player.
//       // args is the action's JSON object in the server's code page; read it with FluteLink_Arg*.
//       // Give everything or nothing: a repeated delivery of the same id is answered by the filterscript.
//       return FLUTE_DONE;
//   }

#if defined _flute_link_included
	#endinput
#endif
#define _flute_link_included

#define FLUTE_UNSUPPORTED (0)
#define FLUTE_DONE (1)
#define FLUTE_PENDING (2)
#define FLUTE_DEFER_OFFLINE (3)
#define FLUTE_DEFER_DEAD (4)
#define FLUTE_DEFER_FULL (5)
#define FLUTE_INVALID (6)
#define FLUTE_FAILED (7)

forward FluteLink_OnReady();
forward FluteLink_OnAction(commandid, playerid, const action[], const nick[], const args[]);

stock FluteLink_UseLogin()
{
	return CallRemoteFunction("FLI_UseLogin", "");
}

// After the player logged in to their gamemode account. Returns 1 when the site will see them.
stock FluteLink_PlayerLoggedIn(playerid)
{
	return CallRemoteFunction("FLI_PlayerLoggedIn", "i", playerid);
}

// Logged out or switched character; call FluteLink_PlayerLoggedIn again for the new nick.
stock FluteLink_PlayerLoggedOut(playerid)
{
	return CallRemoteFunction("FLI_PlayerLoggedOut", "i", playerid);
}

// An action name the site may send to this server: group.add, economy.deposit, ban.apply, samp.<yours>...
stock FluteLink_DeclareAction(const action[])
{
	if (!action[0])
	{
		return 0;
	}
	return CallRemoteFunction("FLI_DeclareAction", "s", action);
}

// The outcome of an action answered FLUTE_PENDING, within 4 minutes. reason for FLUTE_FAILED, e.g.
// "insufficient_funds". May also be called inside FluteLink_OnAction to give a reason right away.
stock FluteLink_Complete(commandid, status, const reason[] = "")
{
	if (reason[0])
	{
		return CallRemoteFunction("FLI_Complete", "iis", commandid, status, reason);
	}
	return CallRemoteFunction("FLI_Complete", "iis", commandid, status, "\1");
}

// A ban or chat/voice block issued or lifted on the server by an admin or the admin system.
// kind: "ban", "gag", "mute" ("all" when lifting everything); duration in seconds, 0 = permanent.
stock FluteLink_ReportSanction(const nick[], const kind[], bool:issued, const reason[] = "", duration = 0, adminid = INVALID_PLAYER_ID, const source[] = "")
{
	new r[256], s[33];
	if (reason[0]) format(r, sizeof r, "%s", reason); else r = "\1";
	if (source[0]) format(s, sizeof s, "%s", source); else s = "\1";
	return CallRemoteFunction("FLI_ReportSanction", "ssisiis", nick, kind, _:issued, r, duration, adminid, s);
}

// Any event for site modules ("round.end", "myserver.quest"); data is a JSON object.
stock FluteLink_SendEvent(playerid, const type[], const data[] = "{}")
{
	if (data[0])
	{
		return CallRemoteFunction("FLI_SendEvent", "iss", playerid, type, data);
	}
	return CallRemoteFunction("FLI_SendEvent", "iss", playerid, type, "\1");
}

static stock _FluteLink_Value(const args[], at, out[], maxlen)
{
	new o = 0, c = args[at];
	if (c == '"')
	{
		for (new i = at + 1; args[i] != 0 && args[i] != '"' && o < maxlen - 1; i++)
		{
			if (args[i] == '\\' && args[i + 1] != 0)
			{
				i++;
				switch (args[i])
				{
					case 'n': out[o++] = '\n';
					case 't': out[o++] = '\t';
					case 'r': out[o++] = '\r';
					case 'u':
					{
						new u = 0;
						for (new k = 1; k <= 4; k++)
						{
							new h = args[i + k];
							u = u * 16 + ((h >= '0' && h <= '9') ? h - '0' : (h >= 'a' && h <= 'f') ? h - 'a' + 10 : (h >= 'A' && h <= 'F') ? h - 'A' + 10 : 0);
						}
						out[o++] = (u < 0x100) ? u : '?';
						i += 4;
					}
					default: out[o++] = args[i];
				}
				continue;
			}
			out[o++] = args[i];
		}
		out[o] = 0;
		return true;
	}
	new depth = 0;
	for (new i = at; args[i] != 0 && o < maxlen - 1; i++)
	{
		c = args[i];
		if (c == '{' || c == '[') depth++;
		else if (c == '}' || c == ']')
		{
			if (depth == 0) break;
			depth--;
		}
		else if (c == ',' && depth == 0) break;
		out[o++] = c;
		if (depth == 0 && (c == '}' || c == ']')) break;
	}
	while (o > 0 && out[o - 1] == ' ')
	{
		o--;
	}
	out[o] = 0;
	if (!strcmp(out, "null") && out[0])
	{
		out[0] = 0;
		return false;
	}
	return o > 0;
}

// The value of a top-level key of args as text (strings unescaped, objects raw). false when absent or null.
stock bool:FluteLink_ArgString(const args[], const key[], out[], maxlen = sizeof out)
{
	new depth = 0, keyLen = strlen(key);
	out[0] = 0;
	for (new i = 0; args[i] != 0; i++)
	{
		new c = args[i];
		if (c == '"')
		{
			new start = i + 1, j = start;
			while (args[j] != 0 && args[j] != '"')
			{
				if (args[j] == '\\' && args[j + 1] != 0)
				{
					j++;
				}
				j++;
			}
			new k = (args[j] != 0) ? j + 1 : j;
			while (args[k] == ' ')
			{
				k++;
			}
			if (depth == 1 && args[k] == ':' && j - start == keyLen && keyLen > 0 && !strcmp(args[start], key, false, keyLen))
			{
				k++;
				while (args[k] == ' ')
				{
					k++;
				}
				return bool:_FluteLink_Value(args, k, out, maxlen);
			}
			if (args[j] == 0)
			{
				break;
			}
			i = j;
		}
		else if (c == '{' || c == '[') depth++;
		else if (c == '}' || c == ']') depth--;
	}
	return false;
}

stock FluteLink_ArgInt(const args[], const key[], fallback = 0)
{
	new value[24];
	return FluteLink_ArgString(args, key, value) ? strval(value) : fallback;
}

stock bool:FluteLink_ArgBool(const args[], const key[])
{
	new value[8];
	return FluteLink_ArgString(args, key, value) && !strcmp(value, "true");
}

// A money amount ("12.5", 12.50, "7") in hundredths, without floating point: 1250. fallback when unreadable.
stock FluteLink_ArgCents(const args[], const key[], fallback = -1)
{
	new value[24], i = 0, whole = 0, cents = 0, digits = 0, bool:negative;
	if (!FluteLink_ArgString(args, key, value))
	{
		return fallback;
	}
	if (value[0] == '-')
	{
		negative = true;
		i++;
	}
	for (; value[i] >= '0' && value[i] <= '9'; i++, digits++)
	{
		whole = whole * 10 + value[i] - '0';
	}
	if (value[i] == '.')
	{
		new places = 0;
		for (i++; value[i] >= '0' && value[i] <= '9'; i++)
		{
			if (places < 2)
			{
				cents = cents * 10 + value[i] - '0';
				places++;
			}
			else if (value[i] != '0')
			{
				return fallback;
			}
		}
		if (places == 1)
		{
			cents *= 10;
		}
	}
	if (!digits || value[i] != 0)
	{
		return fallback;
	}
	return negative ? -(whole * 100 + cents) : whole * 100 + cents;
}
