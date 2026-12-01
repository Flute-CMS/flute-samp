// Text to players: UTF-8 in, the server's code page out, cut to the 144-character chat line.

#define CHAT_COLOR (0xF5A524FF)

stock SendLocalText(playerid, const local[])
{
	new prefix[64], line[145], pos = 0, len = strlen(local);
	if (g_ChatPrefix[0])
	{
		Utf8ToLocal(g_ChatPrefix, prefix);
	}
	else
	{
		Utf8ToLocal(T(T_PREFIX), prefix);
	}
	new room = 143 - strlen(prefix) - 10;
	while (pos < len)
	{
		new take = len - pos;
		if (take > room)
		{
			take = room;
			for (new k = room; k > room / 2; k--)
			{
				if (local[pos + k] == ' ')
				{
					take = k;
					break;
				}
			}
		}
		new part[145];
		strmid(part, local, pos, pos + take, sizeof part);
		for (new k = 0; part[k] != 0; k++)
		{
			if (part[k] == '\n' || part[k] == '\r' || part[k] == '\t')
			{
				part[k] = ' ';
			}
		}
		format(line, sizeof line, "%s{FFFFFF} %s", prefix, part);
		if (playerid == INVALID_PLAYER_ID)
		{
			SendClientMessageToAll(CHAT_COLOR, line);
		}
		else
		{
			SendClientMessage(playerid, CHAT_COLOR, line);
		}
		pos += take;
		while (local[pos] == ' ')
		{
			pos++;
		}
	}
}

// playerid INVALID_PLAYER_ID = everyone.
stock SendSiteText(playerid, const utf8[])
{
	new local[1024];
	Utf8ToLocal(utf8, local);
	SendLocalText(playerid, local);
}

// A player message from the translations, formatted with up to two UTF-8 strings.
stock SendT(playerid, id, const a[] = "", const b[] = "")
{
	new text[512];
	format(text, sizeof text, T(id), a, b);
	SendSiteText(playerid, text);
}

// The same with arguments already in the server's code page.
stock SendLocalT(playerid, id, const a[] = "", const b[] = "")
{
	new fmt[512], text[768];
	Utf8ToLocal(T(id), fmt);
	format(text, sizeof text, fmt, a, b);
	SendLocalText(playerid, text);
}

stock SendTInt(playerid, id, value)
{
	new text[256];
	format(text, sizeof text, T(id), value);
	SendSiteText(playerid, text);
}

// Text for a dialog: UTF-8 in, code page out, tabs and colour braces kept.
stock DialogText(const utf8[], out[], maxlen = sizeof out)
{
	Utf8ToLocal(utf8, out, maxlen);
}
