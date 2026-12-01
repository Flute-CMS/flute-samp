// SQLite in scriptfiles/flute_link.db: what must survive a restart. Executed command ids (24 h), acks and events
// the site has not confirmed yet, and the plugin's own bans and chat blocks.

new DB:g_Db;
new g_SentAcks[100], g_SentAckCount, g_SentEventMax, g_SentEventCount;

static stock Sql(const query[])
{
	new DBResult:r = db_query(g_Db, query);
	if (r)
	{
		db_free_result(r);
	}
}

stock SqlEscape(const src[], dest[], maxlen = sizeof dest)
{
	new o = 0;
	for (new i = 0; src[i] != 0 && o < maxlen - 2; i++)
	{
		if (src[i] == '\'')
		{
			dest[o++] = '\'';
		}
		dest[o++] = src[i];
	}
	dest[o] = 0;
}

stock State_Open()
{
	g_Db = db_open(FLUTE_DB);
	Sql("CREATE TABLE IF NOT EXISTS done (id INTEGER PRIMARY KEY, at INTEGER NOT NULL)");
	Sql("CREATE TABLE IF NOT EXISTS acks (id INTEGER PRIMARY KEY, body TEXT NOT NULL)");
	Sql("CREATE TABLE IF NOT EXISTS events (seq INTEGER PRIMARY KEY AUTOINCREMENT, body TEXT NOT NULL)");
	Sql("CREATE TABLE IF NOT EXISTS sanctions (ident TEXT NOT NULL, kind TEXT NOT NULL, until INTEGER NOT NULL, reason TEXT NOT NULL, PRIMARY KEY (ident, kind))");
	State_Purge();
}

stock State_Begin()
{
	Sql("BEGIN");
}

stock State_Commit()
{
	Sql("COMMIT");
}

stock State_Close()
{
	db_close(g_Db);
}

stock State_Purge()
{
	new q[96];
	format(q, sizeof q, "DELETE FROM done WHERE at < %d", gettime() - 86400);
	Sql(q);
}

stock bool:State_IsDone(id)
{
	new q[64];
	format(q, sizeof q, "SELECT 1 FROM done WHERE id = %d", id);
	new DBResult:r = db_query(g_Db, q), bool:found = false;
	if (r)
	{
		found = db_num_rows(r) > 0;
		db_free_result(r);
	}
	return found;
}

stock State_MarkDone(id)
{
	new q[96];
	format(q, sizeof q, "INSERT OR REPLACE INTO done (id, at) VALUES (%d, %d)", id, gettime());
	Sql(q);
}

// One ack per command id: a newer outcome replaces an unsent older one.
stock State_QueueAck(id, const claim[], status, const reason[] = "", retryIn = 0)
{
	new body[256], pos = 0, q[400];
	J_Raw(body, pos, "{");
	J_Key(body, pos, "id");
	J_Int(body, pos, id);
	J_Key(body, pos, "claim_token");
	J_Str(body, pos, claim);
	J_Key(body, pos, "status");
	J_Str(body, pos, status == ACK_DONE ? ("done") : status == ACK_DEFERRED ? ("deferred") : ("failed"));
	if (reason[0])
	{
		J_Key(body, pos, "reason");
		J_Str(body, pos, reason);
	}
	if (retryIn > 0)
	{
		J_Key(body, pos, "retry_in");
		J_Int(body, pos, retryIn);
	}
	J_Raw(body, pos, "}");
	SqlEscape(body, body);
	format(q, sizeof q, "INSERT OR REPLACE INTO acks (id, body) VALUES (%d, '%s')", id, body);
	Sql(q);
}

// Appends up to 100 queued acks as JSON array items; remembers which ones went out.
stock State_AppendAcks(buf[], &pos, maxlen = sizeof buf)
{
	new DBResult:r = db_query(g_Db, "SELECT id, body FROM acks ORDER BY id LIMIT 100"), body[256];
	g_SentAckCount = 0;
	if (!r)
	{
		return 0;
	}
	for (new i = 0, n = db_num_rows(r); i < n; i++, db_next_row(r))
	{
		db_get_field(r, 1, body);
		if (g_SentAckCount > 0)
		{
			J_Raw(buf, pos, ",", maxlen);
		}
		J_Raw(buf, pos, body, maxlen);
		g_SentAcks[g_SentAckCount++] = db_get_field_int(r, 0);
	}
	db_free_result(r);
	return g_SentAckCount;
}

stock State_ConfirmAcks()
{
	new q[64];
	for (new i = 0; i < g_SentAckCount; i++)
	{
		format(q, sizeof q, "DELETE FROM acks WHERE id = %d", g_SentAcks[i]);
		Sql(q);
	}
	g_SentAckCount = 0;
}

stock State_CountAcks()
{
	new DBResult:r = db_query(g_Db, "SELECT COUNT(*) FROM acks"), n = 0;
	if (r)
	{
		n = db_get_field_int(r, 0);
		db_free_result(r);
	}
	return n;
}

stock State_QueueEvent(const json[])
{
	new q[EVENT_MAX * 2 + 64], escaped[EVENT_MAX * 2];
	SqlEscape(json, escaped);
	format(q, sizeof q, "INSERT INTO events (body) VALUES ('%s')", escaped);
	Sql(q);
}

stock State_CountEvents()
{
	new DBResult:r = db_query(g_Db, "SELECT COUNT(*) FROM events"), n = 0;
	if (r)
	{
		n = db_get_field_int(r, 0);
		db_free_result(r);
	}
	return n;
}

// Appends up to limit queued events, oldest first; State_ConfirmEvents drops exactly those.
stock State_AppendEvents(buf[], &pos, limit, maxlen = sizeof buf)
{
	new q[80], body[EVENT_MAX];
	format(q, sizeof q, "SELECT seq, body FROM events ORDER BY seq LIMIT %d", limit);
	new DBResult:r = db_query(g_Db, q);
	g_SentEventCount = 0;
	if (!r)
	{
		return 0;
	}
	for (new i = 0, n = db_num_rows(r); i < n; i++, db_next_row(r))
	{
		if (pos + EVENT_MAX + 8 >= maxlen)
		{
			break;
		}
		db_get_field(r, 1, body);
		if (g_SentEventCount > 0)
		{
			J_Raw(buf, pos, ",", maxlen);
		}
		J_Raw(buf, pos, body, maxlen);
		g_SentEventMax = db_get_field_int(r, 0);
		g_SentEventCount++;
	}
	db_free_result(r);
	return g_SentEventCount;
}

stock State_ConfirmEvents()
{
	if (g_SentEventCount > 0)
	{
		new q[64];
		format(q, sizeof q, "DELETE FROM events WHERE seq <= %d", g_SentEventMax);
		Sql(q);
	}
	g_SentEventCount = 0;
}

// until: unix seconds, 0 = permanent.
stock State_SetSanction(const ident[], const kind[], until, const reason[])
{
	new q[512], i[IDENT_LEN * 2], r[300];
	SqlEscape(ident, i);
	SqlEscape(reason, r);
	format(q, sizeof q, "INSERT OR REPLACE INTO sanctions (ident, kind, until, reason) VALUES ('%s', '%s', %d, '%s')", i, kind, until, r);
	Sql(q);
}

stock State_ClearSanction(const ident[], const kind[])
{
	new q[256], i[IDENT_LEN * 2];
	SqlEscape(ident, i);
	format(q, sizeof q, "DELETE FROM sanctions WHERE ident = '%s' AND kind = '%s'", i, kind);
	Sql(q);
}

// True while the sanction is in force; an expired one is removed.
stock bool:State_GetSanction(const ident[], const kind[], &until, reason[], maxlen = sizeof reason)
{
	new q[256], i[IDENT_LEN * 2], bool:active = false;
	SqlEscape(ident, i);
	format(q, sizeof q, "SELECT until, reason FROM sanctions WHERE ident = '%s' AND kind = '%s'", i, kind);
	new DBResult:r = db_query(g_Db, q);
	if (r)
	{
		if (db_num_rows(r) > 0)
		{
			until = db_get_field_int(r, 0);
			db_get_field(r, 1, reason, maxlen);
			active = (until == 0 || until > gettime());
		}
		db_free_result(r);
	}
	if (!active)
	{
		State_ClearSanction(ident, kind);
	}
	return active;
}
