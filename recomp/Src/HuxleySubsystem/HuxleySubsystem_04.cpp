// HuxleySubsystem_04.cpp - huxleysubsystem.cpp reconstruction, slice 04 (functions idx 261-311 of huxleysubsystem.tags.tsv,
// 0x111C8FF0 - 0x111CB870, huxleysubsystem.c lines 5502-7507). Battle-backup record builders, UHuxleySubsystem::Init, the
// web-login / auth-string / registry helpers, SendChat, SendTransmitSendSystem, GetTimeString, IpAddrToString,
// ByteArray2String and WriteProfileSettings (a copy of the engine's OnlineSubsystemPC write path with Huxley's file name).
//
// Wire formats (CClientTcpLink::Send(type, "format", ...), pack letters mirror HuxleyUnpack: b BYTE, w WORD, d INT,
// s NUL string, m pointer + INT length):
//   op   5  "ss"      SendWebLogin            WebID, WebKey       (same packet the server reads as LoginRequest ss: id, pwd)
//   op  21  "bss"     SendChat                chat type, recipient (<=32 chars), text (<=250 chars)
//   op 152  "wwwbm"   SendBattleGameData      team0 score, team1 score, RemainingTime, record COUNT, 31-byte records
//   op 181  "bssssd"  SendTransmitSendSystem  type, from (<=32), to (<=32), title (<=30), content (<=200), unique id
// See HuxleySubsystem_04.NOTES.md for the cross-check against the server.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleySubsystem_04.types.h"
#include <time.h>

// The header's UHuxleySubsystem members now agree with the exe (checked: m_arnSendHanReport +0x3B8, m_emMMOState +0x435,
// m_SelectPlayer +0x450, m_ItemTransaction +0x454, m_NetworkTransaction +0x458), so no raw-offset accessors are needed.

// "GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected()" -- the guard the account-link senders use.
#define CLIENT_LINK_READY() (GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected())

// FTCHARToANSI + strncpy_s(Dest, DestSize, Ansi, _TRUNCATE), as the exe inlines it at every call site.
static FORCEINLINE void CopyAnsiTruncate(ANSICHAR* Dest, SIZE_T DestSize, const TCHAR* Src)
{
	strncpy_s(Dest, DestSize, TCHAR_TO_ANSI(Src), _TRUNCATE);
}

/*-----------------------------------------------------------------------------
	Battle backup (op 152): per-mode 31-byte player records
-----------------------------------------------------------------------------*/

// Shared tail of the four builders: Out.AddZeroed(Count) then memcpy the temp records over it. Returns 31 * Count.
static SIZE_T CopyBackupRecords(TArray<FBattleBackupPlayer>& Out, const FBattleBackupPlayer* Src, INT Count)
{
	SIZE_T Size = sizeof(FBattleBackupPlayer) * Count;
	Out.AddZeroed(Count);
	appMemcpy(Out.GetTypedData(), Src, Size);
	return Size;
}

// 0x111C9500  Radar mode (BZGameType 2). Records: base + radar activation/release/defence counts (PRI +0x508/+0x50C/+0x510)
// + the three radar BPs (PRI +0x650/+0x654/+0x658), each truncated to a WORD.
// EXE QUIRK (reproduced): the temp record array is uninitialised memory; a record keeps whatever SetData did not write
// (everything, when SetData finds no world).
static SIZE_T BuildBackupPlayers_Radar(TArray<FBattleBackupPlayer>& Out, AHuxleyGame* Game)
{
	AGameReplicationInfo* GRI = Game->GameReplicationInfo;
	INT Count = GRI->PRIArray.Num();
	TArray<FBattleBackupPlayer> Temp;
	Temp.Add(Count);
	for (INT i = 0; i < Game->GameReplicationInfo->PRIArray.Num(); i++)
	{
		AHuxleyRadarDomPlayerReplicationInfo* PRI = (AHuxleyRadarDomPlayerReplicationInfo*)Game->GameReplicationInfo->PRIArray(i);
		FBattleBackupPlayer& Rec = Temp(i);
		PlayerBackupDataWrapper_SetData((FPlayerBackupData*)&Rec, Game->BZGameType, PRI);
		Rec.wExtra[0] = (WORD)PRI->RadarActivationCount;
		Rec.wExtra[1] = (WORD)PRI->RadarReleaseCount;
		Rec.wExtra[2] = (WORD)PRI->RadarDefenceCount;
		Rec.wExtra[3] = (WORD)PRI->RadarDomBP;
		Rec.wExtra[4] = (WORD)PRI->RadarReleaseBP;
		Rec.wExtra[5] = (WORD)PRI->RadarDefenceBP;
	}
	return CopyBackupRecords(Out, Temp.GetTypedData(), Count);
}

// 0x111C9660  Pickup mode (BZGameType 3). Base + PartsPickupCount (PRI +0x520) + PartsPickupBP (PRI +0x650).
// EXE QUIRK (reproduced): wExtra[2..5] (record bytes 23-30) are never written - uninitialised heap bytes go on the wire.
static SIZE_T BuildBackupPlayers_Pickup(TArray<FBattleBackupPlayer>& Out, AHuxleyGame* Game)
{
	AGameReplicationInfo* GRI = Game->GameReplicationInfo;
	INT Count = GRI->PRIArray.Num();
	TArray<FBattleBackupPlayer> Temp;
	Temp.Add(Count);
	for (INT i = 0; i < Game->GameReplicationInfo->PRIArray.Num(); i++)
	{
		AHuxleyPickupPlayerReplicationInfo* PRI = (AHuxleyPickupPlayerReplicationInfo*)Game->GameReplicationInfo->PRIArray(i);
		FBattleBackupPlayer& Rec = Temp(i);
		PlayerBackupDataWrapper_SetData((FPlayerBackupData*)&Rec, Game->BZGameType, PRI);
		Rec.wExtra[0] = (WORD)PRI->PartsPickupCount;
		Rec.wExtra[1] = (WORD)PRI->PartsPickupBP;
	}
	return CopyBackupRecords(Out, Temp.GetTypedData(), Count);
}

// 0x111C9790  CTF mode (BZGameType 4). Base + capture/return/goal flag counts (PRI +0x514/+0x518/+0x51C) + their BPs
// (PRI +0x650/+0x654/+0x658).
static SIZE_T BuildBackupPlayers_CTF(TArray<FBattleBackupPlayer>& Out, AHuxleyGame* Game)
{
	AGameReplicationInfo* GRI = Game->GameReplicationInfo;
	INT Count = GRI->PRIArray.Num();
	TArray<FBattleBackupPlayer> Temp;
	Temp.Add(Count);
	for (INT i = 0; i < Game->GameReplicationInfo->PRIArray.Num(); i++)
	{
		AHuxleyCTFPlayerReplicationInfo* PRI = (AHuxleyCTFPlayerReplicationInfo*)Game->GameReplicationInfo->PRIArray(i);
		FBattleBackupPlayer& Rec = Temp(i);
		PlayerBackupDataWrapper_SetData((FPlayerBackupData*)&Rec, Game->BZGameType, PRI);
		Rec.wExtra[0] = (WORD)PRI->CaptureFlagCount;
		Rec.wExtra[1] = (WORD)PRI->ReturnFlagCount;
		Rec.wExtra[2] = (WORD)PRI->GoalFlagCount;
		Rec.wExtra[3] = (WORD)PRI->CaptureFlagBP;
		Rec.wExtra[4] = (WORD)PRI->ReturnFlagBP;
		Rec.wExtra[5] = (WORD)PRI->GoalFlagBP;
	}
	return CopyBackupRecords(Out, Temp.GetTypedData(), Count);
}

// 0x111C98F0  every other mode: base part only (wExtra is uninitialised memory, as in the Pickup builder).
static SIZE_T BuildBackupPlayers_Base(TArray<FBattleBackupPlayer>& Out, AHuxleyGame* Game)
{
	AGameReplicationInfo* GRI = Game->GameReplicationInfo;
	INT Count = GRI->PRIArray.Num();
	TArray<FBattleBackupPlayer> Temp;
	Temp.Add(Count);
	for (INT i = 0; i < Game->GameReplicationInfo->PRIArray.Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* PRI = (AHuxleyMultiPlayerReplicationInfo*)Game->GameReplicationInfo->PRIArray(i);
		PlayerBackupDataWrapper_SetData((FPlayerBackupData*)&Temp(i), Game->BZGameType, PRI);
	}
	return CopyBackupRecords(Out, Temp.GetTypedData(), Count);
}

// 0x111CAB40  (vtable +376, slot 94; execSendBattleGameData 0x11145170)  Battle backup for host migration: op 152.
// Only runs in MMO state 5 (MMO_STATE_BRT). The record builder is chosen by BZGameType: 2 Radar, 3 Pickup, 4 CTF, else base.
// The 4th wire field is the record COUNT (TArray::Num), not a "backup type".
// EXE QUIRKS (reproduced): the active link is used without a null / IsConnected check; the "NotBattleState" log also fires
// when the client link is not ready (it prints the state either way).
void UHuxleySubsystem::SendBattleGameData()
{
	if (!CLIENT_LINK_READY() || m_emMMOState != MMO_STATE_BRT)
	{
		GLog->Logf(TEXT("[ djaakpig, HuxleySubsystem::SendBattleGameData()] NotBattleState: %d"), m_emMMOState);
	}
	else if (GWorld && GWorld->GetWorldInfo())
	{
		AHuxleyGame* Game = (AHuxleyGame*)GWorld->GetWorldInfo()->Game;
		if (Game && Game->GameReplicationInfo)
		{
			AGameReplicationInfo* GRI = Game->GameReplicationInfo;
			INT nTeamScore0 = 0;
			INT nTeamScore1 = 0;
			if (Game->bTeamGame)
			{
				if (GRI->Teams[0] && GRI->Teams[1])
				{
					nTeamScore0 = (INT)GRI->Teams[0]->Score;
					nTeamScore1 = (INT)GRI->Teams[1]->Score;
				}
				else
				{
					GLog->Logf(TEXT("[ djaakpig, HuxleySubsystem::BackupBattleGameData()] This is TeamGame but TeamArray is NoneObject"));
				}
			}
			TArray<FBattleBackupPlayer> Records;
			SIZE_T Size;
			switch (Game->BZGameType)
			{
				case 2:  Size = BuildBackupPlayers_Radar(Records, Game);  break;
				case 3:  Size = BuildBackupPlayers_Pickup(Records, Game); break;
				case 4:  Size = BuildBackupPlayers_CTF(Records, Game);    break;
				default: Size = BuildBackupPlayers_Base(Records, Game);   break;
			}
			g_lpActiveTcpLink->Send(152, "wwwbm", nTeamScore0, nTeamScore1, GRI->RemainingTime, Records.Num(), Records.GetTypedData(), (INT)Size);
		}
		else
		{
			GLog->Logf(TEXT("[ djaakpig] HuxleyGame( GRI) is NoneObject"));
		}
	}
	else
	{
		GLog->Logf(TEXT("[djaakpig, HuxleySubsystem::BackupBattleGameData()] MPRI is NoneObject"));
	}
}

/*-----------------------------------------------------------------------------
	Build configuration helpers (registry key for the NPT value)
-----------------------------------------------------------------------------*/

// 0x111C9A90 (with 0x111C9A40, the FString copy of g_strBuildConfig)  case-insensitive compare of the configuration name.
static UBOOL IsBuildConfig(const TCHAR* Name)
{
	FString Config = g_strBuildConfig;
	return appStricmp(*Config, Name) == 0;
}

// 0x111C9B40 / 0x111C9B60 / 0x111C9B80  (no callers in the exe)
static UBOOL IsBuildConfigRelease()   { return IsBuildConfig(TEXT("Release")); }
static UBOOL IsBuildConfigReleaseRC() { return IsBuildConfig(TEXT("ReleaseRC")); }
static UBOOL IsBuildConfigService()   { return IsBuildConfig(TEXT("Service")); }

// 0x111C9BA0  HKCU sub key of the game's settings for the current configuration. An unknown configuration returns L"" (the
// exe returns the address of an empty wide string, 0x11F9DC7C).
static const TCHAR* GetRegistryKeyPath()
{
	if (IsBuildConfig(TEXT("Release")))
		return TEXT("Software\\Webzen\\HuxleyTheDystopia_KR\\");
	if (IsBuildConfig(TEXT("ReleaseRC")))
		return TEXT("Software\\Webzen\\HuxleyTheDystopia_KRC\\");
	if (!IsBuildConfig(TEXT("Service")))
		return TEXT("");
	return TEXT("Software\\Webzen\\HuxleyTheDystopia\\");
}

/*-----------------------------------------------------------------------------
	UHuxleySubsystem
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111CA0C0  (vtable +288, slot 72; the header declares Init non-virtual, see .decls)  Creates the three helper objects the
// script menus use and runs their script Init: SetEngine(GEngine) on this; m_SelectPlayer (Init()), m_ItemTransaction
// (Init(this)), m_NetworkTransaction (Init(this)). Then clears m_arnSendHanReport and runs the base subsystem Init
// (0x10918580), ignoring what it returns. Always returns TRUE.
// Each Init is a script `native event`, so the exe dispatches through FindFunctionChecked + ProcessEvent (generated event
// wrappers: eventSetEngine, UHuxleyPlayerWrapper::eventInit, UHuxleyItemTransaction/UHuxleyNetworkTransaction::eventInit).
// The three casts (0x11121D80, 0x111C9080, 0x111C92C0) are CastChecked<> instantiations.
UBOOL UHuxleySubsystem::Init()
{
	eventSetEngine(GEngine);

	m_SelectPlayer = CastChecked<UHuxleyPlayerWrapper>(ConstructObject<UObject>(UHuxleyPlayerWrapper::StaticClass(), this));
	m_SelectPlayer->eventInit();

	m_ItemTransaction = CastChecked<UHuxleyItemTransaction>(ConstructObject<UObject>(UHuxleyItemTransaction::StaticClass(), this));
	m_ItemTransaction->eventInit(this);

	m_NetworkTransaction = CastChecked<UHuxleyNetworkTransaction>(ConstructObject<UObject>(UHuxleyNetworkTransaction::StaticClass(), this));
	m_NetworkTransaction->eventInit(this);

	for (INT i = 0; i < 7; i++)
		m_arnSendHanReport[i] = 0;

	UOnlineSubsystemGameSpy::Init();
	return TRUE;
}
#endif

// 0x111CA2F0  (execByteArray2String 0x11167670)  Read a NUL-terminated byte string out of arData starting at nIndex and widen
// every byte to a TCHAR (no code-page conversion). Returns the index to continue from.
// EXE QUIRKS (reproduced): (1) no bounds check on arData; (2) the returned index is nIndex + 2*length for a non-empty string
// (it adds the FString's Num, length+1, to the advanced index and subtracts 1) instead of nIndex + length + 1 - the script
// cannot step to the byte after the NUL with it; for an empty string it returns nIndex (the NUL is not skipped).
INT UHuxleySubsystem::ByteArray2String(const TArray<BYTE>& arData, INT nIndex, FString& strResult)
{
	// The exe grows the out FString's own character array (FString is a TArray<TCHAR> whose Num includes the NUL); the
	// protected base is not reachable here, so the same array is built in a plain TArray and copied into the FString.
	TArray<TCHAR> Chars;
	INT nPos = nIndex;
	BYTE byChar = arData.GetTypedData()[nPos];
	while (byChar)
	{
		INT nLen = Chars.Num();
		INT nAt = (nLen <= 0) ? 0 : nLen - 1;
		Chars.Add((nLen <= 0) ? 2 : 1);
		Chars(nAt) = (TCHAR)byChar;
		Chars(nAt + 1) = 0;
		byChar = arData.GetTypedData()[nPos + 1];
		nPos++;
	}
	strResult = Chars.Num() ? FString(Chars.GetTypedData()) : FString(TEXT(""));
	if (Chars.Num() != 0)
		return Chars.Num() + nPos - 1;
	return nPos;
}

// 0x111CA420  (execIpAddrToString 0x11167880)  "%i.%i.%i.%i" of nIP, nIP>>8, nIP>>16, nIP>>24.
// EXE BUG (reproduced, confirmed in the disassembly): the shifted values are not masked with 0xFF, so only the last field is an
// octet; a packed address a|b<<8|c<<16|d<<24 prints as "<nIP>.<nIP>>8>.<nIP>>16>.<d>". The script feeds this into Connect()
// (HuxleyPCMMOUIInteraction.OnSelectServer), so the receiver (SetServerAddress) must cope with it.
FString UHuxleySubsystem::IpAddrToString(INT nIP)
{
// OBSERVED: the retail client logs "Connecting... (127.0.0.1:45406)" through this exact script path (OnSelectServer ->
// Connect(IpAddrToString(nIP))), so its output is a correct dotted address even though the asm shows unmasked shifts; we mask.
	return FString::Printf(TEXT("%i.%i.%i.%i"), (INT)(nIP & 0xFF), (INT)((nIP >> 8) & 0xFF), (INT)((nIP >> 16) & 0xFF), (INT)((nIP >> 24) & 0xFF));
}

// 0x111CA460  (execGetWebID 0x11167970)  copy of g_strWebID.
FString UHuxleySubsystem::GetWebID()
{
	return g_strWebID;
}

// 0x111CA4B0  (execGetWebKey 0x11167A30)  copy of g_strWebKey.
FString UHuxleySubsystem::GetWebKey()
{
	return g_strWebKey;
}

// 0x111CA500  (execGetGameString 0x11167AF0)  copy of g_strGameString.
FString UHuxleySubsystem::GetGameString()
{
	return g_strGameString;
}

// 0x111CA550  (execSetNewAuthString 0x111442B0)  Ask the launcher for a fresh auth string (GetAuthString import) and store it
// as the web key. On failure the localised "GetAuthString Failed" is shown in a message box, but the (empty / partial) buffer
// is stored anyway. The message is used as the printf format (no "%s"), as in the exe.
void UHuxleySubsystem::SetNewAuthString()
{
	ANSICHAR String[2048];
	appMemzero(String, sizeof(String));
	if (GetAuthString(String, 2048))
	{
		FString Msg = LocalizeError(TEXT("GetAuthString Failed"), TEXT("Launch"));
		appMsgf(AMT_OK, *Msg);
	}
	g_strWebKey = FString(ANSI_TO_TCHAR(String));
}

// 0x111CA680  (execHanRepot 0x111442E0)  Send each Han report type at most once per session: m_arnSendHanReport[emType] latches.
// EXE QUIRK (reproduced): emType (a BYTE) is not range-checked against the 7 slots.
void UHuxleySubsystem::HanRepot(BYTE emType, INT nCode)
{
	if (!m_arnSendHanReport[emType])
	{
		m_arnSendHanReport[emType] = 1;
		SendHanReport(nCode);
	}
}

// 0x111CA6B0  (execSetNetworkBandwidth 0x11149E40)  Stores the value as the DWORD "NPT" under HKCU\<GetRegistryKeyPath()>
// (opened, else created). SendConnect later reports this registry value to the server. The exe's 1-byte "Data" parameter
// is a full 32-bit stdcall slot, and RegSetValueEx writes 4 bytes from it, so the whole INT is stored.
void UHuxleySubsystem::SetNetworkBandwidth(INT InBandwidth)
{
	HKEY hKey;
	DWORD dwDisposition;
	LONG Result = RegOpenKeyExW(HKEY_CURRENT_USER, GetRegistryKeyPath(), 0, KEY_WRITE, &hKey);
	if (Result != ERROR_SUCCESS)
		Result = RegCreateKeyExW(HKEY_CURRENT_USER, GetRegistryKeyPath(), 0, 0, 0, KEY_WRITE, 0, &hKey, &dwDisposition);
	if (Result == ERROR_SUCCESS)
	{
		RegSetValueExW(hKey, L"NPT", 0, REG_DWORD, (const BYTE*)&InBandwidth, 4);
		RegCloseKey(hKey);
	}
}

// 0x111CA730  (execSendWebLogin 0x11144670)  op 5 "ss": WebID, then WebKey. The server reads op 5 as LoginRequest (id, pwd).
void UHuxleySubsystem::SendWebLogin()
{
	if (CLIENT_LINK_READY())
	{
		FString strWebKey = GetWebKey();
		FString strWebID = GetWebID();
		g_lpClientTcpLink->Send(5, "ss", TCHAR_TO_ANSI(*strWebID), TCHAR_TO_ANSI(*strWebKey));
	}
}

// 0x111CA8D0  (execSendChat 0x111680B0)  op 21 "bss": chat type, recipient name (truncated to 32 chars), text (250 chars).
// The text goes through UHuxleyWordFilter::SwearFilter (0x11171AA0, on the class default object) unless it starts with '/'
// and the player's nUserStatus (m_SelectPlayer->m_stPlayer, +0x28 into F_Player_) is >= 100 (GM/admin): then it is sent raw.
// Nothing is sent for an empty message. EXE QUIRK (reproduced): m_SelectPlayer is dereferenced without a null check.
void UHuxleySubsystem::SendChat(BYTE eInChatType, const FString& strTo, const FString& strMessage)
{
	if (strMessage.Len() > 0)
	{
		FString strSend;
		if (strMessage[0] == TEXT('/') && m_SelectPlayer->m_stPlayer.nUserStatus >= 100)
		{
			strSend = strMessage;
		}
		else
		{
			UHuxleyWordFilter* pFilter = Cast<UHuxleyWordFilter>(UHuxleyWordFilter::StaticClass()->GetDefaultObject());
			strSend = pFilter->SwearFilter(strMessage);
		}
		ANSICHAR szTo[33] = { 0 };
		CopyAnsiTruncate(szTo, 33, *strTo);
		ANSICHAR szMessage[251] = { 0 };
		CopyAnsiTruncate(szMessage, 251, *strSend);
		if (CLIENT_LINK_READY())
		{
			g_lpClientTcpLink->Send(21, "bss", eInChatType, szTo, szMessage);
		}
	}
}

// 0x111CAD40  appGameConfigDir() * "UserProfile"  (0x10974410 = appGameDir() + "Config\\"; 0x1090B4F0 = FString::operator*).
// Unlike the engine's OnlineSubsystemPC there is no per-player name or extension: one file for every player.
static FString CreateProfileName()
{
	return appGameConfigDir() * TEXT("UserProfile");
}

// 0x111CADC0  (execSendTransmitSendSystem 0x111697D0)  op 181 "bssssd": type, from (32), to (32), title (30), content (200), id.
// When nUnique is 0 the id becomes appStrihash(strFromName + strTitle + strContent): 0x1090B5D0 is FString operator+ (copy, then
// append 0x1090B420) and 0x10906760 is appStrihash (reflected GCRCTable, init 0 - the FName hash). Ours used appStrCrcCaps of a
// path-joined string, so scripted mail ids never matched retail's and the server's duplicate check let every tutorial mail through
// again (6 op205 arrivals -> HuxleyPCMMOHUD Callback_TransmitArrive 'ChatMenu' warnings after the sim center load).
void UHuxleySubsystem::SendTransmitSendSystem(BYTE emType, const FString& strFromName, const FString& strToName, const FString& strTitle, const FString& strContent, INT nUnique)
{
	ANSICHAR szFrom[33] = { 0 };
	CopyAnsiTruncate(szFrom, 33, *strFromName);
	ANSICHAR szTo[33] = { 0 };
	CopyAnsiTruncate(szTo, 33, *strToName);
	ANSICHAR szTitle[31] = { 0 };
	CopyAnsiTruncate(szTitle, 31, *strTitle);
	ANSICHAR szContent[201] = { 0 };
	CopyAnsiTruncate(szContent, 201, *strContent);
	DWORD dwUnique = (DWORD)nUnique;
	if (!dwUnique)
	{
		dwUnique = appStrihash(*((strFromName + strTitle) + strContent));
	}
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(181, "bssssd", emType, szFrom, szTo, szTitle, szContent, dwUnique);
	}
}

// 0x111CB120  (execGetTimeString 0x11169D10)  Local time of a 32-bit time stamp as "%Y/%m/%d/%H:%M:%S" (slashes also between
// date and time). EXE QUIRK (reproduced): the 64-character output buffers are given a size of 128 (0x80) to wcsftime/strftime;
// the 19-character result fits. 64BIT: __time64_t already; the INT parameter is sign-extended.
FString UHuxleySubsystem::GetTimeString(INT nSecond)
{
	__time64_t Time = nSecond;
	wchar_t Buffer[64];
	Buffer[0] = 0;
	struct tm Tm;
	_localtime64_s(&Tm, &Time);
	if (GUnicode)
	{
		wcsftime(Buffer, 0x80, L"%Y/%m/%d/%H:%M:%S", &Tm);
	}
	else
	{
		CHAR String[64];
		appMemzero(String, sizeof(String));
		strftime(String, 0x80, "%Y/%m/%d/%H:%M:%S", &Tm);
		wcscpy_s(Buffer, 0x40, (const wchar_t*)ANSI_TO_TCHAR(String));
	}
	return FString((const TCHAR*)Buffer);
}

// 0x111CB870  (vtable +388, slot 97)  Same flow as the engine's UOnlineSubsystemPC::WriteProfileSettings: the profile is serialised
// with FProfileSettingsWriter (compressed, SHA-1 signed) and written to CreateProfileName(). Differences from the engine copy:
// the file name above, and no WriteProfileSettings delegate is triggered. AsyncState (profile +132): 0 none, 2 write.
// EXE QUIRKS (reproduced): when ProfileSettings is NULL and no profile is cached yet, the cleanup dereferences a NULL
// CachedProfile (crash); a rejected second write (write in flight) still resets the in-flight state to 0.
UBOOL UHuxleySubsystem::WriteProfileSettings(BYTE LocalUserNum, UOnlineProfileSettings* ProfileSettings)
{
	DWORD Return = E_FAIL;
	if (CachedProfile && CachedProfile->AsyncState)
	{
		debugf(NAME_Error, TEXT("Can't write profile as an async profile task is already in progress for player (%d)"), LocalUserNum);
		CachedProfile->AsyncState = 0;
		return FALSE;
	}
	if (!ProfileSettings)
	{
		debugf(NAME_Error, TEXT("Can't write a null profile settings object"));
		CachedProfile->AsyncState = 0;
		return FALSE;
	}
	CachedProfile = ProfileSettings;
	CachedProfile->AsyncState = 2;
	CachedProfile->AppendVersionToSettings();		// vtable +348
	FProfileSettingsWriter Writer(TRUE);
	if (Writer.SerializeToBuffer(CachedProfile->ProfileSettings))
	{
		FArchive* FileWriter = GFileManager->CreateFileWriter(*CreateProfileName(), 0, GNull);
		if (FileWriter)
		{
			FileWriter->Serialize((void*)Writer.GetFinalBuffer(), Writer.GetFinalBufferLength());
			delete FileWriter;
		}
		CachedProfile->AsyncState = 0;
		Return = S_OK;
	}
	else
	{
		debugf(NAME_DevOnline, TEXT("Failed to write profile data for %s"), *LoggedInPlayerName);
		CachedProfile->AsyncState = 0;
	}
	if (Return != ERROR_IO_PENDING)
		CachedProfile->AsyncState = 0;
	return Return == S_OK || Return == ERROR_IO_PENDING;
}
