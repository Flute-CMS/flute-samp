// Runs as the gamemode of a headless open.mp server (tools/test.sh): prints FLUTE-TESTS-PASS or the failures,
// then shuts the server down. Covers the code that does not need a site or a player.
#tryinclude <open.mp>
#if !defined _INC_open_mp
	#include <a_samp>
#endif
#include <flute/pure>
#include <flute/text>
#include <flute/report>
#include <flute_link>

new g_Failed, g_Total;

CheckStr(const name[], const got[], const want[])
{
	g_Total++;
	if (strcmp(got, want) != 0 || (got[0] == 0) != (want[0] == 0))
	{
		g_Failed++;
		printf("FAIL %s\n  got  %s\n  want %s", name, got, want);
	}
}

CheckInt(const name[], got, want)
{
	g_Total++;
	if (got != want)
	{
		g_Failed++;
		printf("FAIL %s: got %d want %d", name, got, want);
	}
}

main() {}

public OnGameModeInit()
{
	TestHashes();
	TestSignatures();
	TestKeyId();
	TestSiteUrl();
	TestRawCommands();
	TestSiteText();
	TestIso();
	TestText();
	TestIdentity();
	TestArgs();
	TestReportLimits();
	TestReportReasons();
	TestReportData();
	if (g_Failed == 0)
	{
		printf("FLUTE-TESTS-PASS %d", g_Total);
	}
	else
	{
		printf("FLUTE-TESTS-FAIL %d of %d", g_Failed, g_Total);
	}
	SendRconCommand("exit");
	return 1;
}

TestHashes()
{
	new hex[65];
	Sha256Hex("", hex);
	CheckStr("sha256 empty", hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	Sha256Hex("abc", hex);
	CheckStr("sha256 abc", hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	Sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", hex);
	CheckStr("sha256 two blocks", hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
	Sha256Hex("{}", hex);
	CheckStr("sha256 {} (protocol bodyHash)", hex, "44136fa355b3678a1146ad16f7e8649e94fb4fc21fe77e8310c060f61caaff8a");
	Sha256Hex("привет", hex);
	CheckStr("sha256 utf-8 bytes", hex, "e58f1e8c55fa105bdd3f40e5037eb0b039b5998d52c05e6cd98878dd2da5cab2");
	new negative[4] = {-48, -65, 0, 0};
	Sha256Hex(negative, hex);
	CheckStr("sha256 masks sign-extended bytes", hex, "34c6fbb62da8ce5c68089f837d44c62e43f0a983c7ca88c3806e44cf482bb935");
	new million[1001];
	for (new i = 0; i < 1000; i++)
	{
		million[i] = 'a';
	}
	Sha256Hex(million, hex);
	CheckStr("sha256 1000 x a", hex, "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");

	HmacSha256Hex("Jefe", "what do ya want for nothing?", hex);
	CheckStr("hmac rfc4231 #2", hex, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
	new key[65];
	for (new i = 0; i < 20; i++)
	{
		key[i] = 0x0b;
	}
	HmacSha256Hex(key, "Hi There", hex);
	CheckStr("hmac rfc4231 #1", hex, "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
}

TestSignatures()
{
	new key[65], sig[72], other[72];
	Sha256Hex("flute_srv_000000000000000000000000000000000000000000000000", key);
	CheckStr("protocol K", key, "cbe3cc46f0b79ea16de4264ea3ab137794211a5c110fe019f61da62e1bc91e6c");
	RequestSignature(key, "1790000000000", "POST", "/api/v1/link/sync", "{}", 2, sig, "0123456789abcdef0123456789abcdef");
	CheckStr("protocol 1.2a request signature", sig, "sha256=509dbb33cb45c3632c295cbc3d9aed2784d5184729aa4210a11be4aa8aa88a29");
	RequestSignature(key, "1790000000000", "POST", "/api/v1/link/sync", "{}xyz", 2, other, "0123456789abcdef0123456789abcdef");
	CheckStr("request signature hashes only bodyLen bytes", other, sig);
	RequestSignature(key, "1790000000000", "POST", "/api/v1/link/sync", "{}", 2, other, "0123456789abcdef0123456789abcdef0");
	CheckInt("request signature covers the nonce", SameString(sig, other), 0);

	AnswerSignature(key, "0123456789abcdef0123456789abcdef", 200, "{\"ok\":true,\"data\":{}}", -1, sig);
	CheckStr("protocol 1.5 answer signature", sig, "sha256=62e84f9e7f19ab2ae80abdd78c0f2841f5f5571eedec5f5091028e4b16a20edd");
	AnswerSignature(key, "0123456789abcdef0123456789abcdef", 401, "{\"ok\":true,\"data\":{}}", -1, other);
	CheckInt("answer signature covers the status", SameString(sig, other), 0);
	CheckInt("same string", SameString(sig, "sha256=62e84f9e7f19ab2ae80abdd78c0f2841f5f5571eedec5f5091028e4b16a20edd"), 1);
	CheckInt("same string: one char off", SameString(sig, "sha256=62e84f9e7f19ab2ae80abdd78c0f2841f5f5571eedec5f5091028e4b16a20ede"), 0);
	CheckInt("same string: prefix", SameString(sig, "sha256="), 0);
	CheckInt("same string: empty", SameString("", ""), 1);
}

TestKeyId()
{
	new key[65], id[33];
	Sha256Hex("flute_srv_000000000000000000000000000000000000000000000000", key);
	KeyIdHex(key, id);
	CheckStr("protocol 1.2a key id", id, "198d655d2b718c74ee009a316dccfb17");
}

TestSiteUrl()
{
	CheckInt("url https", SiteUrlScheme("https://site.example/flute"), URL_HTTPS);
	CheckInt("url HTTPS upper case", SiteUrlScheme("HTTPS://site.example"), URL_HTTPS);
	CheckInt("url http", SiteUrlScheme("http://127.0.0.1:8088"), URL_HTTP);
	CheckInt("url no host", SiteUrlScheme("https://"), URL_INVALID);
	CheckInt("url no scheme", SiteUrlScheme("site.example"), URL_INVALID);
	CheckInt("url ftp", SiteUrlScheme("ftp://site.example"), URL_INVALID);
	CheckInt("url scheme-relative", SiteUrlScheme("http:///site"), URL_INVALID);
}

TestRawCommands()
{
	new list[128];
	NormalizeWordList("rcon_password, Exit ,gmx,exec", list);
	CheckStr("blacklist normalised", list, ",rcon_password,exit,gmx,exec,");
	CheckInt("raw plain", IsRawCommandAllowed("echo hello; say hi", list), true);
	CheckInt("raw argument may hold anything", IsRawCommandAllowed("say \"exit\" now", list), true);
	CheckInt("raw blacklisted", IsRawCommandAllowed("exit", list), false);
	CheckInt("raw upper case", IsRawCommandAllowed("EXIT", list), false);
	CheckInt("raw leading blanks and tab", IsRawCommandAllowed(" \t exit", list), false);
	CheckInt("raw after ;", IsRawCommandAllowed("echo a;exit", list), false);
	CheckInt("raw after ; and blanks", IsRawCommandAllowed("echo a ;  Rcon_Password x", list), false);
	CheckInt("raw after a line feed", IsRawCommandAllowed("echo a\ngmx", list), false);
	CheckInt("raw after a carriage return", IsRawCommandAllowed("echo a\rexec evil", list), false);
	CheckInt("raw after another control char", IsRawCommandAllowed("echo a\x01;exit", list), false);
	CheckInt("raw vertical tab after the word", IsRawCommandAllowed("rcon_password\x0B;foo", list), false);
	CheckInt("raw form feed before the word", IsRawCommandAllowed("echo a\x0C;exit", list), false);
	CheckInt("raw trailing carriage return", IsRawCommandAllowed("exit\r", list), false);
	CheckInt("raw DEL splits", IsRawCommandAllowed("echo a\x7F;exit", list), false);
	CheckInt("raw quoted word", IsRawCommandAllowed("\"exit\"", list), false);
	CheckInt("raw half-quoted word", IsRawCommandAllowed("ex\"it\"", list), false);
	CheckInt("raw slash", IsRawCommandAllowed("/exit", list), false);
	CheckInt("raw non-ASCII word", IsRawCommandAllowed("\xE5;xit", list), false);
	CheckInt("raw the plugin's own commands", IsRawCommandAllowed("Flute_Status", list), false);
	CheckInt("raw word too long", IsRawCommandAllowed("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", list), false);
	CheckInt("raw empty", IsRawCommandAllowed("", list), false);
	CheckInt("raw only separators", IsRawCommandAllowed(" ; \n ", list), false);
	CheckInt("raw prefix of a blacklisted word", IsRawCommandAllowed("exits", list), true);
	CheckInt("raw: an empty blacklist still refuses loadfs", IsRawCommandAllowed("loadfs evil", ",,"), false);
	CheckInt("raw: an empty blacklist still refuses rcon_password after ;", IsRawCommandAllowed("echo a; rcon_password x", ",,"), false);
	CheckInt("raw: an empty blacklist still refuses changemode", IsRawCommandAllowed("ChangeMode x", ",,"), false);
	CheckInt("raw: an empty blacklist allows echo", IsRawCommandAllowed("echo a", ",,"), true);
}

TestSiteText()
{
	new s[160] = "cheat\r\nexec evil\"x\x7F;";
	CleanSiteText(s, 128);
	CheckStr("site text: no line breaks or DEL", s, "cheat  exec evil\"x ");
	for (new i = 0; i < 150; i++)
	{
		s[i] = 'a';
	}
	s[150] = 0;
	CleanSiteText(s, 128);
	CheckInt("site text cut", strlen(s), 128);
}

TestIso()
{
	CheckInt("iso Z", ParseIso8601("2026-09-23T12:00:00Z"), 1790164800);
	CheckInt("iso +00:00", ParseIso8601("2026-09-23T12:00:00+00:00"), 1790164800);
	CheckInt("iso +03:00", ParseIso8601("2026-09-23T15:00:00+03:00"), 1790164800);
	CheckInt("iso fraction", ParseIso8601("2026-09-23T12:00:00.123456Z"), 1790164800);
	CheckInt("iso epoch", ParseIso8601("1970-01-01T00:00:00Z"), 0);
	CheckInt("iso leap day", ParseIso8601("2024-02-29T00:00:00Z"), 1709164800);
	CheckInt("iso garbage", ParseIso8601("tomorrow"), -1);
	CheckInt("iso short", ParseIso8601("2026-09-23"), -1);
	new out[24];
	FormatIso8601(1790164800, out);
	CheckStr("iso format", out, "2026-09-23T12:00:00Z");
	FormatIso8601(1709164861, out);
	CheckStr("iso format leap day", out, "2024-02-29T00:01:01Z");
	CheckInt("iso format round trip", ParseIso8601(out), 1709164861);
}

TestText()
{
	new out[256], pos;
	// "Привет ₽ 🎁" from the site
	Utf8ToLocal("Привет ₽ 🎁!", out);
	CheckStr("utf-8 -> cp1251", out, "\xCF;\xF0;\xE8;\xE2;\xE5;\xF2; RUB !");
	Utf8ToLocal("ёЁ “—”", out);
	CheckStr("utf-8 -> cp1251 yo and punctuation", out, "\xB8;\xA8; \x93;\x97;\x94;");
	Utf8ToLocal("日本", out);
	CheckStr("utf-8 -> cp1251 missing glyphs", out, "??");
	Utf8ToLocal("\xD0;", out);
	CheckStr("utf-8 truncated sequence", out, "?");
	Utf8ToLocal("{FF0000}red", out, 6);
	CheckStr("utf-8 respects maxlen", out, "{FF00");

	pos = JsonEscapeLocal("\xCF;\xF0;\"q\"\\\n\t", out, 0, sizeof out);
	CheckStr("json escape cp1251", out, "\\u041f\\u0440\\\"q\\\"\\\\\\u000a\\u0009");
	CheckInt("json escape returns length", pos, strlen(out));
	g_JsonOverflow = false;
	JsonEscapeLocal("abcdefghij", out, 0, 8);
	CheckInt("json escape overflow flag", g_JsonOverflow, true);
	g_JsonOverflow = false;

	pos = 0;
	J_Raw(out, pos, "{");
	J_Key(out, pos, "a");
	J_Int(out, pos, -5);
	J_Key(out, pos, "b");
	J_Str(out, pos, "x\xE9;");
	J_Key(out, pos, "c");
	J_Raw(out, pos, "[");
	J_Bool(out, pos, true);
	J_Raw(out, pos, "]}");
	CheckStr("json builder", out, "{\"a\":-5,\"b\":\"x\\u0439\",\"c\":[true]}");

	g_Codepage = 1252;
	Utf8ToLocal("ação Ÿ", out);
	CheckStr("utf-8 -> cp1252", out, "a\xE7;\xE3;o \x9F;");
	JsonEscapeLocal("\xE7;\x80;", out, 0, sizeof out);
	CheckStr("cp1252 -> json", out, "\\u00e7\\u20ac");
	g_Codepage = 1251;

	UrlEncodeLocal("samp:main:[pro]killer", out, true);
	CheckStr("url path keeps colons", out, "samp:main:%5Bpro%5Dkiller");
	UrlEncodeLocal("samp:main:$=()@.x", out, false);
	CheckStr("url query encodes everything", out, "samp%3Amain%3A%24%3D%28%29%40.x");
	UrlEncodeLocal("main:\xE2;\xE0;\xF1;\xFF;", out, true);
	CheckStr("url cp1251 as utf-8", out, "main:%D0%B2%D0%B0%D1%81%D1%8F");
}

TestArgs()
{
	new out[64];
	new const args[] = "{\"group\":\"vip\",\"amount\":12.5,\"text\":\"say \\\"hi\\\" \\u00e9\",\"nested\":{\"amount\":1},\"list\":[1,2],\"none\":null,\"ok\":true,\"cents\":\"7.05\"}";
	CheckInt("arg string found", FluteLink_ArgString(args, "group", out), true);
	CheckStr("arg string", out, "vip");
	FluteLink_ArgString(args, "text", out);
	CheckStr("arg string escapes", out, "say \"hi\" \xE9;");
	FluteLink_ArgString(args, "nested", out);
	CheckStr("arg object raw", out, "{\"amount\":1}");
	FluteLink_ArgString(args, "list", out);
	CheckStr("arg array raw", out, "[1,2]");
	CheckInt("arg null is absent", FluteLink_ArgString(args, "none", out), false);
	CheckInt("arg missing", FluteLink_ArgString(args, "missing", out), false);
	CheckInt("arg prefix of a key", FluteLink_ArgString(args, "grou", out), false);
	CheckInt("arg int", FluteLink_ArgInt("{\"duration\":3600}", "duration"), 3600);
	CheckInt("arg bool", FluteLink_ArgBool(args, "ok"), true);
	CheckInt("arg cents number", FluteLink_ArgCents(args, "amount"), 1250);
	CheckInt("arg cents string", FluteLink_ArgCents(args, "cents"), 705);
	CheckInt("arg cents whole", FluteLink_ArgCents("{\"a\":\"7\"}", "a"), 700);
	CheckInt("arg cents trailing zeros", FluteLink_ArgCents("{\"a\":1.500}", "a"), 150);
	CheckInt("arg cents three places", FluteLink_ArgCents("{\"a\":1.505}", "a"), -1);
	CheckInt("arg cents garbage", FluteLink_ArgCents("{\"a\":\"1e3\"}", "a"), -1);
	CheckInt("arg nested key not top level", FluteLink_ArgInt("{\"x\":{\"amount\":5}}", "amount", -9), -9);
	CheckInt("arg spaces", FluteLink_ArgInt("{ \"a\" : 42 }", "a"), 42);
}

TestIdentity()
{
	new id[64];
	CheckInt("nick ok", BuildIdentity("main", "Vasya_Pupkin", id), true);
	CheckStr("identity lower-case", id, "main:vasya_pupkin");
	BuildIdentity("rp-1", "[PRO]Killer$=()@.9", id);
	CheckStr("identity keeps the SA-MP alphabet", id, "rp-1:[pro]killer$=()@.9");
	BuildIdentity("main", "\xC2;\xE0;\xF1;\xFF;_\xA8;\xE6;", id);
	CheckStr("identity lower-cases cp1251", id, "main:\xE2;\xE0;\xF1;\xFF;_\xB8;\xE6;");
	CheckInt("nick too short", BuildIdentity("main", "ab", id), false);
	CheckInt("nick too long", BuildIdentity("main", "abcdefghijklmnopqrstuvwxy", id), false);
	CheckInt("nick 24 chars", BuildIdentity("main", "abcdefghijklmnopqrstuvwx", id), true);
	CheckInt("nick with a space", BuildIdentity("main", "Vasya Pupkin", id), false);
	CheckInt("nick with a colon", BuildIdentity("main", "a:bc", id), false);
	CheckInt("nick with cp1251 punctuation", BuildIdentity("main", "abc\xAB;", id), false);
	CheckInt("realm ok", IsValidRealm("main"), true);
	CheckInt("realm 32", IsValidRealm("abcdefghijklmnopqrstuvwxyz_-0123"), true);
	CheckInt("realm 33", IsValidRealm("abcdefghijklmnopqrstuvwxyz_-01234"), false);
	CheckInt("realm upper", IsValidRealm("Main"), false);
	CheckInt("realm colon", IsValidRealm("a:b"), false);
	CheckInt("realm empty", IsValidRealm(""), false);
}

TestReportLimits()
{
	new neo = Report_Key("main:neo"), smith = Report_Key("main:smith"), t0 = 1790000000, wait;
	CheckInt("report key differs", neo != smith, true);
	CheckInt("report first", Report_Limit(neo, smith, t0, wait), REPORT_OK);
	Report_Remember(neo, smith, t0);
	CheckInt("report same target in 5 min", Report_Limit(neo, smith, t0 + 299, wait), REPORT_SAME);
	CheckInt("report same target wait", wait, 1);
	CheckInt("report other target", Report_Limit(neo, Report_Key("a"), t0 + 299, wait), REPORT_OK);
	Report_Remember(neo, Report_Key("a"), t0 + 299);
	Report_Remember(neo, Report_Key("b"), t0 + 299);
	CheckInt("report fourth in 10 min", Report_Limit(neo, Report_Key("c"), t0 + 299, wait), REPORT_MANY);
	CheckInt("report many wait", wait, 301);
	CheckInt("report limit is per reporter", Report_Limit(smith, Report_Key("c"), t0 + 299, wait), REPORT_OK);
	CheckInt("report same target after 5 min", Report_Limit(neo, smith, t0 + 300, wait), REPORT_MANY);
	CheckInt("report first left the window", Report_Limit(neo, smith, t0 + 600, wait), REPORT_OK);
}

TestReportReasons()
{
	CheckInt("reasons default", Report_SetReasons(REPORT_DEFAULT_REASONS), 4);
	CheckStr("reason code", g_ReasonCode[1], "abuse");
	CheckStr("reason label empty", g_ReasonLabel[1], "");
	CheckInt("reasons custom", Report_SetReasons(" cheat , rp: Breaking RP ,Bad Code,, other"), 3);
	CheckStr("reason custom code", g_ReasonCode[1], "rp");
	CheckStr("reason custom label", g_ReasonLabel[1], "Breaking RP ");
	CheckStr("reason after a bad one", g_ReasonCode[2], "other");
	CheckInt("reasons none valid", Report_SetReasons("A B, ,"), 0);
	Report_SetReasons(REPORT_DEFAULT_REASONS);
}

TestReportData()
{
	static data[4096], small[240];
	new now = 1790164800;
	Report_RememberChat(7, "not about the suspect", now - 10);
	Report_RememberChat(3, "too old", now - 300);
	Report_RememberChat(3, "  ez \"noobs\"", now - 2);
	Report_RememberChat(3, "\xCF;\xF0;\xE8;", now - 1);
	Report_Data(data, "main:smith", "Smith", "cheat", 21, 4, 99, 3, now);
	CheckStr("report data", data, "{\"target\":{\"type\":\"samp\",\"value\":\"main:smith\"},\"target_name\":\"Smith\",\"reason\":\"cheat\",\"target_stats\":{\"kills\":21,\"deaths\":4,\"score\":99},\"recent_chat\":[{\"at\":\"2026-09-23T11:59:58Z\",\"text\":\"ez \\\"noobs\\\"\"},{\"at\":\"2026-09-23T11:59:59Z\",\"text\":\"\\u041f\\u0440\\u0438\"}]}");
	g_JsonOverflow = false;
	Report_Data(small, "main:smith", "Smith", "cheat", 21, 4, 99, 3, now);
	CheckInt("report data drops the oldest line to fit", strfind(small, "noobs") == -1 && strfind(small, "u041f") != -1, true);
	CheckInt("report data fits", g_JsonOverflow, false);
	for (new i = 0; i < 15; i++)
	{
		Report_RememberChat(3, "line", now);
	}
	Report_Data(data, "main:smith", "Smith", "cheat", 0, 0, 0, 3, now);
	new lines = 0, at = 0;
	while ((at = strfind(data, "\"line\"", false, at)) != -1)
	{
		lines++;
		at++;
	}
	CheckInt("report data keeps 10 lines", lines, 10);
	Report_ForgetChat(3);
	Report_Data(data, "main:smith", "Smith", "cheat", 0, 0, 0, 3, now);
	CheckInt("report data after disconnect", strfind(data, "\"recent_chat\":[]") != -1, true);
}
