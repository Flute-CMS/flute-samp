// Commands from the sync answer (protocol 4): at-least-once delivery, so every id that ran is remembered for
// 24 h and a repeat is answered done without running again.

#define DELAY_SLOTS (32)
#define RUN_SLOTS (32)
#define RUN_LIMIT_SECONDS (240)

new g_DelayNode[DELAY_SLOTS], g_DelayId[DELAY_SLOTS], g_DelayClaim[DELAY_SLOTS][72];
new g_RunId[RUN_SLOTS], g_RunClaim[RUN_SLOTS][72], g_RunAt[RUN_SLOTS];
new g_ResStatus, g_ResReason[64], g_ResRetry;

stock Result(status, const reason[] = "", retryIn = 0)
{
	g_ResStatus = status;
	format(g_ResReason, sizeof g_ResReason, "%s", reason);
	g_ResRetry = retryIn;
}

stock Commands_Receive(payload)
{
	new Node:list, count;
	if (JsonGetArray(Node:payload, "commands", list) != 0)
	{
		return;
	}
	JsonArrayLength(list, count);
	for (new i = 0; i < count; i++)
	{
		new Node:command;
		if (JsonArrayObject(list, i, command) == 0)
		{
			Command_Take(_:command);
		}
	}
}

static stock FindSlot(const ids[], size, id)
{
	for (new i = 0; i < size; i++)
	{
		if (ids[i] == id)
		{
			return i;
		}
	}
	return -1;
}

static stock bool:IsExpired(command)
{
	new expires[48];
	if (JsonGetString(Node:command, "expires_at", expires) != 0 || !expires[0])
	{
		return false;
	}
	new at = ParseIso8601(expires);
	return at >= 0 && gettime() > at;
}

static stock Command_Take(command)
{
	new id, claim[72], delaySec, slot;
	JsonGetInt(Node:command, "id", id);
	JsonGetString(Node:command, "claim_token", claim);
	JsonGetInt(Node:command, "delay", delaySec);
	if (id <= 0)
	{
		return;
	}
	if (State_IsDone(id))
	{
		State_QueueAck(id, claim, ACK_DONE);
		return;
	}
	if ((slot = FindSlot(g_RunId, RUN_SLOTS, id)) >= 0)
	{
		format(g_RunClaim[slot], 72, "%s", claim);
		return;
	}
	if ((slot = FindSlot(g_DelayId, DELAY_SLOTS, id)) >= 0)
	{
		format(g_DelayClaim[slot], 72, "%s", claim);
		return;
	}
	if (IsExpired(command))
	{
		State_QueueAck(id, claim, ACK_FAILED, "expired");
		return;
	}
	if (delaySec > 0)
	{
		if ((slot = FindSlot(g_DelayId, DELAY_SLOTS, 0)) < 0)
		{
			State_QueueAck(id, claim, ACK_DEFERRED, "busy", delaySec);
			return;
		}
		JsonToggleGC(Node:command, false);
		g_DelayNode[slot] = command;
		g_DelayId[slot] = id;
		format(g_DelayClaim[slot], 72, "%s", claim);
		SetTimerEx("FL_RunDelayed", delaySec * 1000, false, "ii", slot, id);
		return;
	}
	Command_Run(command, id, claim);
}

forward FL_RunDelayed(slot, id);
public FL_RunDelayed(slot, id)
{
	if (g_DelayId[slot] != id)
	{
		return;
	}
	new claim[72], command = g_DelayNode[slot];
	format(claim, sizeof claim, "%s", g_DelayClaim[slot]);
	g_DelayId[slot] = 0;
	if (IsExpired(command))
	{
		State_QueueAck(id, claim, ACK_FAILED, "expired");
	}
	else
	{
		Command_Run(command, id, claim);
	}
	JsonCleanup(Node:command);
}

static stock Command_Run(command, id, const claim[])
{
	new kind[16], text[1024], identUtf8[IDENT_LEN * 3], ident[IDENT_LEN], nameUtf8[96], name[MAX_PLAYER_NAME + 1];
	new bool:requireOnline, playerid = INVALID_PLAYER_ID, Node:player, Node:identity;
	JsonGetString(Node:command, "kind", kind);
	JsonGetBool(Node:command, "require_online", requireOnline);
	if (JsonChild(command, "player", player) == 0)
	{
		if (JsonChild(_:player, "identity", identity) == 0 && JsonGetString(identity, "value", identUtf8) == 0)
		{
			Utf8ToLocal(identUtf8, ident);
			playerid = Player_ByIdent(ident);
		}
		if (JsonGetString(player, "name", nameUtf8) == 0)
		{
			Utf8ToLocal(nameUtf8, name);
		}
	}
	if (requireOnline && playerid == INVALID_PLAYER_ID)
	{
		Result(ACK_DEFERRED, "player_offline");
	}
	else if (!strcmp(kind, "raw"))
	{
		JsonGetString(Node:command, "command", text);
		Action_Raw(text);
	}
	else
	{
		new action[64];
		JsonGetString(Node:command, "action", action);
		Action_Run(command, id, action, playerid, ident, name);
	}
	Command_Finish(id, claim, g_ResStatus, g_ResReason, g_ResRetry);
}

stock Command_Finish(id, const claim[], status, const reason[], retryIn)
{
	if (status == ACK_PENDING)
	{
		new slot = FindSlot(g_RunId, RUN_SLOTS, 0);
		if (slot >= 0)
		{
			g_RunId[slot] = id;
			g_RunAt[slot] = gettime();
			format(g_RunClaim[slot], 72, "%s", claim);
		}
		return;
	}
	if (status == ACK_DONE)
	{
		State_MarkDone(id);
	}
	State_QueueAck(id, claim, status, reason, retryIn);
}

// The gamemode reports the outcome of an action it answered FLUTE_PENDING.
stock Command_Complete(id, status, const reason[])
{
	new slot = FindSlot(g_RunId, RUN_SLOTS, id);
	if (slot < 0)
	{
		if (status == ACK_DONE)
		{
			State_MarkDone(id);
		}
		return 0;
	}
	g_RunId[slot] = 0;
	Command_Finish(id, g_RunClaim[slot], status, reason, status == ACK_DEFERRED ? 60 : 0);
	return 1;
}

// A pending action the gamemode never completed goes back to the site before the site's own 5-minute
// reclaim; a late completion still marks the id done so the re-delivery is not run twice.
forward FL_CheckRunning();
public FL_CheckRunning()
{
	for (new i = 0; i < RUN_SLOTS; i++)
	{
		if (g_RunId[i] && gettime() - g_RunAt[i] > RUN_LIMIT_SECONDS)
		{
			printf("[Flute] The gamemode did not complete command #%d in %d s; handing it back to the site.", g_RunId[i], RUN_LIMIT_SECONDS);
			State_QueueAck(g_RunId[i], g_RunClaim[i], ACK_DEFERRED, "pending", 60);
			g_RunId[i] = 0;
		}
	}
	State_Purge();
}

stock Commands_Running()
{
	new n = 0;
	for (new i = 0; i < RUN_SLOTS; i++)
	{
		if (g_RunId[i])
		{
			n++;
		}
	}
	return n;
}
