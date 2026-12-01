// Every request to the site: signing (protocol 1.2), signed answers (1.5), the envelope, and one slot per request
// so the answer finds its context. pawn-requests hands back only the status and the body: no Retry-After, no
// X-Flute-Restarting, so a 503 that is not JSON is taken for a restart and sent again as is (the same body, a fresh
// timestamp and nonce), and a 429 waits a minute.

#define REQ_SLOTS (32)

enum
{
	RK_FREE,
	RK_SYNC,
	RK_LINK,
	RK_LOGIN,
	RK_BALANCE,
	RK_MENU,
	RK_MENU_ACTION
}

new Request:g_ReqId[REQ_SLOTS], g_ReqKind[REQ_SLOTS], g_ReqPlayer[REQ_SLOTS], g_ReqTries[REQ_SLOTS];
new E_HTTP_METHOD:g_ReqMethod[REQ_SLOTS], g_ReqPath[REQ_SLOTS][320], g_ReqBody[REQ_SLOTS][SMALL_BODY];
new g_ReqNonce[REQ_SLOTS][40], g_ReqExtra[REQ_SLOTS][136];
new g_SyncBody[BODY_MAX], g_SyncLen;
static s_LastTsSec, s_LastTsMs, s_NonceSeq;

static stock NextTimestamp(out[], maxlen = sizeof out)
{
	new sec = gettime(), ms = GetTickCount() % 1000;
	if (ms < 0)
	{
		ms += 1000;
	}
	if (sec < s_LastTsSec || (sec == s_LastTsSec && ms <= s_LastTsMs))
	{
		sec = s_LastTsSec;
		ms = s_LastTsMs + 1;
		if (ms >= 1000)
		{
			sec++;
			ms = 0;
		}
	}
	s_LastTsSec = sec;
	s_LastTsMs = ms;
	format(out, maxlen, "%d%03d", sec, ms);
}

stock RandomToken(out[], len)
{
	static const chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
	for (new i = 0; i < len; i++)
	{
		out[i] = chars[random(sizeof chars - 1)];
	}
	out[len] = 0;
}

stock Http_Send(kind, playerid, E_HTTP_METHOD:method, const path[], const body[] = "", const extra[] = "")
{
	new slot = -1;
	for (new i = 0; i < REQ_SLOTS; i++)
	{
		if (g_ReqKind[i] == RK_FREE)
		{
			slot = i;
			break;
		}
	}
	if (slot < 0)
	{
		print("[Flute] Too many requests in flight; dropping one.");
		return -1;
	}
	g_ReqKind[slot] = kind;
	g_ReqPlayer[slot] = playerid;
	g_ReqTries[slot] = 0;
	g_ReqMethod[slot] = method;
	format(g_ReqPath[slot], 320, "%s/api/v1/link%s", g_Prefix, path);
	format(g_ReqExtra[slot], 136, "%s", extra);
	if (kind != RK_SYNC)
	{
		format(g_ReqBody[slot], SMALL_BODY, "%s", body);
	}
	Http_Dispatch(slot);
	return slot;
}

stock Http_Dispatch(slot)
{
	switch (g_ReqKind[slot])
	{
		case RK_SYNC: Http_Fire(slot, g_SyncBody, g_SyncLen);
		default: Http_Fire(slot, g_ReqBody[slot], strlen(g_ReqBody[slot]));
	}
}

static stock Http_Fire(slot, body[], bodyLen)
{
	new ts[24], sig[72], Headers:headers, method[8];
	format(method, sizeof method, g_ReqMethod[slot] == HTTP_METHOD_GET ? ("GET") : ("POST"));
	s_NonceSeq++;
	RandomToken(g_ReqNonce[slot], 24);
	format(g_ReqNonce[slot], 40, "%s%x", g_ReqNonce[slot], s_NonceSeq);
	// The token never travels: the key id names the server without revealing the token or the key answers are signed with.
	NextTimestamp(ts);
	RequestSignature(g_Key, ts, method, g_ReqPath[slot], body, bodyLen, sig, g_ReqNonce[slot]);
	headers = RequestHeaders("X-Flute-Key", g_KeyId, "X-Flute-Timestamp", ts, "X-Flute-Signature", sig, "X-Flute-Nonce", g_ReqNonce[slot]);
	g_ReqId[slot] = Request(g_Client, g_ReqPath[slot], g_ReqMethod[slot], "FL_OnResponse", body, headers);
	if (!IsValidRequest(g_ReqId[slot]))
	{
		g_ReqId[slot] = Request:-1;
		SetTimerEx("FL_DispatchFailed", 0, false, "i", slot);
	}
}

forward FL_DispatchFailed(slot);
public FL_DispatchFailed(slot)
{
	Http_Finish(slot, 0, "network", "pawn-requests refused the request");
}

forward FL_Retry(slot);
public FL_Retry(slot)
{
	if (g_ReqKind[slot] != RK_FREE)
	{
		Http_Dispatch(slot);
	}
}

static stock Http_FindSlot(Request:id)
{
	for (new i = 0; i < REQ_SLOTS; i++)
	{
		if (g_ReqKind[i] != RK_FREE && g_ReqId[i] == id)
		{
			return i;
		}
	}
	return -1;
}

stock Http_ForgetPlayer(playerid)
{
	for (new i = 0; i < REQ_SLOTS; i++)
	{
		if (g_ReqKind[i] != RK_FREE && g_ReqPlayer[i] == playerid)
		{
			g_ReqPlayer[i] = INVALID_PLAYER_ID;
		}
	}
}

stock Http_Busy(kind)
{
	for (new i = 0; i < REQ_SLOTS; i++)
	{
		if (g_ReqKind[i] == kind)
		{
			return true;
		}
	}
	return false;
}

forward FL_OnResponse(Request:id, E_HTTP_STATUS:status, data[], dataLen);
public FL_OnResponse(Request:id, E_HTTP_STATUS:status, data[], dataLen)
{
	new slot = Http_FindSlot(id);
	if (slot >= 0)
	{
		Http_Answer(slot, _:status, data);
	}
	return 1;
}

public OnRequestFailure(Request:id, errorCode, errorMessage[], len)
{
	new slot = Http_FindSlot(id);
	if (slot >= 0)
	{
		Http_Finish(slot, 0, "network", errorMessage);
	}
	return 1;
}

static stock Http_Answer(slot, status, const data[])
{
	new Node:outer, Node:envelope, sig[80], mine[72];
	if (status == 503 && (data[0] != '{' || JsonParse(data, envelope) != 0))
	{
		if (++g_ReqTries[slot] <= 3)
		{
			SetTimerEx("FL_Retry", 1000, false, "i", slot);
			return;
		}
		Http_Finish(slot, 503, "restarting", "the site is restarting");
		return;
	}
	if (JsonParse(data, outer) != 0 || JsonGetString(outer, "signed", g_Answer) != 0 || JsonGetString(outer, "signature", sig) != 0)
	{
		if (status == 401)
		{
			Http_Finish(slot, 401, "unauthorized", "the site did not accept the key: reset the token in the admin panel and run flute_setup again");
		}
		else
		{
			Http_Finish(slot, 0, "unsigned", "the answer is not signed: it did not come from the site, nothing from it was run");
		}
		return;
	}
	AnswerSignature(g_Key, g_ReqNonce[slot], status, g_Answer, -1, mine);
	if (!SameString(mine, sig) || JsonParse(g_Answer, envelope) != 0)
	{
		Http_Finish(slot, 0, "bad_signature", "the answer's signature is wrong: someone between the server and the site changed it");
		return;
	}

	if (status >= 200 && status < 300)
	{
		new Node:payload;
		JsonChild(_:envelope, "data", payload);
		Http_Done(slot, _:payload);
		return;
	}
	new Node:errors, Node:first, code[48] = "http_error", message[256];
	if (JsonGetArray(envelope, "errors", errors) == 0 && JsonArrayObject(errors, 0, first) == 0)
	{
		JsonGetString(first, "code", code);
		JsonGetString(first, "message", message);
	}
	Http_Finish(slot, status, code, message);
}

stock Http_Free(slot)
{
	g_ReqKind[slot] = RK_FREE;
	g_ReqId[slot] = Request:-1;
}

// Success: kind handler gets the envelope's data node (untagged).
static stock Http_Done(slot, payload)
{
	new kind = g_ReqKind[slot];
	switch (kind)
	{
		case RK_SYNC: Sync_OnAnswer(payload);
		default: Account_OnAnswer(slot, payload);
	}
	Http_Free(slot);
}

// Failure of any kind. status 0 = no HTTP answer (network, unsigned, bad signature).
stock Http_Finish(slot, status, const code[], const message[])
{
	new kind = g_ReqKind[slot];
	if (kind == RK_FREE)
	{
		return;
	}
	if (kind == RK_SYNC)
	{
		if (status)
		{
			format(g_LastError, sizeof g_LastError, "%d %s: %s", status, code, message);
		}
		else
		{
			format(g_LastError, sizeof g_LastError, "%s: %s", code, message);
		}
		printf("[Flute] Sync failed: %s", g_LastError);
		Sync_OnFailure(status);
	}
	else
	{
		Account_OnError(slot, status, code, message);
	}
	Http_Free(slot);
}
