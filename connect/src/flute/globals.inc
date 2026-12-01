#define FLUTE_VERSION "1.0.0"
#define FLUTE_PLUGIN "FluteSampConnect/" FLUTE_VERSION
#define FLUTE_INI "flute_link.ini"
#define FLUTE_DB "flute_link.db"

// Must match include/flute_link.inc.
#define FLUTE_UNSUPPORTED (0)
#define FLUTE_DONE (1)
#define FLUTE_PENDING (2)
#define FLUTE_DEFER_OFFLINE (3)
#define FLUTE_DEFER_DEAD (4)
#define FLUTE_DEFER_FULL (5)
#define FLUTE_INVALID (6)
#define FLUTE_FAILED (7)

#define ACK_DONE (1)
#define ACK_DEFERRED (2)
#define ACK_FAILED (3)
#define ACK_PENDING (4)

#define BODY_MAX (196608)
#define SMALL_BODY (1024)
#define EVENT_MAX (6144)
#define IDENT_LEN (64)
#define MAX_COMMANDS_PER_SYNC (20)
#define MAX_MOD_ACTIONS (64)

forward bool:Config_Connect();
forward bool:IsNativeAction(const action[]);

// Settings (flute_link.ini).
new g_Url[256], g_Token[96], g_Endpoint[192], g_Prefix[160], g_Key[65], g_KeyId[33];
new bool:g_AllowHttp, bool:g_AllowRaw, bool:g_ReportDeaths = true;
new bool:g_ReportStats = true;
new g_Realm[33] = "main", g_Lang, g_RawBlacklist[512], g_ChatPrefix[48], g_Software[64];
new g_CmdLink[24] = "link", g_CmdLogin[24] = "sitelogin", g_CmdBalance[24] = "sitebalance";
new g_CmdMenu[24] = "site", g_CmdSettings[24] = "sitesettings", g_CmdReport[24] = "report";
new g_DialogId = 32700;

// Runtime.
new RequestsClient:g_Client = RequestsClient:-1;
new bool:g_Configured, g_BootTime, g_EventSeq;
new g_ServerId, g_LastSyncAt, g_LastError[128], g_MenuVersion[64], bool:g_MenuEnabled;
new bool:g_ModLogin, g_ModActions[MAX_MOD_ACTIONS][48], g_ModActionCount;

new g_Ident[MAX_PLAYERS][IDENT_LEN], g_Nick[MAX_PLAYERS][MAX_PLAYER_NAME + 1];
new bool:g_Reported[MAX_PLAYERS], bool:g_LoggedIn[MAX_PLAYERS], g_JoinedAt[MAX_PLAYERS];
new g_Kills[MAX_PLAYERS], g_Deaths[MAX_PLAYERS], g_HitPart[MAX_PLAYERS], g_HitBy[MAX_PLAYERS], g_HitAt[MAX_PLAYERS];
new g_LastCall[MAX_PLAYERS];

new g_Answer[BODY_MAX];
