// The game client shows a one-byte Windows code page (cp1251 for Cyrillic, cp1252 for Western Europe); the site
// speaks UTF-8. Text kept in the script is always in the server's code page, JSON sent to the site is pure ASCII
// (\uXXXX escapes) so the site never meets a byte it cannot decode.

static const CP1251[128] =
{
	0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021,
	0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
	0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
	0, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
	0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7,
	0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
	0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7,
	0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457,
	0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417,
	0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F,
	0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427,
	0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F,
	0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437,
	0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F,
	0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447,
	0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F
};

static const CP1252[128] =
{
	0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
	0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
	0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
	0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178,
	0x00A0, 0x00A1, 0x00A2, 0x00A3, 0x00A4, 0x00A5, 0x00A6, 0x00A7,
	0x00A8, 0x00A9, 0x00AA, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00AF,
	0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
	0x00B8, 0x00B9, 0x00BA, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00BF,
	0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7,
	0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
	0x00D0, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7,
	0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x00DE, 0x00DF,
	0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7,
	0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
	0x00F0, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F7,
	0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x00FF
};

new g_Codepage = 1251;
new bool:g_JsonOverflow;

stock LocalToUnicode(c)
{
	c &= 0xFF;
	if (c < 0x80)
	{
		return c;
	}
	new u = (g_Codepage == 1252) ? CP1252[c - 0x80] : CP1251[c - 0x80];
	return u ? u : 0xFFFD;
}

stock UnicodeToLocal(u)
{
	if (u < 0x80)
	{
		return u;
	}
	for (new i = 0; i < 128; i++)
	{
		if (((g_Codepage == 1252) ? CP1252[i] : CP1251[i]) == u)
		{
			return 0x80 + i;
		}
	}
	return '?';
}

// The same characters PHP's mb_strtolower changes within what cp1251 and cp1252 can hold.
stock UnicodeLower(u)
{
	if ((u >= 'A' && u <= 'Z') || (u >= 0xC0 && u <= 0xDE && u != 0xD7) || (u >= 0x410 && u <= 0x42F))
	{
		return u + 0x20;
	}
	if (u >= 0x400 && u <= 0x40F)
	{
		return u + 0x50;
	}
	switch (u)
	{
		case 0x490, 0x152, 0x160, 0x17D: return u + 1;
		case 0x178: return 0xFF;
	}
	return u;
}

stock bool:IsUnicodeLetter(u)
{
	return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= 0xC0 && u <= 0x24F && u != 0xD7 && u != 0xF7)
		|| (u >= 0x400 && u <= 0x4FF);
}

// UTF-8 from the site to the server's code page. Emoji and other characters outside the BMP are dropped,
// characters the code page lacks become '?'. Returns the length written.
stock Utf8ToLocal(const src[], dest[], maxlen = sizeof dest)
{
	new o = 0, i = 0, b, u, extra;
	while ((b = src[i] & 0xFF) != 0 && o < maxlen - 1)
	{
		i++;
		if (b < 0x80)
		{
			dest[o++] = b;
			continue;
		}
		if (b >= 0xF0)
		{
			u = b & 0x07; extra = 3;
		}
		else if (b >= 0xE0)
		{
			u = b & 0x0F; extra = 2;
		}
		else if (b >= 0xC0)
		{
			u = b & 0x1F; extra = 1;
		}
		else
		{
			dest[o++] = '?';
			continue;
		}
		for (; extra > 0 && (src[i] & 0xC0) == 0x80; extra--)
		{
			u = (u << 6) | (src[i++] & 0x3F);
		}
		if (extra > 0)
		{
			dest[o++] = '?';
			continue;
		}
		if (u > 0xFFFF || u == 0xFE0F || u == 0x200D)
		{
			continue;
		}
		if (u == 0x20BD)
		{
			static const rub[] = "RUB";
			for (new k = 0; k < 3 && o < maxlen - 1; k++)
			{
				dest[o++] = rub[k];
			}
			continue;
		}
		dest[o++] = UnicodeToLocal(u == 0x2212 ? '-' : u);
	}
	dest[o] = 0;
	return o;
}

// Server text as the body of a JSON string. Returns the new position; sets g_JsonOverflow when it did not fit.
stock JsonEscapeLocal(const src[], dest[], pos, maxlen)
{
	static const hex[] = "0123456789abcdef";
	for (new i = 0, c, u; (c = src[i] & 0xFF) != 0; i++)
	{
		if (pos + 7 >= maxlen)
		{
			g_JsonOverflow = true;
			break;
		}
		u = LocalToUnicode(c);
		if (u == '"' || u == '\\')
		{
			dest[pos++] = '\\';
			dest[pos++] = u;
		}
		else if (u >= 0x20 && u < 0x7F)
		{
			dest[pos++] = u;
		}
		else
		{
			dest[pos++] = '\\';
			dest[pos++] = 'u';
			dest[pos++] = hex[(u >> 12) & 0xF];
			dest[pos++] = hex[(u >> 8) & 0xF];
			dest[pos++] = hex[(u >> 4) & 0xF];
			dest[pos++] = hex[u & 0xF];
		}
	}
	dest[pos] = 0;
	return pos;
}

stock J_Raw(buf[], &pos, const s[], maxlen = sizeof buf)
{
	for (new i = 0; s[i] != 0; i++)
	{
		if (pos >= maxlen - 1)
		{
			g_JsonOverflow = true;
			break;
		}
		buf[pos++] = s[i];
	}
	buf[pos] = 0;
}

stock J_Str(buf[], &pos, const local[], maxlen = sizeof buf)
{
	J_Raw(buf, pos, "\"", maxlen);
	pos = JsonEscapeLocal(local, buf, pos, maxlen);
	J_Raw(buf, pos, "\"", maxlen);
}

stock J_Int(buf[], &pos, value, maxlen = sizeof buf)
{
	new s[12];
	valstr(s, value);
	J_Raw(buf, pos, s, maxlen);
}

stock J_Bool(buf[], &pos, bool:value, maxlen = sizeof buf)
{
	J_Raw(buf, pos, value ? ("true") : ("false"), maxlen);
}

// "key": with a leading comma unless the object or array was just opened.
stock J_Key(buf[], &pos, const key[], maxlen = sizeof buf)
{
	if (pos > 0 && buf[pos - 1] != '{' && buf[pos - 1] != '[')
	{
		J_Raw(buf, pos, ",", maxlen);
	}
	J_Raw(buf, pos, "\"", maxlen);
	J_Raw(buf, pos, key, maxlen);
	J_Raw(buf, pos, "\":", maxlen);
}

stock J_Identity(buf[], &pos, const ident[], maxlen = sizeof buf)
{
	J_Raw(buf, pos, "{\"type\":\"samp\",\"value\":", maxlen);
	J_Str(buf, pos, ident, maxlen);
	J_Raw(buf, pos, "}", maxlen);
}

// Percent-encodes server text as UTF-8 for a URL. keepColon leaves ':' as is (identity paths); query values
// pass false.
stock UrlEncodeLocal(const src[], dest[], bool:keepColon, maxlen = sizeof dest)
{
	static const hex[] = "0123456789ABCDEF";
	new o = 0, bytes[3], n;
	for (new i = 0, c, u; (c = src[i] & 0xFF) != 0 && o < maxlen - 10; i++)
	{
		u = LocalToUnicode(c);
		if ((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '-' || u == '.' || u == '_' || u == '~' || (keepColon && u == ':'))
		{
			dest[o++] = u;
			continue;
		}
		if (u < 0x80)
		{
			bytes[0] = u; n = 1;
		}
		else if (u < 0x800)
		{
			bytes[0] = 0xC0 | (u >> 6); bytes[1] = 0x80 | (u & 0x3F); n = 2;
		}
		else
		{
			bytes[0] = 0xE0 | (u >> 12); bytes[1] = 0x80 | ((u >> 6) & 0x3F); bytes[2] = 0x80 | (u & 0x3F); n = 3;
		}
		for (new k = 0; k < n; k++)
		{
			dest[o++] = '%';
			dest[o++] = hex[bytes[k] >> 4];
			dest[o++] = hex[bytes[k] & 0xF];
		}
	}
	dest[o] = 0;
	return o;
}

// JsonGetObject frees its source node when that node is garbage-collected (pawn-requests JSON::Get), so every
// child is taken with collection paused on the parent.
stock JsonChild(node, const key[], &Node:out)
{
	JsonToggleGC(Node:node, false);
	new r = JsonGetObject(Node:node, key, out);
	JsonToggleGC(Node:node, true);
	return r;
}

// The SA-MP name alphabet (open.mp player_pool.hpp) plus letters a gamemode may allow with AllowNickNameCharacter.
stock bool:IsReportableNick(const nick[])
{
	new len = strlen(nick);
	if (len < 3 || len > 24)
	{
		return false;
	}
	for (new i = 0, c; i < len; i++)
	{
		c = nick[i] & 0xFF;
		if (c >= 0x80)
		{
			if (!IsUnicodeLetter(LocalToUnicode(c)))
			{
				return false;
			}
		}
		else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '[' || c == ']' || c == '_' || c == '$' || c == '=' || c == '(' || c == ')' || c == '@' || c == '.'))
		{
			return false;
		}
	}
	return true;
}

// "<realm>:<lower-case nick>" in the server's code page; false when the nick cannot be an identity.
stock bool:BuildIdentity(const realm[], const nick[], out[], maxlen = sizeof out)
{
	if (!IsReportableNick(nick))
	{
		out[0] = 0;
		return false;
	}
	format(out, maxlen, "%s:", realm);
	new o = strlen(out);
	for (new i = 0; nick[i] != 0 && o < maxlen - 1; i++)
	{
		out[o++] = UnicodeToLocal(UnicodeLower(LocalToUnicode(nick[i])));
	}
	out[o] = 0;
	return true;
}

stock bool:IsValidRealm(const realm[])
{
	new len = strlen(realm);
	if (len < 1 || len > 32)
	{
		return false;
	}
	for (new i = 0, c; i < len; i++)
	{
		c = realm[i];
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
		{
			return false;
		}
	}
	return true;
}

#define URL_INVALID (0)
#define URL_HTTP (1)
#define URL_HTTPS (2)

stock SiteUrlScheme(const url[])
{
	if (!strcmp(url, "https://", true, 8) && url[8] != 0 && url[8] != '/')
	{
		return URL_HTTPS;
	}
	if (!strcmp(url, "http://", true, 7) && url[7] != 0 && url[7] != '/')
	{
		return URL_HTTP;
	}
	return URL_INVALID;
}

// The console may split a line on ';' or a line break, so every part's first word is checked. blacklist: ",a,b,"
// in lower case. A first word with anything but a-z 0-9 _ (quotes, slashes, non-ASCII) is refused: the console's
// reading of it is not known.
// Refused whatever raw_blacklist says: console access, script and plugin loading, restarts.
static const RAW_ALWAYS_REFUSED[] = ",rcon_password,password,rcon,exec,loadfs,unloadfs,reloadfs,loadplugin,gmx,changemode,exit,bind,alias,";

static stock bool:IsRawBreak(c)
{
	return c == ';' || c == 0x7F || (c >= 0 && c < 0x20 && c != '\t');
}

stock bool:IsRawCommandAllowed(const command[], const blacklist[])
{
	new word[48], needle[52], bool:any, i = 0;
	do
	{
		while (command[i] == ' ' || command[i] == '\t')
		{
			i++;
		}
		new w = 0;
		for (; command[i] != 0 && command[i] != ' ' && command[i] != '\t' && !IsRawBreak(command[i]); i++)
		{
			new c = tolower(command[i]);
			if (w >= sizeof word - 1 || !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
			{
				return false;
			}
			word[w++] = c;
		}
		word[w] = 0;
		if (w)
		{
			format(needle, sizeof needle, ",%s,", word);
			if (strfind(blacklist, needle) >= 0 || strfind(RAW_ALWAYS_REFUSED, needle) >= 0 || !strcmp(word, "flute_", false, 6))
			{
				return false;
			}
			any = true;
		}
		while (command[i] != 0 && !IsRawBreak(command[i]))
		{
			i++;
		}
	}
	while (command[i++] != 0);
	return any;
}

// Site text kept in a file or shown in chat: control characters (line breaks above all) become spaces, cut to len.
stock CleanSiteText(s[], len)
{
	for (new i = 0; s[i] != 0; i++)
	{
		if (i >= len)
		{
			s[i] = 0;
			break;
		}
		if ((s[i] >= 0 && s[i] < 0x20) || s[i] == 0x7F)
		{
			s[i] = ' ';
		}
	}
}

// ",a,b," from "a, B ,b": lower case, no blanks, so an edited list cannot miss a command by a space.
stock NormalizeWordList(const list[], out[], maxlen = sizeof out)
{
	new o = 0;
	out[o++] = ',';
	for (new i = 0; list[i] != 0 && o < maxlen - 2; i++)
	{
		if (list[i] != ' ' && list[i] != '\t')
		{
			out[o++] = tolower(list[i]);
		}
	}
	out[o++] = ',';
	out[o] = 0;
}
