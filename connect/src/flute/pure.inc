// SHA-256 (FIPS 180-4), HMAC-SHA256 (RFC 2104), ISO-8601 and the GameLink signatures, without server natives
// beyond the string ones. One byte per cell; every byte is masked because natives hand bytes >= 0x80 over sign-extended.

#define SHA_CTX (74)
#define SHA_LEN (72)
#define SHA_TOTAL (73)

static const SHA256_K[64] =
{
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

stock Sha_Ror(x, n)
{
	return (x >>> n) | (x << (32 - n));
}

stock Sha_Init(ctx[SHA_CTX])
{
	ctx[0] = 0x6a09e667; ctx[1] = 0xbb67ae85; ctx[2] = 0x3c6ef372; ctx[3] = 0xa54ff53a;
	ctx[4] = 0x510e527f; ctx[5] = 0x9b05688c; ctx[6] = 0x1f83d9ab; ctx[7] = 0x5be0cd19;
	ctx[SHA_LEN] = 0;
	ctx[SHA_TOTAL] = 0;
}

static stock Sha_Block(ctx[SHA_CTX])
{
	new w[64];
	for (new i = 0; i < 16; i++)
	{
		w[i] = (ctx[8 + i * 4] << 24) | (ctx[8 + i * 4 + 1] << 16) | (ctx[8 + i * 4 + 2] << 8) | ctx[8 + i * 4 + 3];
	}
	for (new i = 16; i < 64; i++)
	{
		new s0 = Sha_Ror(w[i - 15], 7) ^ Sha_Ror(w[i - 15], 18) ^ (w[i - 15] >>> 3);
		new s1 = Sha_Ror(w[i - 2], 17) ^ Sha_Ror(w[i - 2], 19) ^ (w[i - 2] >>> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}
	new a = ctx[0], b = ctx[1], c = ctx[2], d = ctx[3], e = ctx[4], f = ctx[5], g = ctx[6], h = ctx[7];
	for (new i = 0; i < 64; i++)
	{
		new t1 = h + (Sha_Ror(e, 6) ^ Sha_Ror(e, 11) ^ Sha_Ror(e, 25)) + ((e & f) ^ (~e & g)) + SHA256_K[i] + w[i];
		new t2 = (Sha_Ror(a, 2) ^ Sha_Ror(a, 13) ^ Sha_Ror(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
		h = g; g = f; f = e; e = d + t1;
		d = c; c = b; b = a; a = t1 + t2;
	}
	ctx[0] += a; ctx[1] += b; ctx[2] += c; ctx[3] += d;
	ctx[4] += e; ctx[5] += f; ctx[6] += g; ctx[7] += h;
}

stock Sha_Byte(ctx[SHA_CTX], value)
{
	ctx[8 + ctx[SHA_LEN]] = value & 0xFF;
	ctx[SHA_TOTAL]++;
	if (++ctx[SHA_LEN] == 64)
	{
		Sha_Block(ctx);
		ctx[SHA_LEN] = 0;
	}
}

stock Sha_String(ctx[SHA_CTX], const s[], len = -1)
{
	for (new i = 0; (len < 0) ? (s[i] != 0) : (i < len); i++)
	{
		Sha_Byte(ctx, s[i]);
	}
}

// digest: 32 bytes, one per cell.
stock Sha_Final(ctx[SHA_CTX], digest[32])
{
	new bits = ctx[SHA_TOTAL] << 3, hiBits = ctx[SHA_TOTAL] >>> 29;
	Sha_Byte(ctx, 0x80);
	while (ctx[SHA_LEN] != 56)
	{
		Sha_Byte(ctx, 0);
	}
	Sha_Byte(ctx, hiBits >>> 24); Sha_Byte(ctx, hiBits >>> 16); Sha_Byte(ctx, hiBits >>> 8); Sha_Byte(ctx, hiBits);
	Sha_Byte(ctx, bits >>> 24); Sha_Byte(ctx, bits >>> 16); Sha_Byte(ctx, bits >>> 8); Sha_Byte(ctx, bits);
	for (new i = 0; i < 8; i++)
	{
		digest[i * 4] = (ctx[i] >>> 24) & 0xFF;
		digest[i * 4 + 1] = (ctx[i] >>> 16) & 0xFF;
		digest[i * 4 + 2] = (ctx[i] >>> 8) & 0xFF;
		digest[i * 4 + 3] = ctx[i] & 0xFF;
	}
}

stock BytesToHex(const bytes[], len, out[])
{
	static const digits[] = "0123456789abcdef";
	for (new i = 0; i < len; i++)
	{
		out[i * 2] = digits[(bytes[i] >>> 4) & 0xF];
		out[i * 2 + 1] = digits[bytes[i] & 0xF];
	}
	out[len * 2] = 0;
}

// out: 65 cells. len < 0 reads up to the terminator.
stock Sha256Hex(const s[], out[], len = -1)
{
	new ctx[SHA_CTX], d[32];
	Sha_Init(ctx);
	Sha_String(ctx, s, len);
	Sha_Final(ctx, d);
	BytesToHex(d, 32, out);
}

// Key of at most 64 bytes (the protocol key is exactly 64 hex chars). out: 65 cells.
stock HmacSha256Hex(const key[], const message[], out[])
{
	new k[64], ctx[SHA_CTX], inner[32], d[32];
	for (new i = 0; i < 64 && key[i] != 0; i++)
	{
		k[i] = key[i] & 0xFF;
	}
	Sha_Init(ctx);
	for (new i = 0; i < 64; i++)
	{
		Sha_Byte(ctx, k[i] ^ 0x36);
	}
	Sha_String(ctx, message);
	Sha_Final(ctx, inner);
	Sha_Init(ctx);
	for (new i = 0; i < 64; i++)
	{
		Sha_Byte(ctx, k[i] ^ 0x5c);
	}
	for (new i = 0; i < 32; i++)
	{
		Sha_Byte(ctx, inner[i]);
	}
	Sha_Final(ctx, d);
	BytesToHex(d, 32, out);
}

// Compares in the same time whatever the strings hold; signatures are never compared with strcmp.
stock bool:SameString(const a[], const b[])
{
	new diff = 0, i = 0;
	for (; a[i] != 0 && b[i] != 0; i++)
	{
		diff |= a[i] ^ b[i];
	}
	return (diff | a[i] | b[i]) == 0;
}

// Key id of a token-less request: the first 32 hex of sha256(K). One-way, so neither K nor the token can be read
// from it. key: K (64 hex). out: 33 cells.
stock KeyIdHex(const key[], out[])
{
	new full[65];
	Sha256Hex(key, full);
	strmid(out, full, 0, 32, 33);
}

// "sha256=<hex>" for a request; ts is the millisecond timestamp as text. out: 72 cells. The nonce is signed too, so a
// signed answer cannot be taken from a request someone else made with that nonce.
stock RequestSignature(const key[], const ts[], const method[], const path[], const body[], bodyLen, out[], const nonce[])
{
	new hash[65], message[1024];
	Sha256Hex(body, hash, bodyLen);
	format(message, sizeof message, "%s\n%s\n%s\n%s\n%s", ts, method, path, hash, nonce);
	format(out, 72, "sha256=");
	HmacSha256Hex(key, message, out[7]);
}

// "sha256=<hex>" the site puts on its answer to a request that carried nonce. out: 72 cells.
stock AnswerSignature(const key[], const nonce[], status, const body[], bodyLen, out[])
{
	new hash[65], message[192];
	Sha256Hex(body, hash, bodyLen);
	format(message, sizeof message, "response\n%s\n%d\n%s", nonce, status, hash);
	format(out, 72, "sha256=");
	HmacSha256Hex(key, message, out[7]);
}

// Howard Hinnant's civil_from_days.
static stock CivilFromDays(days, &y, &m, &d)
{
	new z = days + 719468, era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
	new yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	new mp = (5 * doy + 2) / 153;
	d = doy - (153 * mp + 2) / 5 + 1;
	m = mp < 10 ? mp + 3 : mp - 9;
	y = yoe + era * 400 + (m <= 2 ? 1 : 0);
}

// Unix seconds as "YYYY-MM-DD HH:MM UTC". out: 24 cells.
stock FormatUtc(ts, out[], maxlen = sizeof out)
{
	new y, m, d, rem = ts % 86400;
	CivilFromDays(ts / 86400, y, m, d);
	format(out, maxlen, "%04d-%02d-%02d %02d:%02d UTC", y, m, d, rem / 3600, (rem / 60) % 60);
}

// Unix seconds as "YYYY-MM-DDTHH:MM:SSZ". out: 21 cells.
stock FormatIso8601(ts, out[], maxlen = sizeof out)
{
	new y, m, d, rem = ts % 86400;
	CivilFromDays(ts / 86400, y, m, d);
	format(out, maxlen, "%04d-%02d-%02dT%02d:%02d:%02dZ", y, m, d, rem / 3600, (rem / 60) % 60, rem % 60);
}

// Days since 1970-01-01 of a proleptic Gregorian date (Howard Hinnant's days_from_civil).
stock DaysFromCivil(y, m, d)
{
	if (m <= 2)
	{
		y -= 1;
	}
	new era = (y >= 0 ? y : y - 399) / 400;
	new yoe = y - era * 400;
	new doy = (153 * ((m + 9) % 12) + 2) / 5 + d - 1;
	return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

static stock ReadDigits(const s[], pos, count)
{
	new v = 0;
	for (new i = pos; i < pos + count; i++)
	{
		if (s[i] < '0' || s[i] > '9')
		{
			return -1;
		}
		v = v * 10 + (s[i] - '0');
	}
	return v;
}

// "2026-09-24T12:00:00+00:00", "...Z", "...+03:00", fractions allowed. Unix seconds, -1 on garbage.
stock ParseIso8601(const s[])
{
	for (new i = 0; i < 19; i++)
	{
		if (s[i] == 0)
		{
			return -1;
		}
	}
	new y = ReadDigits(s, 0, 4), mo = ReadDigits(s, 5, 2), d = ReadDigits(s, 8, 2);
	new h = ReadDigits(s, 11, 2), mi = ReadDigits(s, 14, 2), se = ReadDigits(s, 17, 2);
	if (y < 0 || mo < 1 || d < 1 || h < 0 || mi < 0 || se < 0 || s[4] != '-' || s[7] != '-' || (s[10] != 'T' && s[10] != ' '))
	{
		return -1;
	}
	new ts = DaysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60 + se, p = 19;
	if (s[p] == '.')
	{
		p++;
		while (s[p] >= '0' && s[p] <= '9')
		{
			p++;
		}
	}
	if (s[p] == '+' || s[p] == '-')
	{
		new oh = ReadDigits(s, p + 1, 2), om = ReadDigits(s, p + 4, 2);
		if (oh < 0 || om < 0)
		{
			return -1;
		}
		ts += (s[p] == '+') ? -(oh * 3600 + om * 60) : (oh * 3600 + om * 60);
	}
	return ts;
}
