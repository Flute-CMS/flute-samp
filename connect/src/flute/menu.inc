// The site's in-game menu (protocol 8) in dialogs: one tree per player, cached until menu_version changes.
// Tree nodes live in pawn-requests with garbage collection off; nodes reached on the way down are freed here.

#define MENU_PER_PAGE (15)
#define MENU_DEPTH (8)

enum
{
	MS_NONE,
	MS_LIST,
	MS_CONFIRM,
	MS_INFO,
	MS_REPORT_TARGET,
	MS_REPORT_REASON
}

new g_MenuRoot[MAX_PLAYERS] = {-1, ...}, g_MenuPath[MAX_PLAYERS][MENU_DEPTH], g_MenuDepth[MAX_PLAYERS];
new g_MenuPage[MAX_PLAYERS], g_MenuMap[MAX_PLAYERS][MENU_PER_PAGE + 2], g_MenuState[MAX_PLAYERS];
new g_MenuItem[MAX_PLAYERS][136], g_MenuTarget[MAX_PLAYERS][136], bool:g_MenuBackToList[MAX_PLAYERS];

stock Menu_Forget(playerid)
{
	if (g_MenuRoot[playerid] != -1)
	{
		JsonCleanup(Node:g_MenuRoot[playerid]);
		g_MenuRoot[playerid] = -1;
	}
}

stock Menu_DropAll()
{
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		Menu_Forget(i);
	}
}

stock Menu_Close(playerid)
{
	g_MenuState[playerid] = MS_NONE;
}

stock Menu_Open(playerid, const target[])
{
	if (!g_MenuEnabled)
	{
		SendT(playerid, T_MENU_OFF);
		return;
	}
	if (!Account_Ready(playerid))
	{
		return;
	}
	format(g_MenuTarget[playerid], 136, "%s", target);
	g_MenuDepth[playerid] = 0;
	g_MenuPage[playerid] = 0;
	if (g_MenuRoot[playerid] != -1)
	{
		Menu_GoToTarget(playerid);
		return;
	}
	Menu_Fetch(playerid);
}

stock Menu_Fetch(playerid)
{
	new path[400], ident[160], name[96], locale[4];
	UrlEncodeLocal(g_Ident[playerid], ident, false);
	UrlEncodeLocal(g_Nick[playerid], name, false);
	Account_Locale(locale);
	format(path, sizeof path, "/menu?identity=samp%%3A%s&locale=%s&name=%s", ident, locale, name);
	Http_Send(RK_MENU, playerid, HTTP_METHOD_GET, path);
}

stock Menu_OnTree(playerid, payload)
{
	new bool:enabled = true, Node:root;
	JsonGetBool(Node:payload, "enabled", enabled);
	if (!enabled || JsonChild(payload, "root", root) != 0 || JsonNodeType(root) != JSON_NODE_OBJECT)
	{
		SendT(playerid, T_MENU_OFF);
		return;
	}
	Menu_Forget(playerid);
	JsonToggleGC(root, false);
	g_MenuRoot[playerid] = _:root;
	if (g_MenuTarget[playerid][0])
	{
		Menu_GoToTarget(playerid);
	}
	else
	{
		Menu_Render(playerid);
	}
}

// Depth-first search for a page id below node; fills g_MenuPath from depth.
static stock bool:Menu_Find(playerid, node, const id[], depth)
{
	new Node:items, count;
	if (depth >= MENU_DEPTH || JsonGetArray(Node:node, "items", items) != 0)
	{
		return false;
	}
	JsonArrayLength(items, count);
	for (new i = 0; i < count; i++)
	{
		new Node:item, itemId[136], type[12];
		JsonArrayObject(items, i, item);
		JsonGetString(item, "id", itemId);
		JsonGetString(item, "type", type);
		if (strcmp(type, "page"))
		{
			continue;
		}
		g_MenuPath[playerid][depth] = i;
		if (!strcmp(itemId, id) && id[0])
		{
			g_MenuDepth[playerid] = depth + 1;
			return true;
		}
		if (Menu_Find(playerid, _:item, id, depth + 1))
		{
			return true;
		}
	}
	return false;
}

static stock Menu_GoToTarget(playerid)
{
	g_MenuDepth[playerid] = 0;
	if (g_MenuTarget[playerid][0] && !Menu_Find(playerid, g_MenuRoot[playerid], g_MenuTarget[playerid], 0))
	{
		g_MenuDepth[playerid] = 0;
	}
	g_MenuTarget[playerid][0] = 0;
	Menu_Render(playerid);
}

// The page the player is on; owned = the caller frees it with JsonCleanup. -1 when the path no longer exists.
stock Menu_Page(playerid, &bool:owned)
{
	new current = g_MenuRoot[playerid];
	owned = false;
	for (new d = 0; d < g_MenuDepth[playerid]; d++)
	{
		new Node:items, Node:child;
		if (JsonGetArray(Node:current, "items", items) != 0 || JsonArrayObject(items, g_MenuPath[playerid][d], child) != 0)
		{
			if (owned)
			{
				JsonCleanup(Node:current);
			}
			return -1;
		}
		JsonToggleGC(child, false);
		if (owned)
		{
			JsonCleanup(Node:current);
		}
		current = _:child;
		owned = true;
	}
	return current;
}

static stock CleanLabel(const utf8[], out[], maxlen)
{
	Utf8ToLocal(utf8, out, maxlen);
	for (new i = 0; out[i] != 0; i++)
	{
		if (out[i] == '\t' || out[i] == '\n' || out[i] == '\r')
		{
			out[i] = ' ';
		}
	}
}

stock Menu_Render(playerid)
{
	if (g_MenuRoot[playerid] == -1)
	{
		return;
	}
	new bool:owned, page = Menu_Page(playerid, owned);
	if (page == -1)
	{
		g_MenuDepth[playerid] = 0;
		g_MenuPage[playerid] = 0;
		page = Menu_Page(playerid, owned);
	}
	new Node:items, count, title[256], caption[64], text[4096], row[300], label[200], extra[64], utf8[512];
	JsonGetString(Node:page, "label", utf8);
	CleanLabel(utf8, title, sizeof title);
	strmid(caption, title, 0, 60, sizeof caption);
	JsonGetArray(Node:page, "items", items);
	JsonArrayLength(items, count);
	new pages = (count + MENU_PER_PAGE - 1) / MENU_PER_PAGE;
	if (g_MenuPage[playerid] >= pages)
	{
		g_MenuPage[playerid] = pages > 0 ? pages - 1 : 0;
	}
	new start = g_MenuPage[playerid] * MENU_PER_PAGE, rows = 0;
	if (g_MenuPage[playerid] > 0)
	{
		Utf8ToLocal(T(T_PREV), label);
		format(row, sizeof row, "{A0A0A0}%s\t ", label);
		strcat(text, row);
		g_MenuMap[playerid][rows++] = -2;
	}
	for (new i = start; i < count && i < start + MENU_PER_PAGE; i++)
	{
		new Node:item, type[12], bool:disabled, bool:value;
		JsonArrayObject(items, i, item);
		JsonGetString(item, "type", type);
		JsonGetString(item, "label", utf8);
		CleanLabel(utf8, label, 100);
		extra[0] = 0;
		if (!strcmp(type, "page"))
		{
			format(row, sizeof row, "{FFFFFF}%s\t{A0A0A0}>>", label);
		}
		else if (!strcmp(type, "info"))
		{
			format(row, sizeof row, "{A0A0A0}%s\t ", label);
		}
		else if (!strcmp(type, "toggle"))
		{
			JsonGetBool(item, "value", value);
			format(row, sizeof row, "{FFFFFF}%s\t%s", label, value ? ("{33AA33}[x]") : ("{A0A0A0}[ ]"));
		}
		else
		{
			JsonGetBool(item, "disabled", disabled);
			if (JsonGetString(item, "price_label", utf8) == 0)
			{
				CleanLabel(utf8, extra, sizeof extra);
			}
			format(row, sizeof row, disabled ? ("{808080}%s\t{808080}%s") : ("{FFFFFF}%s\t{F5A524}%s"), label, extra[0] ? extra : (" "));
		}
		if (rows > 0)
		{
			strcat(text, "\n");
		}
		strcat(text, row);
		g_MenuMap[playerid][rows++] = i;
	}
	if (start + MENU_PER_PAGE < count)
	{
		Utf8ToLocal(T(T_NEXT), label);
		format(row, sizeof row, "\n{A0A0A0}%s\t ", label);
		strcat(text, row);
		g_MenuMap[playerid][rows] = -1;
	}
	if (owned)
	{
		JsonCleanup(Node:page);
	}
	new select[32], back[32];
	Utf8ToLocal(T(T_SELECT), select);
	Utf8ToLocal(T(g_MenuDepth[playerid] > 0 ? T_BACK : T_CLOSE), back);
	g_MenuState[playerid] = MS_LIST;
	ShowPlayerDialog(playerid, g_DialogId, DIALOG_STYLE_TABLIST, caption, text, select, back);
}
