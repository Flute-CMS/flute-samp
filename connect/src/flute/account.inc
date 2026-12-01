// /link, /sitelogin, /sitebalance (protocol 7) and the answers of every player-facing request.

static const LOCALES[][] = {"en", "ru", "uk"};

// Can this player use the site from the game right now? Tells them why not.
stock bool:Account_Ready(playerid)
{
	if (!g_Configured)
	{
		SendT(playerid, T_NOT_READY);
		return false;
	}
	if (!g_Ident[playerid][0])
	{
		SendT(playerid, T_BAD_NICK);
		return false;
	}
	if (!g_Reported[playerid])
	{
		SendT(playerid, T_LOGIN_FIRST);
		return false;
	}
	if (GetTickCount() - g_LastCall[playerid] < 3000 && g_LastCall[playerid])
	{
		SendT(playerid, T_WAIT);
		return false;
	}
	g_LastCall[playerid] = GetTickCount();
	return true;
}

// {"identity":{...},"name":"..." without the closing brace, so callers append their own keys.
stock J_PlayerHead(buf[], &pos, playerid, maxlen = sizeof buf)
{
	J_Raw(buf, pos, "{\"identity\":", maxlen);
	J_Identity(buf, pos, g_Ident[playerid], maxlen);
	J_Key(buf, pos, "name", maxlen);
	J_Str(buf, pos, g_Nick[playerid], maxlen);
}

stock Account_Locale(out[], maxlen = sizeof out)
{
	format(out, maxlen, "%s", LOCALES[g_Lang]);
}

stock Account_Link(playerid, const code[])
{
	new len = strlen(code), ok = len >= 4 && len <= 16;
	for (new i = 0; i < len && ok; i++)
	{
		ok = (code[i] >= '0' && code[i] <= '9') || (code[i] >= 'a' && code[i] <= 'z') || (code[i] >= 'A' && code[i] <= 'Z');
	}
	if (!ok)
	{
		SendT(playerid, T_LINK_USAGE, g_CmdLink);
		return;
	}
	if (!Account_Ready(playerid))
	{
		return;
	}
	new body[SMALL_BODY], pos = 0;
	J_PlayerHead(body, pos, playerid);
	J_Key(body, pos, "code");
	J_Str(body, pos, code);
	J_Raw(body, pos, "}");
	Http_Send(RK_LINK, playerid, HTTP_METHOD_POST, "/accounts/link", body);
}

stock Account_Login(playerid)
{
	if (!Account_Ready(playerid))
	{
		return;
	}
	new body[SMALL_BODY], pos = 0;
	J_PlayerHead(body, pos, playerid);
	J_Raw(body, pos, "}");
	Http_Send(RK_LOGIN, playerid, HTTP_METHOD_POST, "/accounts/login-url", body);
}

stock Account_Balance(playerid)
{
	if (!Account_Ready(playerid))
	{
		return;
	}
	new path[200], value[160];
	UrlEncodeLocal(g_Ident[playerid], value, true);
	format(path, sizeof path, "/players/samp:%s", value);
	Http_Send(RK_BALANCE, playerid, HTTP_METHOD_GET, path);
}

stock FormatMoney(payload, const key[], out[], maxlen = sizeof out)
{
	new Float:f, whole;
	if (JsonGetInt(Node:payload, key, whole) == 0)
	{
		format(out, maxlen, "%d", whole);
		return;
	}
	if (JsonGetFloat(Node:payload, key, f) != 0)
	{
		JsonGetString(Node:payload, key, out, maxlen);
		return;
	}
	format(out, maxlen, "%.2f", f);
	for (new len = strlen(out); len > 0 && (out[len - 1] == '0' || out[len - 1] == '.'); len--)
	{
		new last = out[len - 1];
		out[len - 1] = 0;
		if (last == '.')
		{
			break;
		}
	}
}

stock Account_OnAnswer(slot, payload)
{
	new playerid = g_ReqPlayer[slot];
	if (playerid == INVALID_PLAYER_ID || !IsPlayerConnected(playerid))
	{
		return;
	}
	switch (g_ReqKind[slot])
	{
		case RK_LINK:
		{
			new bool:pending, bool:linked, message[512], name[128];
			JsonGetBool(Node:payload, "pending", pending);
			JsonGetBool(Node:payload, "linked", linked);
			JsonGetString(Node:payload, "message", message);
			JsonGetString(Node:payload, "name", name);
			if (pending && message[0])
			{
				SendSiteText(playerid, message);
			}
			else if (linked)
			{
				SendT(playerid, T_LINK_DONE, name);
			}
			else if (message[0])
			{
				SendSiteText(playerid, message);
			}
		}
		case RK_LOGIN:
		{
			new url[512], local[512];
			JsonGetString(Node:payload, "url", url);
			Utf8ToLocal(url, local);
			SendT(playerid, T_LOGIN_URL);
			SendClientMessage(playerid, 0xFFFFFFFF, local);
			Menu_ShowInfo(playerid, T(T_LINK_TITLE), url);
		}
		case RK_BALANCE:
		{
			new bool:linked, userId, amount[32], currency[16];
			JsonGetBool(Node:payload, "linked", linked);
			if (!linked)
			{
				SendT(playerid, T_NOT_LINKED, g_CmdLink);
			}
			else if (JsonGetInt(Node:payload, "user_id", userId) != 0)
			{
				SendT(playerid, T_UNVERIFIED);
			}
			else
			{
				FormatMoney(payload, "balance", amount);
				JsonGetString(Node:payload, "currency", currency);
				SendT(playerid, T_BALANCE, amount, currency);
			}
		}
		case RK_MENU: Menu_OnTree(playerid, payload);
		case RK_MENU_ACTION: Menu_OnResult(playerid, payload, g_ReqExtra[slot]);
	}
}

stock Account_OnError(slot, status, const code[], const message[])
{
	new playerid = g_ReqPlayer[slot], kind = g_ReqKind[slot];
	if (playerid == INVALID_PLAYER_ID || !IsPlayerConnected(playerid))
	{
		return;
	}
	if (status == 0 || status >= 500)
	{
		printf("[Flute] %s: %s", code, message);
		SendT(playerid, T_SITE_DOWN);
		if (kind == RK_MENU_ACTION)
		{
			Menu_Close(playerid);
		}
		return;
	}
	if (!strcmp(code, "link_code_invalid")) SendT(playerid, T_LINK_INVALID);
	else if (!strcmp(code, "already_linked")) SendT(playerid, T_LINK_TAKEN);
	else if (!strcmp(code, "too_many_requests")) SendT(playerid, T_TOO_MANY);
	else if (!strcmp(code, "login_disabled")) SendT(playerid, T_LOGIN_OFF);
	else if (!strcmp(code, "not_linked")) SendT(playerid, T_NOT_LINKED, g_CmdLink);
	else if (!strcmp(code, "identity_unverified")) SendT(playerid, T_UNVERIFIED);
	else if (!strcmp(code, "feature_disabled")) SendT(playerid, T_MENU_OFF);
	else if (!strcmp(code, "unauthorized") || !strcmp(code, "invalid_signature")) SendT(playerid, T_SITE_DOWN);
	else SendT(playerid, T_ERROR, message[0] ? message : code);
	if (kind == RK_MENU_ACTION)
	{
		if (!strcmp(code, "unknown_menu_item") || !strcmp(code, "menu_item_disabled"))
		{
			Menu_Forget(playerid);
		}
		Menu_Close(playerid);
	}
}
