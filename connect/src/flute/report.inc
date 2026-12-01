// chat.report (protocol 6.2) without the dialogs: recent chat, the reporter's limits, reasons and the payload.
// Nothing here calls the server, so tests/pure_test.pwn covers it.

#define REPORT_CHAT_RING (1024)
#define REPORT_LINE (128)
#define REPORT_CHAT_SECONDS (300)
#define REPORT_MAX_LINES (10)
#define REPORT_LOG (256)
#define REPORT_MAX_REASONS (12)
#define REPORT_CODE_LEN (25)
#define REPORT_LABEL_LEN (65)

#define REPORT_DEFAULT_REASONS "cheat, abuse, grief, other"

#define REPORT_OK (0)
#define REPORT_SAME (1)
#define REPORT_MANY (2)

new g_ReportSameSeconds = 300, g_ReportMax = 3, g_ReportWindow = 600, g_ReportChatLines = REPORT_MAX_LINES;
new g_ReasonCode[REPORT_MAX_REASONS][REPORT_CODE_LEN], g_ReasonLabel[REPORT_MAX_REASONS][REPORT_LABEL_LEN], g_ReasonCount;

// ponytail: one pool for every player instead of a ring each (1000 slots x 10 lines would add 1.3 MB to the
// .amx); a server writing over 1024 lines in five minutes pushes a quiet player's lines out early.
new g_ChatWho[REPORT_CHAT_RING] = {-1, ...}, g_ChatAt[REPORT_CHAT_RING], g_ChatText[REPORT_CHAT_RING][REPORT_LINE char + 1];
new g_ChatNext;

// The limits key on identities, so leaving and rejoining does not reset them.
new g_LogReporter[REPORT_LOG], g_LogTarget[REPORT_LOG], g_LogAt[REPORT_LOG], g_LogNext;

// 32-bit FNV-1a: a collision only merges two players' report limits.
stock Report_Key(const s[])
{
	new h = 0x811C9DC5;
	for (new i = 0; s[i] != 0; i++)
	{
		h = (h ^ (s[i] & 0xFF)) * 16777619;
	}
	return h;
}

// text in the server's code page.
stock Report_RememberChat(playerid, const text[], now)
{
	new line[REPORT_LINE + 1], start = 0;
	while (text[start] == ' ')
	{
		start++;
	}
	strmid(line, text, start, start + REPORT_LINE, sizeof line);
	if (!line[0])
	{
		return;
	}
	new slot = g_ChatNext;
	g_ChatNext = (g_ChatNext + 1) % REPORT_CHAT_RING;
	g_ChatWho[slot] = playerid;
	g_ChatAt[slot] = now;
	strpack(g_ChatText[slot], line, sizeof g_ChatText[]);
}

stock Report_ForgetChat(playerid)
{
	for (new i = 0; i < REPORT_CHAT_RING; i++)
	{
		if (g_ChatWho[i] == playerid)
		{
			g_ChatWho[i] = -1;
		}
	}
}

// REPORT_OK, or REPORT_SAME / REPORT_MANY with the seconds to wait in waitSeconds.
stock Report_Limit(reporterKey, targetKey, now, &waitSeconds)
{
	new lastSame = 0, count = 0, oldest = 0;
	for (new i = 0; i < REPORT_LOG; i++)
	{
		if (!g_LogAt[i] || g_LogReporter[i] != reporterKey)
		{
			continue;
		}
		new age = now - g_LogAt[i];
		if (g_LogTarget[i] == targetKey && age < g_ReportSameSeconds && g_LogAt[i] > lastSame)
		{
			lastSame = g_LogAt[i];
		}
		if (age < g_ReportWindow)
		{
			count++;
			if (!oldest || g_LogAt[i] < oldest)
			{
				oldest = g_LogAt[i];
			}
		}
	}
	if (lastSame)
	{
		waitSeconds = max(1, g_ReportSameSeconds - (now - lastSame));
		return REPORT_SAME;
	}
	if (count >= max(1, g_ReportMax))
	{
		waitSeconds = max(1, g_ReportWindow - (now - oldest));
		return REPORT_MANY;
	}
	waitSeconds = 0;
	return REPORT_OK;
}

// ponytail: the oldest entry is overwritten; past 256 reports in one window the limits loosen.
stock Report_Remember(reporterKey, targetKey, now)
{
	g_LogReporter[g_LogNext] = reporterKey;
	g_LogTarget[g_LogNext] = targetKey;
	g_LogAt[g_LogNext] = now;
	g_LogNext = (g_LogNext + 1) % REPORT_LOG;
}

static stock bool:IsReasonCode(const s[])
{
	new len = strlen(s);
	if (len < 1 || len >= REPORT_CODE_LEN)
	{
		return false;
	}
	for (new i = 0; i < len; i++)
	{
		if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '_' || s[i] == '-' || s[i] == '.'))
		{
			return false;
		}
	}
	return true;
}

// "cheat, abuse, rp:Breaking RP rules": a code the site receives, optionally ":" and the label shown (UTF-8).
// Returns how many reasons were taken; a bad entry is skipped.
stock Report_SetReasons(const list[])
{
	new entry[REPORT_CODE_LEN + REPORT_LABEL_LEN + 2], code[REPORT_CODE_LEN + 1], start = 0, len = strlen(list);
	g_ReasonCount = 0;
	while (start <= len && g_ReasonCount < REPORT_MAX_REASONS)
	{
		new stop = strfind(list, ",", false, start);
		if (stop == -1)
		{
			stop = len;
		}
		strmid(entry, list, start, stop, sizeof entry);
		start = stop + 1;
		new colon = strfind(entry, ":"), a = 0, b;
		b = colon == -1 ? strlen(entry) : colon;
		while (entry[a] == ' ')
		{
			a++;
		}
		while (b > a && entry[b - 1] == ' ')
		{
			b--;
		}
		strmid(code, entry, a, b, sizeof code);
		if (!IsReasonCode(code))
		{
			continue;
		}
		new n = g_ReasonCount++;
		format(g_ReasonCode[n], REPORT_CODE_LEN, "%s", code);
		g_ReasonLabel[n][0] = 0;
		if (colon != -1)
		{
			a = colon + 1;
			while (entry[a] == ' ')
			{
				a++;
			}
			strmid(g_ReasonLabel[n], entry, a, strlen(entry), REPORT_LABEL_LEN);
		}
	}
	return g_ReasonCount;
}

// The target's lines from the last five minutes, at most g_ReportChatLines, oldest first; skip drops the oldest.
static stock Report_AppendChat(out[], &pos, playerid, now, skip, maxlen)
{
	new slots[REPORT_MAX_LINES], count = 0, keep = clamp(g_ReportChatLines, 0, REPORT_MAX_LINES);
	for (new k = 1; k <= REPORT_CHAT_RING && count < keep; k++)
	{
		new i = (g_ChatNext - k + REPORT_CHAT_RING) % REPORT_CHAT_RING;
		if (g_ChatWho[i] == playerid && now - g_ChatAt[i] < REPORT_CHAT_SECONDS)
		{
			slots[count++] = i;
		}
	}
	new at[24], text[REPORT_LINE + 1];
	J_Key(out, pos, "recent_chat", maxlen);
	J_Raw(out, pos, "[", maxlen);
	for (new n = count - 1 - skip; n >= 0; n--)
	{
		FormatIso8601(g_ChatAt[slots[n]], at);
		strunpack(text, g_ChatText[slots[n]]);
		J_Raw(out, pos, "{", maxlen);
		J_Key(out, pos, "at", maxlen);
		J_Str(out, pos, at, maxlen);
		J_Key(out, pos, "text", maxlen);
		J_Str(out, pos, text, maxlen);
		J_Raw(out, pos, "}", maxlen);
		if (n > 0)
		{
			J_Raw(out, pos, ",", maxlen);
		}
	}
	J_Raw(out, pos, "]", maxlen);
	return count;
}

// The data of chat.report; ident and name in the server's code page. Old chat lines go first when it does not fit.
stock Report_Data(out[], const targetIdent[], const targetName[], const reason[], kills, deaths, score, targetid, now, maxlen = sizeof out)
{
	new pos = 0;
	J_Raw(out, pos, "{", maxlen);
	J_Key(out, pos, "target", maxlen);
	J_Identity(out, pos, targetIdent, maxlen);
	J_Key(out, pos, "target_name", maxlen);
	J_Str(out, pos, targetName, maxlen);
	J_Key(out, pos, "reason", maxlen);
	J_Str(out, pos, reason, maxlen);
	J_Raw(out, pos, ",\"target_stats\":{", maxlen);
	J_Key(out, pos, "kills", maxlen);
	J_Int(out, pos, kills, maxlen);
	J_Key(out, pos, "deaths", maxlen);
	J_Int(out, pos, deaths, maxlen);
	J_Key(out, pos, "score", maxlen);
	J_Int(out, pos, score, maxlen);
	J_Raw(out, pos, "}", maxlen);
	new head = pos;
	for (new skip = 0; ; skip++)
	{
		g_JsonOverflow = false;
		pos = head;
		new lines = Report_AppendChat(out, pos, targetid, now, skip, maxlen - 1);
		if (!g_JsonOverflow || skip >= lines)
		{
			break;
		}
	}
	J_Raw(out, pos, "}", maxlen);
	return pos;
}
