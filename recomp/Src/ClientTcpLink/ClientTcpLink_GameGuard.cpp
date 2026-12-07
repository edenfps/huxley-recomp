// ClientTcpLink_GameGuard.cpp - the nProtect GameGuard remnants of Launch.cpp (retail 0x10901000..0x10904BA0 region).
//
// Retail HuxleyMMOGame.exe is built WITHOUT the GameGuard library: no NPGameLib import, no NPGameMon call, nothing registers the callback
// and nothing calls the message-box helper. What is left in the exe is dead code and its string tables:
//   0x109010F0  void ShowGameGuardError()        MessageBoxW(0, GGMessage, L"nProtect GameGuard", 0) when the buffer is not empty
//   0x10903860  BOOL __stdcall NPGameMonCallback(DWORD dwMsg, DWORD dwArg)   (xrefs: none)
//   0x11CAC...  the GGERRMSG_* literal table of a third function (init-error text selection) whose code the optimizer removed; only its
//               literals survived (no xrefs). It is reconstructed below from the literal order and the NPGameLib.h error constants.
//
// Runtime: NOTHING here runs. No code in the exe (or in ours) references these functions; they are linked only so the exe carries the
// same literals and the same callback behaviour if a GameGuard build were ever wired in. The GameGuard state packet (server opcode 235,
// OnGameGuardState in ClientTcpLink_04.cpp) is unrelated and live.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

// 0x123991B0: tested by the callback to pick the (empty) argument of two messages (never set, stays 0 in retail).
INT GHuxleyGameGuardFlag = 0;
// 0x123991B8: the message text buffer written by the callback and shown by ShowGameGuardError.
WCHAR GHuxleyGameGuardMessage[400] = { 0 };

// NPGameLib.h callback message codes (0x10903860 switch).
enum
{
	NPGAMEMON_COMM_ERROR		= 0x3E9,	// 1001
	NPGAMEMON_COMM_CLOSE		= 0x3EA,	// 1002
	NPGAMEMON_SPEEDHACK			= 0x3F3,	// 1011
	NPGAMEMON_GAMEHACK_KILLED	= 0x3F4,	// 1012
	NPGAMEMON_GAMEHACK_DETECT	= 0x3F5,	// 1013
	NPGAMEMON_INIT_ERROR		= 0x3F6,	// 1014
	NPGAMEMON_GAMEHACK_DOUBT	= 0x3F7,	// 1015
	NPGAMEMON_CHECK_CSAUTH2		= 0x3F9,	// 1017: 16-byte GG_AUTH_DATA reply for the server
};

// NPGameLib.h NPGameMonitor::Init() results (used by the reconstructed init-error function below).
enum
{
	NPGAMEMON_SUCCESS				= 755,
	NPGAMEMON_ERROR_EXIST			= 101,
	NPGAMEMON_ERROR_GAME_EXIST		= 102,
	NPGAMEMON_ERROR_INIT			= 103,
	NPGAMEMON_ERROR_AUTH_GAMEGUARD	= 104,
	NPGAMEMON_ERROR_CRYPTOAPI		= 110,
	NPGAMEMON_ERROR_EXECUTE			= 111,
	NPGAMEMON_ERROR_ILLEGAL_PRG		= 112,
	NPGMUP_ERROR_ABORT				= 113,
	NPGMUP_ERROR_CONNECT			= 114,
	NPGAMEMON_ERROR_GAMEGUARD		= 115,
	NPGMUP_ERROR_PARAM				= 116,
	NPGMUP_ERROR_INIT				= 117,
	NPGMUP_ERROR_DOWNCFG			= 118,
	NPGMUP_ERROR_AUTH				= 119,
	NPGAMEMON_ERROR_NPSCAN			= 120,
	NPGG_ERROR_COLLISION			= 125,
};

// PORT3240: retail 0x109010F0
void HuxleyGameGuard_ShowError()
{
	if (GHuxleyGameGuardMessage[0] != 0)
	{
		MessageBoxW(NULL, GHuxleyGameGuardMessage, L"nProtect GameGuard", 0);
	}
}

// PORT3240: retail 0x10903860  int __stdcall (DWORD dwMsg, DWORD* pArg)
// Returns 0 for the messages that end the game (message text stored, exit requested) and 1 otherwise.
INT __stdcall HuxleyGameGuard_Callback(DWORD dwMsg, DWORD* pArg)
{
	FString Message;
	switch (dwMsg)
	{
	case NPGAMEMON_COMM_ERROR:
	case NPGAMEMON_COMM_CLOSE:
		Message = LocalizeError(TEXT("GGERRMSG_NPGAMEMON_COMMERR"), TEXT("Launch"));
		wsprintfW(GHuxleyGameGuardMessage, *Message, dwMsg);
		break;
	case NPGAMEMON_SPEEDHACK:
		Message = LocalizeError(TEXT("GGERRMSG_NPGAMEMON_SPEEDHACK"), TEXT("Launch"));
		wsprintfW(GHuxleyGameGuardMessage, *Message);
		break;
	case NPGAMEMON_GAMEHACK_KILLED:
		Message = LocalizeError(TEXT("GGERRMSG_NPGAMEMON_GAMEHACK_KILLED"), TEXT("Launch"));
		wsprintfW(GHuxleyGameGuardMessage, *Message, GHuxleyGameGuardFlag == 0 ? L"" : NULL);
		break;
	case NPGAMEMON_GAMEHACK_DETECT:
		Message = LocalizeError(TEXT("GGERRMSG_NPGAMEMON_GAMEHACK_DETECT"), TEXT("Launch"));
		wsprintfW(GHuxleyGameGuardMessage, *Message, GHuxleyGameGuardFlag == 0 ? L"" : NULL);
		break;
	case NPGAMEMON_INIT_ERROR:
		Message = LocalizeError(TEXT("GGERRMSG_NPGAMEMON_INIT_ERROR"), TEXT("Launch"));
		wsprintfW(GHuxleyGameGuardMessage, *Message, pArg);
		break;
	case NPGAMEMON_GAMEHACK_DOUBT:
		Message = LocalizeError(TEXT("GGERRMSG_NPGAMEMON_GAMEHACK_DOUBT"), TEXT("Launch"));
		wsprintfW(GHuxleyGameGuardMessage, *Message);
		break;
	case NPGAMEMON_CHECK_CSAUTH2:
		{
			// the 16-byte auth block goes to the game server (account link packet 3 "m"), then it is logged
			INT Block[4];
			Block[0] = pArg[0];
			Block[1] = pArg[1];
			Block[2] = pArg[2];
			Block[3] = pArg[3];
			g_lpClientTcpLink->Send(3, "m", Block, 16);
			GLog->Logf(TEXT("%s [GameGuard] GameMon->Client. (Index:%d, Values:%d %d %d)"), appTimestamp(), Block[0], Block[1], Block[2], Block[3]);
		}
		return 1;
	default:
		return 1;
	}
	// 0x10903900: the exe's exit flag (GIsRequestingExit, 0x123A2BF8)
	GIsRequestingExit = TRUE;
	return 0;
}

// PORT3240: RECONSTRUCTION of the removed function that owned the retail literals 0x11CACC50..0x11CAD1CE (no retail code exists; the
// key order is the literal order and the codes are the NPGameLib.h Init() results). Picks the localized text for a failed
// NPGameMonitor::Init(); the unknown default formats the code into GGERRMSG_DEFAULT.
FString HuxleyGameGuard_InitErrorMessage(DWORD dwResult)
{
	const TCHAR* Key = TEXT("GGERRMSG_DEFAULT");
	UBOOL bDefault = FALSE;
	switch (dwResult)
	{
	case NPGAMEMON_ERROR_EXIST:			Key = TEXT("GGERRMSG_MESSAGE_NPGAMEMON_ERROR_EXIST");	break;
	case NPGAMEMON_ERROR_GAME_EXIST:	Key = TEXT("GGERRMSG_NPGAMEMON_ERROR_GAME_EXIST");		break;
	case NPGAMEMON_ERROR_INIT:			Key = TEXT("GGERRMSG_NPGAMEMON_ERROR_INIT");			break;
	case NPGAMEMON_ERROR_AUTH_GAMEGUARD:Key = TEXT("GGERRMSG_NPGAMEMON_ERROR_AUTH_GAMEGUARD");	break;
	case NPGAMEMON_ERROR_CRYPTOAPI:		Key = TEXT("GGERRMSG_NPGAMEMON_ERROR_CRYPTOAPI");		break;
	case NPGAMEMON_ERROR_EXECUTE:		Key = TEXT("GGERRMSG_NPGAMEMON_ERROR_EXECUTE");			break;
	case NPGAMEMON_ERROR_ILLEGAL_PRG:	Key = TEXT("GGERRMSG_NPGAMEMON_ERROR_ILLEGAL_PRG");		break;
	case NPGMUP_ERROR_ABORT:			Key = TEXT("GGERRMSG_NPGMUP_ERROR_ABORT");				break;
	case NPGMUP_ERROR_CONNECT:			Key = TEXT("GGERRMSG_NPGMUP_ERROR_CONNECT");			break;
	case NPGAMEMON_ERROR_GAMEGUARD:		Key = TEXT("GGERRMSG_NPGAMEMON_ERROR_GAMEGUARD");		break;
	case NPGMUP_ERROR_PARAM:			Key = TEXT("GGERRMSG_NPGMUP_ERROR_PARAM");				break;
	case NPGMUP_ERROR_INIT:				Key = TEXT("GGERRMSG_NPGMUP_ERROR_INIT");				break;
	case NPGMUP_ERROR_DOWNCFG:			Key = TEXT("GGERRMSG_NPGMUP_ERROR_DOWNCFG");			break;
	case NPGMUP_ERROR_AUTH:				Key = TEXT("GGERRMSG_NPGMUP_ERROR_AUTH");				break;
	case NPGAMEMON_ERROR_NPSCAN:		Key = TEXT("GGERRMSG_NPGAMEMON_ERROR_NPSCAN");			break;
	case NPGG_ERROR_COLLISION:			Key = TEXT("GGERRMSG_NPGG_ERROR_COLLISION");			break;
	default: bDefault = TRUE; break;
	}
	FString Text = LocalizeError(Key, TEXT("Launch"));
	if (bDefault)
	{
		WCHAR Buffer[400];
		wsprintfW(Buffer, *Text, dwResult);
		return FString(Buffer);
	}
	return Text;
}

// PORT3240: RECONSTRUCTION (see above): the "GGERRMSG_GAMEGUARDERROR" box text and the "Fail to check NPGameMon" log line that
// precede the "nProtect GameGuard" caption literal in the retail pool.
void HuxleyGameGuard_ReportInitFailure(DWORD dwResult)
{
	if (dwResult != NPGAMEMON_SUCCESS)
	{
		GLog->Logf(TEXT("%s [GameGuard] Fail to check NPGameMon"), appTimestamp());
		const FString Reason = HuxleyGameGuard_InitErrorMessage(dwResult);
		const FString Text = LocalizeError(TEXT("GGERRMSG_GAMEGUARDERROR"), TEXT("Launch"));
		wsprintfW(GHuxleyGameGuardMessage, *Text, *Reason);
		HuxleyGameGuard_ShowError();
	}
}

// Keeps the three entry points (and through them the literals) in the link; nothing reads the table.
void* GHuxleyGameGuardDeadCode[] = { (void*)&HuxleyGameGuard_ShowError, (void*)&HuxleyGameGuard_Callback, (void*)&HuxleyGameGuard_ReportInitFailure };

// Literals the retail exe still carries but no code references (their code was optimized away; nothing in the exe reads them):
//   "NHN Parameter GameString is failed."  - sits between the Webzen launcher parameter error keys and "PATH" in Launch.cpp's pool
//   "Your ini (...) file is outdated..."   - the old appCheckIniForOutdatedness prompt (0x10979800 regenerates silently now)
// Kept in a table so the exe has the same strings.
const TCHAR* GHuxleyRetailDeadLiterals[] =
{
	TEXT("NHN Parameter GameString is failed."),
	TEXT("Your ini (%s) file is outdated. Do you want to automatically update it saving the previous version? Not doing so might cause crashes!"),
};
