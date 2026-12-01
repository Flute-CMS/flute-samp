// FluteSampConnect: connects a SA-MP / open.mp server to a Flute CMS site over GameLink v1.
// Needs pawn-requests 0.11.1. The gamemode integration is include/flute_link.inc.
#define FILTERSCRIPT
#define SAMP_COMPAT
#tryinclude <open.mp>
#if !defined _INC_open_mp
	#include <a_samp>
#endif
#include <requests>

#if defined _INC_open_mp
	#define FL_WEAPON WEAPON
	#define FL_BULLET BULLET_HIT_TYPE
#else
	#define FL_WEAPON _
	#define FL_BULLET _
#endif

// Answers (the menu above all) arrive whole on the heap.
#pragma dynamic 262144

#include <flute/globals>
#include <flute/pure>
#include <flute/text>
#include <flute/report>
#include <flute/lang>
#include <flute/chat>
#include <flute/config>
#include <flute/state>
#include <flute/http>
#include <flute/events>
#include <flute/players>
#include <flute/sync>
#include <flute/stats>
#include <flute/commands>
#include <flute/actions>
#include <flute/account>
#include <flute/menu>
#include <flute/menu_dialog>
#include <flute/api>
#include <flute/rcon>
#include <flute/report_menu>

new g_HousekeepingTimer = -1, g_StatsTimer = -1;

public OnFilterScriptInit()
{
	g_BootTime = gettime();
	g_MenuEnabled = true;
	Config_Load();
	State_Open();
	CallRemoteFunction("FluteLink_OnReady", "");
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		if (IsPlayerConnected(i))
		{
			Player_OnConnect(i);
		}
	}
	g_HousekeepingTimer = SetTimer("FL_CheckRunning", 30000, true);
	g_StatsTimer = SetTimer("FL_StatsCut", 60000, true);
	if (g_Configured)
	{
		Sync_Schedule(1);
	}
	printf("[Flute] " FLUTE_PLUGIN " loaded.");
	return 1;
}

public OnFilterScriptExit()
{
	KillTimer(g_HousekeepingTimer);
	KillTimer(g_StatsTimer);
	Stats_CutAll();
	Menu_DropAll();
	State_Close();
	return 1;
}

public OnGameModeInit()
{
	CallRemoteFunction("FluteLink_OnReady", "");
	return 1;
}

public OnGameModeExit()
{
	Stats_CutAll();
	g_ModLogin = false;
	g_ModActionCount = 0;
	return 1;
}

public OnPlayerConnect(playerid)
{
	Player_OnConnect(playerid);
	return 1;
}

public OnPlayerDisconnect(playerid, reason)
{
	Player_OnDisconnect(playerid, reason);
	return 1;
}

public OnPlayerText(playerid, text[])
{
	if (!Player_MayChat(playerid))
	{
		return 0;
	}
	if (g_CmdReport[0] && !IsPlayerNPC(playerid))
	{
		Report_RememberChat(playerid, text, gettime());
	}
	return 1;
}

public OnPlayerTakeDamage(playerid, issuerid, Float:amount, FL_WEAPON:weaponid, bodypart)
{
	g_HitBy[playerid] = issuerid;
	g_HitPart[playerid] = bodypart;
	g_HitAt[playerid] = GetTickCount();
	Stats_OnDamage(playerid, issuerid, amount);
	return 1;
}

// Returning 0 here would cancel the bullet's damage for every script.
public OnPlayerWeaponShot(playerid, FL_WEAPON:weaponid, FL_BULLET:hittype, hitid, Float:fX, Float:fY, Float:fZ)
{
	Stats_OnShot(playerid, _:hittype, hitid);
	return 1;
}

public OnPlayerDeath(playerid, killerid, FL_WEAPON:reason)
{
	Stats_OnDeath(playerid, killerid);
	if (!g_Reported[playerid])
	{
		return 1;
	}
	g_Deaths[playerid]++;
	if (killerid != INVALID_PLAYER_ID && killerid != playerid && killerid >= 0 && killerid < MAX_PLAYERS)
	{
		g_Kills[killerid]++;
	}
	if (g_ReportDeaths)
	{
		Event_Death(playerid, killerid, _:reason);
	}
	return 1;
}

public OnDialogResponse(playerid, dialogid, response, listitem, inputtext[])
{
	return Menu_OnDialog(playerid, dialogid, response, listitem) ? 1 : 0;
}

static stock bool:IsCommand(const text[], const name[], &argsAt)
{
	new len = strlen(name);
	if (!len || strcmp(text[1], name, true, len) || (text[len + 1] != 0 && text[len + 1] != ' '))
	{
		return false;
	}
	argsAt = len + 1;
	while (text[argsAt] == ' ')
	{
		argsAt++;
	}
	return true;
}

public OnPlayerCommandText(playerid, cmdtext[])
{
	new at;
	if (IsCommand(cmdtext, g_CmdLink, at))
	{
		Account_Link(playerid, cmdtext[at]);
	}
	else if (IsCommand(cmdtext, g_CmdLogin, at))
	{
		Account_Login(playerid);
	}
	else if (IsCommand(cmdtext, g_CmdBalance, at))
	{
		Account_Balance(playerid);
	}
	else if (IsCommand(cmdtext, g_CmdMenu, at))
	{
		Menu_Open(playerid, "");
	}
	else if (IsCommand(cmdtext, g_CmdSettings, at))
	{
		Menu_Open(playerid, "core.settings");
	}
	else if (IsCommand(cmdtext, g_CmdReport, at))
	{
		Report_Command(playerid, cmdtext[at]);
	}
	else
	{
		return 0;
	}
	return 1;
}

public OnRconCommand(cmd[])
{
	return Rcon_Handle(cmd) ? 1 : 0;
}
