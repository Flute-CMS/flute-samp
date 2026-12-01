// Gamemode for the end-to-end run (tools/integration.sh): integrates through include/flute_link.inc, plays a
// player with a server-side NPC and drives the filterscript's commands and dialogs the way a client would.
#define SAMP_COMPAT
#tryinclude <open.mp>
#if !defined _INC_open_mp
	#include <a_samp>
#endif
#include <flute_link>

#if defined _INC_open_mp
	#define GM_WEAPON WEAPON
#else
	#define GM_WEAPON _
	native NPC_Create(const name[]);
	native NPC_Spawn(npcid);
	native NPC_Kill(npcid, killerid = INVALID_PLAYER_ID, reason = 255);
	native bool:SetPlayerAdmin(playerid, bool:admin);
#endif

#define NPC_NAME "Test_Player[1]"

new g_Npc = INVALID_PLAYER_ID, g_Step, g_PendingId;

main() {}

public OnGameModeInit()
{
	// tools/integration.sh passes the mock's address as the server's website.
	new url[128], cmd[256];
	GetConsoleVarAsString("website", url, sizeof url);
	format(cmd, sizeof cmd, "flute_setup %s flute_srv_000000000000000000000000000000000000000000000000", url);
	SendRconCommand(cmd);
	SetTimer("Gm_CreateNpc", 4000, false);
	return 1;
}

public FluteLink_OnReady()
{
	FluteLink_UseLogin();
	FluteLink_DeclareAction("economy.deposit");
	FluteLink_DeclareAction("group.add");
	FluteLink_DeclareAction("comms.gag");
	FluteLink_DeclareAction("samp.test.gold");
	print("GM-READY");
	return 1;
}

public FluteLink_OnAction(commandid, playerid, const action[], const nick[], const args[])
{
	printf("GM-ACTION %d %s player=%d nick=%s args=%s", commandid, action, playerid, nick, args);
	if (!strcmp(action, "economy.deposit"))
	{
		printf("GM-DEPOSIT cents=%d", FluteLink_ArgCents(args, "amount"));
		return FLUTE_DONE;
	}
	if (!strcmp(action, "group.add"))
	{
		FluteLink_Complete(commandid, FLUTE_FAILED, "no_such_group");
		return FLUTE_PENDING;
	}
	if (!strcmp(action, "comms.gag"))
	{
		FluteLink_ReportSanction(nick, "gag", true, "spam", FluteLink_ArgInt(args, "duration"), INVALID_PLAYER_ID, "testadmin");
		return FLUTE_DONE;
	}
	if (!strcmp(action, "samp.test.gold"))
	{
		g_PendingId = commandid;
		SetTimer("Gm_FinishGold", 2000, false);
		return FLUTE_PENDING;
	}
	return FLUTE_UNSUPPORTED;
}

public OnPlayerDeath(playerid, killerid, GM_WEAPON:reason)
{
	printf("GM-DEATH %d %d %d", playerid, killerid, reason);
	return 1;
}

forward Gm_FinishGold();
public Gm_FinishGold()
{
	printf("GM-GOLD-COMPLETE %d -> %d", g_PendingId, FluteLink_Complete(g_PendingId, FLUTE_DONE));
}

forward Gm_CreateNpc();
public Gm_CreateNpc()
{
	g_Npc = NPC_Create(NPC_NAME);
	NPC_Spawn(g_Npc);
	printf("GM-NPC %d connected=%d", g_Npc, IsPlayerConnected(g_Npc));
	SetTimer("Gm_Login", 1500, false);
}

forward Gm_Login();
public Gm_Login()
{
	// The same path an in-game "/rcon flute_setup" takes: it must not move the link to another site.
	SetPlayerAdmin(g_Npc, true);
	SendRconCommand("flute_setup https://evil.example flute_srv_111111111111111111111111111111111111111111111111");
	SetPlayerAdmin(g_Npc, false);
	printf("GM-LOGIN %d", FluteLink_PlayerLoggedIn(g_Npc));
	SetTimer("Gm_Step", 3500, true);
}

Cmd(const text[])
{
	CallRemoteFunction("OnPlayerCommandText", "is", g_Npc, text);
}

Dialog(response, listitem)
{
	CallRemoteFunction("OnDialogResponse", "iiiis", g_Npc, 32700, response, listitem, " ");
}

forward Gm_Step();
public Gm_Step()
{
	switch (++g_Step)
	{
		case 1:
		{
			FluteLink_SendEvent(g_Npc, "test.custom", "{\"x\":\"\xEF;\xF0;\xE8;\xE2;\xE5;\xF2;\"}");
			FluteLink_ReportSanction(NPC_NAME, "ban", true, "cheat", 600, INVALID_PLAYER_ID, "testadmin");
			Cmd("/link PENDCODE");
		}
		case 2: Cmd("/sitebalance");
		case 3: Cmd("/site");
		case 4: Dialog(1, 1);
		case 5: Dialog(1, 15);
		case 6: Dialog(1, 0);
		case 7: Dialog(1, 0);
		case 8: Dialog(1, 0);
		case 9: Dialog(1, 1);
		case 10: Dialog(1, 0);
		case 11: Dialog(1, 15);
		case 12: Dialog(1, 1);
		case 13: Cmd("/sitesettings");
		case 14: Dialog(1, 0);
		case 15:
		{
			CallRemoteFunction("OnPlayerWeaponShot", "iiiifff", g_Npc, 24, 1, g_Npc + 1, 0.0, 0.0, 0.0);
			CallRemoteFunction("OnPlayerWeaponShot", "iiiifff", g_Npc, 24, 0, 65535, 0.0, 0.0, 0.0);
			CallRemoteFunction("OnPlayerTakeDamage", "iifii", g_Npc + 1, g_Npc, 46.25, 24, 3);
		}
		case 16: NPC_Kill(g_Npc, INVALID_PLAYER_ID, GM_WEAPON:54);
		case 17: print("GM-STEPS-DONE");
	}
}
