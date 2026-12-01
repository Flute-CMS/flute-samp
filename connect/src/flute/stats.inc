// player.stats (protocol 6.3): what a reported player did since the last cut, counted in memory.

enum
{
	STAT_SHOTS,
	STAT_HITS,
	STAT_DAMAGE,
	STAT_SUICIDES,
	STAT_TEAMKILLS,
	STAT_NPCS,
	STAT_COUNT
}

static const STAT_WORDS[STAT_COUNT][] = {"shots", "hits", "damage", "suicides", "teamkills", "npcs"};

#define STAT_MAX (999999999)

new g_Stats[MAX_PLAYERS][STAT_COUNT];

stock Stats_Add(playerid, stat, amount = 1)
{
	if (!g_ReportStats || playerid < 0 || playerid >= MAX_PLAYERS || !g_Reported[playerid] || amount < 1)
	{
		return;
	}
	g_Stats[playerid][stat] = amount >= STAT_MAX - g_Stats[playerid][stat] ? STAT_MAX : g_Stats[playerid][stat] + amount;
}

stock Stats_Reset(playerid)
{
	for (new i = 0; i < STAT_COUNT; i++)
	{
		g_Stats[playerid][i] = 0;
	}
}

// The queued event keeps its id in SQLite until the site confirms it, so a resent batch adds once.
stock Stats_Cut(playerid)
{
	new data[256], pos = 0, bool:any = false;
	J_Raw(data, pos, "{\"counters\":{");
	for (new i = 0; i < STAT_COUNT; i++)
	{
		if (g_Stats[playerid][i] > 0)
		{
			J_Key(data, pos, STAT_WORDS[i]);
			J_Int(data, pos, g_Stats[playerid][i]);
			any = true;
		}
	}
	J_Raw(data, pos, "}}");
	if (any && g_Reported[playerid])
	{
		Event_Queue("player.stats", g_Ident[playerid], g_Nick[playerid], data);
	}
	Stats_Reset(playerid);
}

stock Stats_CutAll()
{
	State_Begin();
	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		Stats_Cut(i);
	}
	State_Commit();
}

// While the site is unreachable the deltas add up here instead of filling the queue with small events.
forward FL_StatsCut();
public FL_StatsCut()
{
	if (g_Configured && g_Backoff == 0)
	{
		Stats_CutAll();
	}
}

stock Stats_OnDeath(playerid, killerid)
{
	if (killerid == INVALID_PLAYER_ID || killerid == playerid)
	{
		Stats_Add(playerid, STAT_SUICIDES);
		return;
	}
	if (killerid < 0 || killerid >= MAX_PLAYERS)
	{
		return;
	}
	if (!g_Reported[playerid])
	{
		if (IsPlayerNPC(playerid))
		{
			Stats_Add(killerid, STAT_NPCS);
		}
		return;
	}
	new team = GetPlayerTeam(killerid);
	if (team != NO_TEAM && team == GetPlayerTeam(playerid))
	{
		Stats_Add(killerid, STAT_TEAMKILLS);
	}
}

stock Stats_OnShot(playerid, hittype, hitid)
{
	Stats_Add(playerid, STAT_SHOTS);
	if (hittype == 1 && hitid != playerid)
	{
		Stats_Add(playerid, STAT_HITS);
	}
}

// amount is the victim client's word: capped so a forged value cannot overflow floatround.
stock Stats_OnDamage(playerid, issuerid, Float:amount)
{
	if (issuerid != playerid && amount > 0.0)
	{
		Stats_Add(issuerid, STAT_DAMAGE, floatround(amount > 100000.0 ? 100000.0 : amount));
	}
}
