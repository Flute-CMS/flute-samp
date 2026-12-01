// POST /link/sync (protocol 3): one request in flight, the next one timed by the site's next_sync.

// g_RetryAt: while a 429 or a failure wait runs, new events do not pull the next sync forward.
new g_SyncTimer = -1, g_Backoff, g_RetryAt, g_LastFullAt, bool:g_SentFull, bool:g_Connected;

stock Sync_Schedule(seconds)
{
	if (g_SyncTimer != -1)
	{
		KillTimer(g_SyncTimer);
	}
	g_SyncTimer = SetTimer("FL_Sync", seconds * 1000, false);
}

stock Sync_Soon()
{
	if (!Http_Busy(RK_SYNC) && gettime() >= g_RetryAt)
	{
		Sync_Schedule(1);
	}
}

forward FL_Sync();
public FL_Sync()
{
	g_SyncTimer = -1;
	if (!g_Configured)
	{
		return;
	}
	if (Http_Busy(RK_SYNC))
	{
		return;
	}
	Sync_Build();
	if (g_JsonOverflow)
	{
		g_JsonOverflow = false;
		print("[Flute] The sync body did not fit; retrying with fewer items.");
		Sync_Schedule(10);
		return;
	}
	Http_Send(RK_SYNC, INVALID_PLAYER_ID, HTTP_METHOD_POST, "/sync");
}

static stock J_Console(buf[], &pos, const key[], const cvar[], maxlen = sizeof buf)
{
	new value[128];
	GetConsoleVarAsString(cvar, value, sizeof value);
	J_Key(buf, pos, key, maxlen);
	J_Str(buf, pos, value, maxlen);
}

static stock J_Actions(buf[], &pos, maxlen = sizeof buf)
{
	static const native_actions[][] =
	{
		"player.kick", "message.player", "message.broadcast", "message.title", "notify.player", "menu.refresh",
		"ban.apply", "ban.lift", "comms.gag", "comms.unblock"
	};
	J_Raw(buf, pos, "[", maxlen);
	if (g_AllowRaw)
	{
		J_Raw(buf, pos, "\"raw\",", maxlen);
	}
	for (new i = 0; i < sizeof native_actions; i++)
	{
		J_Str(buf, pos, native_actions[i], maxlen);
		J_Raw(buf, pos, ",", maxlen);
	}
	for (new i = 0; i < g_ModActionCount; i++)
	{
		if (!IsNativeAction(g_ModActions[i]))
		{
			J_Str(buf, pos, g_ModActions[i], maxlen);
			J_Raw(buf, pos, ",", maxlen);
		}
	}
	buf[--pos] = 0;
	J_Raw(buf, pos, "]", maxlen);
}

stock Platform_Software(out[], maxlen = sizeof out)
{
	if (g_Software[0])
	{
		format(out, maxlen, "%s", g_Software);
		return;
	}
	new version[64];
	GetConsoleVarAsString("version", version, sizeof version);
	if (strfind(version, "omp", true) == 0 || strfind(version, "open.mp", true) == 0)
	{
		format(out, maxlen, "open.mp %s", version[strfind(version, " ") + 1]);
	}
	else
	{
		format(out, maxlen, "SA-MP %s", version);
	}
}

static stock Sync_Build()
{
	new pos = 0, software[64];
	g_JsonOverflow = false;
	Platform_Software(software);
	J_Raw(g_SyncBody, pos, "{\"platform\":{");
	J_Key(g_SyncBody, pos, "game");
	J_Str(g_SyncBody, pos, "samp");
	J_Key(g_SyncBody, pos, "software");
	J_Str(g_SyncBody, pos, software);
	J_Key(g_SyncBody, pos, "plugin");
	J_Str(g_SyncBody, pos, FLUTE_PLUGIN);
	J_Key(g_SyncBody, pos, "auth_mode");
	J_Str(g_SyncBody, pos, "offline");
	J_Key(g_SyncBody, pos, "login_integration");
	J_Bool(g_SyncBody, pos, g_ModLogin);
	J_Key(g_SyncBody, pos, "capabilities");
	J_Raw(g_SyncBody, pos, "{\"actions\":");
	J_Actions(g_SyncBody, pos);
	J_Raw(g_SyncBody, pos, ",\"link\":true,\"menu\":{\"images\":false,\"descriptions\":false,\"html\":false,\"qr\":false,\"colors\":true,\"input\":false,\"max_items_per_page\":15,\"max_title_len\":32}}}");
	J_Key(g_SyncBody, pos, "max_commands");
	J_Int(g_SyncBody, pos, MAX_COMMANDS_PER_SYNC);
	J_Key(g_SyncBody, pos, "uptime");
	J_Int(g_SyncBody, pos, gettime() - g_BootTime);
	J_Key(g_SyncBody, pos, "max_players");
	J_Int(g_SyncBody, pos, GetMaxPlayers());
	J_Key(g_SyncBody, pos, "metrics");
	J_Raw(g_SyncBody, pos, "{");
	J_Key(g_SyncBody, pos, "tps");
	J_Int(g_SyncBody, pos, GetServerTickRate());
	J_Console(g_SyncBody, pos, "hostname", "hostname");
	J_Console(g_SyncBody, pos, "version", "version");
	J_Console(g_SyncBody, pos, "map", "mapname");
	J_Raw(g_SyncBody, pos, "}");

	for (new i = 0; i < MAX_PLAYERS; i++)
	{
		if (IsPlayerConnected(i) && g_Nick[i][0])
		{
			new bool:valid = Player_Refresh(i);
			if (valid && !g_Reported[i] && Player_ShouldReport(i))
			{
				Player_Report(i);
			}
		}
	}
	g_SentFull = g_PlayersDirty || gettime() - g_LastFullAt >= 60;
	J_Key(g_SyncBody, pos, "full");
	J_Bool(g_SyncBody, pos, g_SentFull);
	if (g_SentFull)
	{
		g_PlayersDirty = false;
		J_Key(g_SyncBody, pos, "players");
		J_Raw(g_SyncBody, pos, "[");
		for (new i = 0, first = 1; i < MAX_PLAYERS; i++)
		{
			if (!g_Reported[i] || !IsPlayerConnected(i))
			{
				continue;
			}
			if (!first)
			{
				J_Raw(g_SyncBody, pos, ",");
			}
			first = 0;
			J_Raw(g_SyncBody, pos, "{\"identity\":");
			J_Identity(g_SyncBody, pos, g_Ident[i]);
			J_Key(g_SyncBody, pos, "name");
			J_Str(g_SyncBody, pos, g_Nick[i]);
			J_Key(g_SyncBody, pos, "ping");
			J_Int(g_SyncBody, pos, GetPlayerPing(i));
			J_Raw(g_SyncBody, pos, ",\"stats\":{");
			J_Key(g_SyncBody, pos, "kills");
			J_Int(g_SyncBody, pos, g_Kills[i]);
			J_Key(g_SyncBody, pos, "deaths");
			J_Int(g_SyncBody, pos, g_Deaths[i]);
			J_Key(g_SyncBody, pos, "score");
			J_Int(g_SyncBody, pos, GetPlayerScore(i));
			J_Key(g_SyncBody, pos, "connected_seconds");
			J_Int(g_SyncBody, pos, gettime() - g_JoinedAt[i]);
			J_Raw(g_SyncBody, pos, "}}");
		}
		J_Raw(g_SyncBody, pos, "]");
	}
	J_Key(g_SyncBody, pos, "acks");
	J_Raw(g_SyncBody, pos, "[");
	State_AppendAcks(g_SyncBody, pos);
	J_Raw(g_SyncBody, pos, "]");
	J_Key(g_SyncBody, pos, "events");
	J_Raw(g_SyncBody, pos, "[");
	State_AppendEvents(g_SyncBody, pos, 100);
	J_Raw(g_SyncBody, pos, "]}");
	g_SyncLen = pos;
}

stock Sync_OnAnswer(payload)
{
	new Node:events, accepted, duplicates, Node:rejected, rejectedCount, version[64], bool:enabled = true, next = 10;
	if (!g_Connected)
	{
		g_Connected = true;
		JsonGetInt(Node:payload, "server_id", g_ServerId);
		printf("[Flute] Connected to %s (server #%d).", g_Url, g_ServerId);
	}
	JsonGetInt(Node:payload, "server_id", g_ServerId);
	JsonGetInt(Node:payload, "next_sync", next);
	JsonGetBool(Node:payload, "menu_enabled", enabled);
	g_MenuEnabled = enabled;
	if (JsonGetString(Node:payload, "menu_version", version) == 0 && strcmp(version, g_MenuVersion))
	{
		format(g_MenuVersion, sizeof g_MenuVersion, "%s", version);
		Menu_DropAll();
	}

	State_ConfirmAcks();
	if (g_SentEventCount > 0)
	{
		if (JsonChild(payload, "events", events) != 0)
		{
			State_ConfirmEvents();
		}
		else
		{
			JsonGetInt(events, "accepted", accepted);
			JsonGetInt(events, "duplicates", duplicates);
			if (JsonGetArray(events, "rejected", rejected) == 0)
			{
				JsonArrayLength(rejected, rejectedCount);
			}
			if (accepted + duplicates + rejectedCount == g_SentEventCount)
			{
				State_ConfirmEvents();
			}
			else
			{
				printf("[Flute] The site counted %d of %d events; keeping them to send again.", accepted + duplicates + rejectedCount, g_SentEventCount);
				g_SentEventCount = 0;
			}
		}
	}
	if (g_SentFull)
	{
		g_LastFullAt = gettime();
	}
	g_LastSyncAt = gettime();
	g_LastError[0] = 0;
	g_Backoff = 0;
	g_RetryAt = 0;

	Commands_Receive(payload);

	if (next < 2)
	{
		next = 2;
	}
	if (next > 120)
	{
		next = 120;
	}
	if (State_CountEvents() > 0 || State_CountAcks() > 0)
	{
		next = 2;
	}
	Sync_Schedule(next);
}

stock Sync_OnFailure(status)
{
	g_SentAckCount = 0;
	g_SentEventCount = 0;
	if (g_SentFull)
	{
		g_PlayersDirty = true;
	}
	if (status == 429)
	{
		g_RetryAt = gettime() + 60;
		Sync_Schedule(60);
		return;
	}
	if (status == 401)
	{
		print("[Flute] The site rejected the key: check the token, or reset it in the admin panel and run flute_setup again.");
	}
	new wait = 5;
	for (new i = 0; i < g_Backoff && wait < 120; i++)
	{
		wait *= 2;
	}
	if (wait > 120)
	{
		wait = 120;
	}
	g_Backoff++;
	g_RetryAt = gettime() + wait;
	Sync_Schedule(wait);
}
