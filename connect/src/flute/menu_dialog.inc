// What the player does in the menu dialogs: opening pages, buttons, confirmations, toggles, and the site's answer.

stock Menu_ShowInfo(playerid, const titleUtf8[], const textUtf8[], bool:backToList = false)
{
	new caption[64], text[2048], ok[32];
	Utf8ToLocal(titleUtf8, caption);
	Utf8ToLocal(textUtf8, text);
	Utf8ToLocal(T(T_OK), ok);
	g_MenuState[playerid] = MS_INFO;
	g_MenuBackToList[playerid] = backToList;
	ShowPlayerDialog(playerid, g_DialogId, DIALOG_STYLE_MSGBOX, caption, text, ok, "");
}

static stock Menu_ShowConfirm(playerid, const itemId[], const textUtf8[])
{
	new caption[64], text[2048], yes[16], no[16];
	Utf8ToLocal(T(T_CONFIRM), caption);
	Utf8ToLocal(textUtf8, text);
	Utf8ToLocal(T(T_YES), yes);
	Utf8ToLocal(T(T_NO), no);
	format(g_MenuItem[playerid], 136, "%s", itemId);
	g_MenuState[playerid] = MS_CONFIRM;
	ShowPlayerDialog(playerid, g_DialogId, DIALOG_STYLE_MSGBOX, caption, text, yes, no);
}

// valueMode: -1 = no value, 0/1 = toggle's new value.
static stock Menu_Post(playerid, const itemId[], bool:confirmed, valueMode)
{
	new body[SMALL_BODY], pos = 0, requestId[17], local[136];
	RandomToken(requestId, 16);
	format(local, sizeof local, "%s", itemId);
	J_PlayerHead(body, pos, playerid);
	J_Key(body, pos, "item_id");
	J_Str(body, pos, local);
	J_Raw(body, pos, ",\"payload\":{");
	J_Key(body, pos, "request_id");
	J_Str(body, pos, requestId);
	if (confirmed)
	{
		J_Raw(body, pos, ",\"confirmed\":true");
	}
	if (valueMode >= 0)
	{
		J_Raw(body, pos, valueMode ? (",\"value\":true") : (",\"value\":false"));
	}
	J_Raw(body, pos, "}}");
	g_MenuState[playerid] = MS_NONE;
	Http_Send(RK_MENU_ACTION, playerid, HTTP_METHOD_POST, "/menu/action", body, itemId);
}

static stock Menu_Select(playerid, index)
{
	new bool:owned, page = Menu_Page(playerid, owned);
	if (page == -1)
	{
		Menu_Render(playerid);
		return;
	}
	new Node:items, Node:item, type[12], id[136], utf8[512];
	JsonGetArray(Node:page, "items", items);
	if (JsonArrayObject(items, index, item) != 0)
	{
		if (owned)
		{
			JsonCleanup(Node:page);
		}
		Menu_Render(playerid);
		return;
	}
	JsonGetString(item, "type", type);
	JsonGetString(item, "id", id);
	if (!strcmp(type, "page"))
	{
		if (g_MenuDepth[playerid] < MENU_DEPTH)
		{
			g_MenuPath[playerid][g_MenuDepth[playerid]++] = index;
			g_MenuPage[playerid] = 0;
		}
		Menu_Render(playerid);
	}
	else if (!strcmp(type, "toggle"))
	{
		new bool:value;
		JsonGetBool(item, "value", value);
		Menu_Post(playerid, id, false, value ? 0 : 1);
	}
	else if (!strcmp(type, "button"))
	{
		new bool:disabled, Node:action, actionType[24];
		JsonGetBool(item, "disabled", disabled);
		if (disabled)
		{
			JsonGetString(item, "reason", utf8);
			Menu_ShowInfo(playerid, T(T_UNAVAILABLE), utf8[0] ? utf8 : T(T_UNAVAILABLE), true);
		}
		else if (JsonChild(_:item, "action", action) == 0 && JsonGetString(action, "type", actionType) == 0 && !strcmp(actionType, "confirm"))
		{
			JsonGetString(action, "text", utf8);
			Menu_ShowConfirm(playerid, id, utf8);
		}
		else
		{
			Menu_Post(playerid, id, false, -1);
		}
	}
	else
	{
		Menu_Render(playerid);
	}
	if (owned)
	{
		JsonCleanup(Node:page);
	}
}

stock Menu_OnResult(playerid, payload, const itemId[])
{
	new result[16], message[512], bool:refresh, Node:notify, Node:openUrl, Node:confirm, utf8[512], title[128];
	JsonGetString(Node:payload, "result", result);
	JsonGetString(Node:payload, "message", message);
	JsonGetBool(Node:payload, "refresh", refresh);
	if (!strcmp(result, "confirm"))
	{
		utf8[0] = 0;
		if (JsonChild(payload, "confirm", confirm) == 0)
		{
			JsonGetString(confirm, "text", utf8);
		}
		Menu_ShowConfirm(playerid, itemId, utf8[0] ? utf8 : message);
		return;
	}
	if (message[0])
	{
		if (!strcmp(result, "error"))
		{
			SendT(playerid, T_ERROR, message);
		}
		else
		{
			SendSiteText(playerid, message);
		}
	}
	if (JsonChild(payload, "notify", notify) == 0 && JsonNodeType(notify) == JSON_NODE_OBJECT)
	{
		new text[512], line[700], local[256];
		JsonGetString(notify, "title", title);
		JsonGetString(notify, "text", text);
		format(line, sizeof line, title[0] ? ("%s: %s") : ("%s%s"), title, text);
		SendSiteText(playerid, line);
		Utf8ToLocal(title[0] ? title : text, local);
		StripTildeLocal(local);
		GameTextForPlayer(playerid, local, 4000, 3);
	}
	if (refresh)
	{
		Menu_Forget(playerid);
	}
	if (JsonChild(payload, "open_url", openUrl) == 0 && JsonGetString(openUrl, "url", utf8) == 0 && utf8[0])
	{
		new local[512];
		Utf8ToLocal(utf8, local);
		SendClientMessage(playerid, 0xFFFFFFFF, local);
		Menu_ShowInfo(playerid, T(T_LINK_TITLE), utf8, !refresh);
		return;
	}
	if (refresh)
	{
		Menu_Fetch(playerid);
	}
	else
	{
		Menu_Render(playerid);
	}
}

stock StripTildeLocal(s[])
{
	for (new i = 0; s[i] != 0; i++)
	{
		if (s[i] == '~')
		{
			s[i] = '-';
		}
	}
}

// true = the dialog was ours.
stock bool:Menu_OnDialog(playerid, dialogid, response, listitem)
{
	if (dialogid != g_DialogId)
	{
		return false;
	}
	new st = g_MenuState[playerid];
	g_MenuState[playerid] = MS_NONE;
	switch (st)
	{
		case MS_LIST:
		{
			if (!response)
			{
				if (g_MenuDepth[playerid] > 0)
				{
					g_MenuDepth[playerid]--;
					g_MenuPage[playerid] = 0;
					Menu_Render(playerid);
				}
				return true;
			}
			if (listitem < 0 || listitem >= MENU_PER_PAGE + 2)
			{
				return true;
			}
			new entry = g_MenuMap[playerid][listitem];
			if (entry == -1)
			{
				g_MenuPage[playerid]++;
				Menu_Render(playerid);
			}
			else if (entry == -2)
			{
				g_MenuPage[playerid]--;
				Menu_Render(playerid);
			}
			else
			{
				Menu_Select(playerid, entry);
			}
		}
		case MS_CONFIRM:
		{
			if (response)
			{
				Menu_Post(playerid, g_MenuItem[playerid], true, -1);
			}
			else
			{
				Menu_Render(playerid);
			}
		}
		case MS_REPORT_TARGET, MS_REPORT_REASON:
		{
			Report_OnDialog(playerid, st, response, listitem);
		}
		case MS_INFO:
		{
			if (g_MenuBackToList[playerid])
			{
				if (g_MenuRoot[playerid] != -1)
				{
					Menu_Render(playerid);
				}
				else
				{
					Menu_Fetch(playerid);
				}
			}
		}
	}
	return true;
}
