// /report: the player picks who in a list dialog (or names them), then why, and chat.report joins the event queue.

new g_ReportPage[MAX_PLAYERS], g_ReportRows[MAX_PLAYERS][MENU_PER_PAGE + 2], g_ReportFilter[MAX_PLAYERS][MAX_PLAYER_NAME + 1];
new g_ReportTarget[MAX_PLAYERS], g_ReportSerial[MAX_PLAYERS], bool:g_ReportPicked[MAX_PLAYERS];

static stock bool:IsReportTarget(playerid, i)
{
	return i != playerid && g_Reported[i] && IsPlayerConnected(i) && !IsPlayerNPC(i);
}

static stock bool:MatchesFilter(i, const filter[])
{
	if (!filter[0])
	{
		return true;
	}
	for (new k = 0; filter[k] != 0; k++)
	{
		if (filter[k] < '0' || filter[k] > '9')
		{
			return strfind(g_Nick[i], filter, true) != -1;
		}
	}
	return strval(filter) == i || strfind(g_Nick[i], filter, true) != -1;
}

static stock ReasonLabel(index, out[], maxlen = sizeof out)
{
	if (g_ReasonLabel[index][0])
	{
		Utf8ToLocal(g_ReasonLabel[index], out, maxlen);
		return;
	}
	new id = !strcmp(g_ReasonCode[index], "cheat") ? T_REASON_CHEAT : !strcmp(g_ReasonCode[index], "abuse") ? T_REASON_ABUSE
		: !strcmp(g_ReasonCode[index], "grief") ? T_REASON_GRIEF : !strcmp(g_ReasonCode[index], "other") ? T_REASON_OTHER : -1;
	if (id == -1)
	{
		format(out, maxlen, "%s", g_ReasonCode[index]);
	}
	else
	{
		Utf8ToLocal(T(id), out, maxlen);
	}
}

static stock Report_ShowReasons(playerid)
{
	new fmt[64], caption[96], text[REPORT_MAX_REASONS * (REPORT_LABEL_LEN + 1)], label[REPORT_LABEL_LEN], select[32], back[32];
	Utf8ToLocal(T(T_REPORT_WHY), fmt);
	format(caption, sizeof caption, fmt, g_Nick[g_ReportTarget[playerid]]);
	for (new i = 0; i < g_ReasonCount; i++)
	{
		ReasonLabel(i, label);
		if (i > 0)
		{
			strcat(text, "\n");
		}
		strcat(text, label);
	}
	Utf8ToLocal(T(T_SELECT), select);
	Utf8ToLocal(T(g_ReportPicked[playerid] ? T_BACK : T_CLOSE), back);
	g_MenuState[playerid] = MS_REPORT_REASON;
	ShowPlayerDialog(playerid, g_DialogId, DIALOG_STYLE_LIST, caption, text, select, back);
}

static stock Report_Pick(playerid, target, bool:fromList)
{
	g_ReportTarget[playerid] = target;
	g_ReportSerial[playerid] = g_Serial[target];
	g_ReportPicked[playerid] = fromList;
	Report_ShowReasons(playerid);
}

static stock Report_ShowTargets(playerid)
{
	new text[MENU_PER_PAGE * 48 + 96], row[64], label[48], caption[64], select[32], close[32], rows = 0, seen = 0;
	new start = g_ReportPage[playerid] * MENU_PER_PAGE;
	if (g_ReportPage[playerid] > 0)
	{
		Utf8ToLocal(T(T_PREV), label);
		strcat(text, label);
		g_ReportRows[playerid][rows++] = -2;
	}
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		if (!IsReportTarget(playerid, i) || !MatchesFilter(i, g_ReportFilter[playerid]))
		{
			continue;
		}
		if (seen++ < start)
		{
			continue;
		}
		if (rows - (g_ReportPage[playerid] > 0 ? 1 : 0) == MENU_PER_PAGE)
		{
			Utf8ToLocal(T(T_NEXT), label);
			format(row, sizeof row, "\n%s", label);
			strcat(text, row);
			g_ReportRows[playerid][rows++] = -1;
			break;
		}
		format(row, sizeof row, rows ? ("\n%s (%d)") : ("%s (%d)"), g_Nick[i], i);
		strcat(text, row);
		g_ReportRows[playerid][rows++] = i;
	}
	if (seen <= start && g_ReportPage[playerid] > 0)
	{
		g_ReportPage[playerid] = 0;
		Report_ShowTargets(playerid);
		return;
	}
	if (!seen)
	{
		SendT(playerid, T_REPORT_NOBODY);
		return;
	}
	Utf8ToLocal(T(T_REPORT_TITLE), caption);
	Utf8ToLocal(T(T_SELECT), select);
	Utf8ToLocal(T(T_CLOSE), close);
	g_MenuState[playerid] = MS_REPORT_TARGET;
	ShowPlayerDialog(playerid, g_DialogId, DIALOG_STYLE_LIST, caption, text, select, close);
}

stock Report_Command(playerid, const arg[])
{
	if (!g_Configured)
	{
		SendT(playerid, T_NOT_READY);
		return;
	}
	if (!g_Ident[playerid][0])
	{
		SendT(playerid, T_BAD_NICK);
		return;
	}
	if (!g_Reported[playerid])
	{
		SendT(playerid, T_LOGIN_FIRST);
		return;
	}
	format(g_ReportFilter[playerid], MAX_PLAYER_NAME + 1, "%s", arg);
	new found = 0, only = INVALID_PLAYER_ID;
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		if (IsReportTarget(playerid, i) && MatchesFilter(i, arg))
		{
			found++;
			only = i;
		}
	}
	if (!found)
	{
		if (arg[0])
		{
			SendLocalT(playerid, T_REPORT_NO_MATCH, g_ReportFilter[playerid]);
		}
		else
		{
			SendT(playerid, T_REPORT_NOBODY);
		}
		return;
	}
	if (found == 1 && arg[0])
	{
		Report_Pick(playerid, only, false);
		return;
	}
	g_ReportPage[playerid] = 0;
	Report_ShowTargets(playerid);
}

static stock Report_Submit(playerid, reason)
{
	new target = g_ReportTarget[playerid];
	if (!IsReportTarget(playerid, target) || g_Serial[target] != g_ReportSerial[playerid])
	{
		SendT(playerid, T_REPORT_GONE);
		return;
	}
	new now = gettime(), wait, reporterKey = Report_Key(g_Ident[playerid]), targetKey = Report_Key(g_Ident[target]);
	switch (Report_Limit(reporterKey, targetKey, now, wait))
	{
		case REPORT_SAME:
		{
			SendTInt(playerid, T_REPORT_SAME, wait);
			return;
		}
		case REPORT_MANY:
		{
			SendTInt(playerid, T_REPORT_MANY, wait);
			return;
		}
	}
	new data[EVENT_MAX - 512];
	Report_Data(data, g_Ident[target], g_Nick[target], g_ReasonCode[reason], g_Kills[target], g_Deaths[target], GetPlayerScore(target), target, now);
	if (!Event_Queue("chat.report", g_Ident[playerid], g_Nick[playerid], data))
	{
		SendT(playerid, T_REPORT_FAILED);
		return;
	}
	Report_Remember(reporterKey, targetKey, now);
	Sync_Soon();
	SendLocalT(playerid, T_REPORT_SENT, g_Nick[target]);
}

stock Report_OnDialog(playerid, st, response, listitem)
{
	if (st == MS_REPORT_TARGET)
	{
		if (!response || listitem < 0 || listitem >= MENU_PER_PAGE + 2)
		{
			return;
		}
		new entry = g_ReportRows[playerid][listitem];
		if (entry == -1 || entry == -2)
		{
			g_ReportPage[playerid] += entry == -1 ? 1 : -1;
			Report_ShowTargets(playerid);
		}
		else if (IsReportTarget(playerid, entry))
		{
			Report_Pick(playerid, entry, true);
		}
		else
		{
			SendT(playerid, T_REPORT_GONE);
			Report_ShowTargets(playerid);
		}
		return;
	}
	if (!response)
	{
		if (g_ReportPicked[playerid])
		{
			Report_ShowTargets(playerid);
		}
		return;
	}
	if (listitem >= 0 && listitem < g_ReasonCount)
	{
		Report_Submit(playerid, listitem);
	}
}
