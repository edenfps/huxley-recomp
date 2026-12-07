// ClientTcpLink_Launch.cpp - the Huxley part of Launch.cpp's GuardedMain (retail 0x10904BA0, ".\Src\Launch.cpp").
//
// Retail GuardedMain = the stock UE3 one plus a block that runs right after GEngineLoop.PreInit and two Han-report lines around
// the main loop. Our engine's GuardedMain (private engine tree, Launch\Src\Launch.cpp) calls the three entry points below at
// those places:
//   HuxleyLaunch_AfterPreInit(CmdLine)  nation / build type, -connect=, auto-patch launcher check, command-line scrubbing,
//                                        USA Hangame authentication. Nonzero = return that error level (retail -999).
//   HuxleyLaunch_AfterInit()             "id=<web id>&value=302" Han report (when reporting is on).
//   HuxleyLaunch_BeforeExit()            "id=<web id>&value=900" Han report, HanPollProcess.
// The crash-dump name ("huxley-v%i-%s.dmp") is changed directly in the engine's GuardedMain.
//
// Ini files: the exe reads [HuxleyGame.HuxleySubsystem] through 0x123A5418 = GGameIni (HuxleyMMOGame.ini) and [AutoPatch]
// through 0x123A2C18 = GEngineIni (HuxleyMMOEngine.ini).
//
// Hangame (HanAuthForClient.dll / HanReportForClient.dll / HanPollForClient.dll, shipped in Binaries) is imported like retail
// (Inc/HanSdk.h). With the Lunarite configs (no m_strGameNationType, UseAutoPatch=False) the USA path never runs.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

extern FString GGameBuildType;			// 0x123EEA30 (ClientTcpLink_Link.cpp)
extern FString GGameNationType;			// 0x123EEA3C
extern INT     g_bForceConnect;			// set by -connect=
extern FString g_strForceConnectIP;		// 0x123994E0
extern INT     g_nForceConnectPort;		// 0x123991A4
extern INT     g_nPatchVersion;			// 0x1239A7A4 (Version_2.txt)
extern INT     g_bCheckPatchVersion;	// 0x1239A7A8 = [AutoPatch] UseAutoPatch (cleared by -NoLauncherCheck)
extern INT     g_nNationCode;			// 0x1235CF18 (HanAuthGetServiceTypeCode writes it)
extern INT     GHuxleyHanReportEnabled;	// 0x1239A7AC
extern FString GHuxleyWebID;			// 0x1239A7B4
extern FString g_strWebKey;				// 0x1239A7C0
extern FString g_strGameString;			// 0x1239A7CC (/NGS: game string)
extern TCHAR   GCmdLine[4096];			// the exe's command-line buffer ("Str", 0x2000 bytes)

extern INT HuxleyLaunch_ParseWebzenParameters(const TCHAR* CmdLine);	// 0x10903E90 (ClientTcpLink_LaunchParams.cpp)
#include "HanSdk.h"	// the Hangame SDK DLL imports (retail IAT)

/*-----------------------------------------------------------------------------
	Helpers (Launch.cpp statics)
-----------------------------------------------------------------------------*/

// 0x109034C0: case-insensitive compare of a copy of GGameNationType (0x109033C0) with the FString argument (by value).
static UBOOL HxIsNation(FString Nation)
{
	FString Current = GGameNationType;
	return _wcsicmp(*Current, *Nation) == 0;
}

// 0x10903570
static UBOOL HxIsNationUSA()
{
	return HxIsNation(FString("USA"));
}

// 0x10903410: the same for GGameBuildType (copy 0x10903370).
static UBOOL HxIsBuildType(FString Type)
{
	FString Current = GGameBuildType;
	return _wcsicmp(*Current, *Type) == 0;
}

// 0x10903630: HKCU key of the per-build settings (Launch.cpp's own copy of the build-type switch).
static const TCHAR* HxLaunchRegistryKey()
{
	if (HxIsBuildType(FString("Release")))		return TEXT("Software\\Webzen\\HuxleyTheDystopia_KR\\");
	if (HxIsBuildType(FString("ReleaseRC")))	return TEXT("Software\\Webzen\\HuxleyTheDystopia_KRC\\");
	if (HxIsBuildType(FString("Service")))		return TEXT("Software\\Webzen\\HuxleyTheDystopia\\");
	return TEXT("");
}

// 0x109036B0: reads the patch version (one "%d") from <HKCU\key PATH>\FileName into g_nPatchVersion. 0 = ok, -999 = failed.
static INT HxLoadPatchVersion(const TCHAR* FileName)
{
	HKEY Key = NULL;
	if (RegOpenKeyExW(HKEY_CURRENT_USER, HxLaunchRegistryKey(), 0, KEY_QUERY_VALUE, &Key) != ERROR_SUCCESS)
	{
		RegCloseKey(Key);		// exe closes the (unopened) handle too
		return -999;
	}
	WCHAR Path[1024];
	appMemzero(Path, sizeof(Path));
	DWORD Size = 1024;			// exe passes 1024 (bytes) for a 1024-WCHAR buffer
	if (RegQueryValueExW(Key, L"PATH", NULL, NULL, (LPBYTE)Path, &Size) != ERROR_SUCCESS || Size > 0x400)
	{
		RegCloseKey(Key);
		return -999;
	}
	wcscat_s(Path, 1024, L"\\");
	wcscat_s(Path, 1024, FileName);
	FILE* Stream = NULL;
	if (_wfopen_s(&Stream, Path, L"r") != 0)
	{
		if (Stream) fclose(Stream);
		RegCloseKey(Key);
		return -999;
	}
	const INT Read = fwscanf_s(Stream, L"%d", &g_nPatchVersion);
	if (Stream) fclose(Stream);
	RegCloseKey(Key);
	return Read == 1 ? 0 : -999;
}

// sub_1097D8F0(0, LocalizeError(Key, "Launch")): an OK box with a localized Launch error.
static void HxLaunchError(const TCHAR* Key)
{
	appMsgf(AMT_OK, TEXT("%s"), *LocalizeError(Key, TEXT("Launch")));
}

// Blanks every token in Tokens (in order) in the command-line buffer: each search starts where the previous token was found,
// and the scan stops at the first token that is missing (exe quirk, kept). A token is overwritten up to the next space.
static void HxScrubCommandLine(const TCHAR** Tokens, INT Count)
{
	TCHAR* Pos = GCmdLine;
	for (INT TokenIndex = 0; TokenIndex < Count; TokenIndex++)
	{
		Pos = wcsstr(Pos, Tokens[TokenIndex]);
		if (Pos == NULL)
		{
			break;
		}
		while (*Pos && *Pos != TEXT(' '))
		{
			*Pos++ = TEXT(' ');
		}
	}
}

static void HxSendHanReport(INT Value)
{
	if (GHuxleyHanReportEnabled)
	{
		ANSICHAR Buffer[512];
		appMemzero(Buffer, sizeof(Buffer));
		sprintf_s(Buffer, sizeof(Buffer), "id=%s&value=%d", TCHAR_TO_ANSI(*GHuxleyWebID), Value);
		HanReportSendPosLog(Buffer);
	}
}

/*-----------------------------------------------------------------------------
	Entry points called from the engine's GuardedMain
-----------------------------------------------------------------------------*/

// 0x10904CAF..0x109059A0 of GuardedMain, right after GEngineLoop.PreInit. Returns 0 to go on, -999 to quit.
INT HuxleyLaunch_AfterPreInit(const TCHAR* CmdLine)
{
	GGameNationType = GConfig->GetStr(TEXT("HuxleyGame.HuxleySubsystem"), TEXT("m_strGameNationType"), GGameIni);
	GLog->Logf(TEXT("Game Nation Type : %s"), *GGameNationType);
	GGameBuildType = GConfig->GetStr(TEXT("HuxleyGame.HuxleySubsystem"), TEXT("m_strGameBuildType"), GGameIni);
	GLog->Logf(TEXT("Game Build Type : %s"), *GGameBuildType);

	// -connect=<ip>:<port> forces the MMO address (HuxleyTestMMOConnection / CClientTcpLink::Connect)
	FString ConnectTo;
	if (Parse(CmdLine, TEXT("-connect="), ConnectTo) == TRUE)
	{
		const INT Colon = ConnectTo.InStr(TEXT(":"));
		if (Colon != INDEX_NONE)
		{
			const FString Address = ConnectTo.Left(Colon);
			const FString Port = ConnectTo.Mid(Colon + 1);
			if (Port.IsNumeric())		// 0x10968D70
			{
				g_bForceConnect = 1;
				g_strForceConnectIP = Address;
				g_nForceConnectPort = appAtoi(*Port);
			}
			else
			{
				appFailAssert("false && \"invalid address in -connect\"", ".\\Src\\Launch.cpp", 440);
			}
		}
	}

	if (!GIsUCC && GIsClient)
	{
		UBOOL bUseAutoPatch = g_bCheckPatchVersion;		// the exe passes the INT global itself (UBOOL is 32-bit there too)
		GConfig->GetBool(TEXT("AutoPatch"), TEXT("UseAutoPatch"), bUseAutoPatch, GEngineIni);
		g_bCheckPatchVersion = bUseAutoPatch;
		if (ParseParam(appCmdLine(), TEXT("NoLauncherCheck")) || !g_bCheckPatchVersion)
		{
			g_bCheckPatchVersion = 0;
		}
		else
		{
			if (HxLoadPatchVersion(TEXT("Version_2.txt")) != 0)
			{
				HxLaunchError(TEXT("PatchVersionLoadFailed"));
				return -999;
			}
			if (HxIsNationUSA())		// 0x109050BF
			{
				if (!Parse(CmdLine, TEXT("/NGS:"), g_strGameString))
				{
					HxLaunchError(TEXT("ExecuteWithNHNGameString"));
					return -999;
				}
			}
			else if (HxIsNation(FString("Korea")))
			{
				if (HuxleyLaunch_ParseWebzenParameters(CmdLine))
				{
					return -999;
				}
			}
			// "China": compared, nothing else happens
			// launched by the launcher: the command line only carried the launcher's parameters - drop it
			appMemzero(GCmdLine, sizeof(GCmdLine));
		}
	}

	// keep the launcher's credentials out of logs and later Parse() calls
	if (HxIsNation(FString("USA")))
	{
		static const TCHAR* Tokens[] = { TEXT("/VER:"), TEXT("/NGS:") };
		HxScrubCommandLine(Tokens, 2);
	}
	else
	{
		static const TCHAR* Tokens[] = { TEXT("/VER:"), TEXT("/ID:"), TEXT("/KEY:") };
		HxScrubCommandLine(Tokens, 3);
	}

	// USA: Hangame authentication
	if (HxIsNation(FString("USA")))
	{
		if (g_strGameString.Len() < 1)		// exe: ArrayNum < 2 (empty, or just the terminator)
		{
			if (HanAuthInit("U_HEXLEY", 258))
			{
				HxLaunchError(TEXT("HanAuthInit Failed"));
				return -999;
			}
		}
		else
		{
			const FTCHARToANSI GameString(*g_strGameString);
			if (HanAuthInitGameString(GameString))
			{
				HxLaunchError(TEXT("HanAuthInit Failed"));
				return -999;
			}
			if (HanAuthForClientGameString(GameString))
			{
				HxLaunchError(TEXT("HanAuthForClientGameString"));
				return -999;
			}
			if (HanAuthGetServiceTypeCode(GameString, &g_nNationCode))
			{
				HxLaunchError(TEXT("HanAuthGetServiceTypeCode Failed"));
				return -999;
			}
			ANSICHAR Id[21];
			appMemzero(Id, sizeof(Id));
			if (HanAuthGetId(GameString, Id, 21))
			{
				HxLaunchError(TEXT("HanAuthGetId Failed"));
				return -999;
			}
			if (HanAuthRefresh(Id))
			{
				HxLaunchError(TEXT("HanAuthRefresh Failed"));
				return -999;
			}
			ANSICHAR Auth[2048];
			appMemzero(Auth, sizeof(Auth));
			if (GetAuthString(Auth, 2048))
			{
				HxLaunchError(TEXT("GetAuthString Failed"));
				return -999;
			}
			GHuxleyWebID = ANSI_TO_TCHAR(Id);
			g_strWebKey = ANSI_TO_TCHAR(Auth);
			if (HanReportInitGameString(GameString, 1) == 0)
			{
				GHuxleyHanReportEnabled = 1;
				HxSendHanReport(300);
			}
			if (HanPollInitGameString(GameString))
			{
				// PORT3240: retail 0x109058CD shows the message and goes on (no -999 / exit, unlike the other HanAuth steps)
				HxLaunchError(TEXT("HanPollInitGameString Failed"));
			}
		}
	}
	return 0;
}

// 0x10905AF8: after GEngineLoop.Init.
void HuxleyLaunch_AfterInit()
{
	HxSendHanReport(302);
}

// 0x10905D9C..0x10905E4B: after the main loop.
void HuxleyLaunch_BeforeExit()
{
	HxSendHanReport(900);
	HanPollProcess("");
}
