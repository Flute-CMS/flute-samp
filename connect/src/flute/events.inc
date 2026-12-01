// Events for the site (protocol 6), buffered in SQLite until a sync answer confirms them.

// ident and name in the server's code page ("" = none); data is a JSON object, ASCII only. false = not queued.
stock bool:Event_Queue(const type[], const ident[], const name[], const data[])
{
	new json[EVENT_MAX], pos = 0, id[24];
	format(id, sizeof id, "%x-%d", g_BootTime, ++g_EventSeq);
	J_Raw(json, pos, "{");
	J_Key(json, pos, "type");
	J_Str(json, pos, type);
	J_Key(json, pos, "id");
	J_Str(json, pos, id);
	J_Key(json, pos, "at");
	J_Int(json, pos, gettime());
	if (ident[0])
	{
		J_Key(json, pos, "identity");
		J_Identity(json, pos, ident);
	}
	if (name[0])
	{
		J_Key(json, pos, "name");
		J_Str(json, pos, name);
	}
	J_Key(json, pos, "data");
	J_Raw(json, pos, data[0] ? data : ("{}"));
	J_Raw(json, pos, "}");
	if (g_JsonOverflow)
	{
		g_JsonOverflow = false;
		printf("[Flute] Event %s is over %d bytes, not sent.", type, EVENT_MAX);
		return false;
	}
	State_QueueEvent(json);
	return true;
}

static const HIT_GROUPS[][] = {"", "", "", "chest", "stomach", "left_arm", "right_arm", "left_leg", "right_leg", "head"};

// The client reports its own death, so killer and weapon are the victim's word.
stock Event_Death(playerid, killerid, reason)
{
	new data[512], pos = 0, weapon[32];
	if (reason >= 0 && reason <= 46)
	{
		GetWeaponName(FL_WEAPON:reason, weapon, sizeof weapon);
	}
	new bool:recentHit = g_HitBy[playerid] == killerid && GetTickCount() - g_HitAt[playerid] < 2000;
	J_Raw(data, pos, "{");
	if (killerid != INVALID_PLAYER_ID && killerid != playerid && g_Reported[killerid])
	{
		J_Key(data, pos, "attacker");
		J_Identity(data, pos, g_Ident[killerid]);
		J_Key(data, pos, "attacker_name");
		J_Str(data, pos, g_Nick[killerid]);
	}
	J_Key(data, pos, "weapon");
	J_Str(data, pos, weapon);
	J_Key(data, pos, "headshot");
	J_Bool(data, pos, recentHit && g_HitPart[playerid] == 9);
	if (recentHit && g_HitPart[playerid] >= 3 && g_HitPart[playerid] <= 9)
	{
		J_Key(data, pos, "hitgroup");
		J_Str(data, pos, HIT_GROUPS[g_HitPart[playerid]]);
	}
	J_Raw(data, pos, "}");
	Event_Queue("player.death", g_Ident[playerid], g_Nick[playerid], data);
}
