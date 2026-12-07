// HuxleySubsystem_Link.cpp - link wave 1: definitions the HuxleySubsystem slices reference but no slice defines.
//
// Contents:
//   * the web-login / build-config FString globals and the Han-report switches (data in the exe: 0x1239A7xx, 0x123EEA30),
//   * UHuxleySubsystem::DestroyNetDriver (0x111C1620) and HxSubsystem_PlayerLeftSession (0x111C49B0, a member in the exe),
//   * the in-game-shop client library the exe links in (0x1195xxxx, 0x11AF5xxx, Webzen's CShopListManager and CFileDownloader):
//     moved to HuxleySubsystem_ShopLib.cpp (downloader, parsers, tables, manager),
//   * (the Hangame DLL imports are real imports now: Inc/HanSdk.h)
//
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleySubsystem_04.types.h"
#include "HuxleySubsystem_05.types.h"

/*-----------------------------------------------------------------------------
	Globals
-----------------------------------------------------------------------------*/

// 0x1239A7B4 (data) / 0x1239A7B8 (num): the web id from the command line (parser 0x10903E90 / 0x10904BA0 fills it).
FString GHuxleyWebID;
// 0x1239A7AC: Han reporting on/off (set by the command-line parser 0x10904BA0).
INT GHuxleyHanReportEnabled = 0;
// 0x1239A7B4 is the same storage as GHuxleyWebID in the exe: slice 02 calls it GHuxleyWebID, slice 04 g_strWebID (GetWebID).
// One object: the second name is an undefined-symbol alias to the first.
#pragma comment(linker, "/alternatename:?g_strWebID@@3VFString@@A=?GHuxleyWebID@@3VFString@@A")
FString g_strWebKey;                         // 0x1239A7C0
FString g_strGameString;                     // 0x1239A7CC
// 0x123EEA30 is the same object as ClientTcpLink_Link.cpp's GGameBuildType (filled by the Launch block, ClientTcpLink_Launch.cpp);
// a second definition here would leave IsBuildConfig() reading an always-empty copy.
#pragma comment(linker, "/alternatename:?g_strBuildConfig@@3VFString@@A=?GGameBuildType@@3VFString@@A")

// Hangame imports: real DLL imports now (recomp/Inc/HanSdk.h), like retail.

/*-----------------------------------------------------------------------------
	UHuxleySubsystem pieces whose body is a one-liner of another slice's code
-----------------------------------------------------------------------------*/

// 0x111C1620 (HuxleyGap_09.cpp has the same body as HuxleyOnOwnerStartPrepare; the exe has ONE function for both, the native table
// calls it DestroyNetDriver): GWorld->GetWorldInfo() (unused) then 0x10B74E40.
extern void HuxleyOnOwnerStartPrepare();
void UHuxleySubsystem::DestroyNetDriver()
{
	HuxleyOnOwnerStartPrepare();
}

// 0x111C49B0 (HuxleyEngine_06 calls it with 1 when a connection failed): the exe's member is RequestListenDiagnostics(ErrCode)
// (slice 02: SendDiagnosticsResult(GetPlayerPID(), ErrCode)). The exe returns the (void) callee's eax; no caller uses it.
INT HxSubsystem_PlayerLeftSession(UObject* OnlineSubsystem, INT Arg)
{
	((UHuxleySubsystem*)OnlineSubsystem)->RequestListenDiagnostics(Arg);
	return 0;
}
