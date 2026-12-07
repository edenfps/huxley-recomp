// HuxleySubsystem_02.types.h - types with no UnrealScript source that huxleysubsystem.cpp slice 02 needs.
// The in-game shop's download manager (global dword_123F1068, 0x123F1068). Created by 0x111C5B10 (this slice), deleted by
// UHuxleySubsystem::IGS_DeleteShopManager (0x111C35F0, slice 01: calls vtable slot 0 with flag 1 = deleting destructor,
// then clears the global and sets m_bNeedShopScriptDownload), read by LoadShopScript (+2244 = parsed script pointer).
// Names are ours. The exe object is 0x8C8 = 2248 bytes (CListManager members + pShopScript at +0x8C4); here the members live in FHxShopImpl.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#pragma pack(push, 4)

#ifndef RECOMP_TYPE_FIGSShopVersion
#define RECOMP_TYPE_FIGSShopVersion
// Three WORDs passed by value to FIGSShopManager::Init (6 bytes, occupies 8 on the stack): UHuxleySubsystem::m_stShopVersionInfo
// (nZone, nYear, nYearID) truncated to 16 bits each by LoadShopScript's call of 0x111C5B10.
struct FIGSShopVersion { WORD nZone; WORD nYear; WORD nYearID; };
#endif

#ifndef RECOMP_TYPE_FIGSShopManager
#define RECOMP_TYPE_FIGSShopManager
// The exe's CShopListManager (0x11953800, vftable 0x121A3190: slot 0 = deleting destructor 0x119537E0, slot 1 = ParseFiles 0x11953580)
// on top of CListManager (0x11952FB0). The connection settings, the file list and the downloader are kept in FHxShopImpl
// (HuxleySubsystem_ShopLib.cpp: std::string / std::vector members, as in the exe's MSVC 2008 object); pShopScript is the
// parsed script (CShopScript*, HuxleySubsystem_05.types.h) the callers read.
struct FHxShopImpl;
class FIGSShopManager
{
public:
    FIGSShopManager();                                                       // 0x11953800 (thiscall, returns this)
    virtual ~FIGSShopManager();                                              // slot 0 (deleting destructor)
    // 0x119529E0 (thiscall, ecx = manager, retn 0x24): bHttp = 1 selects port 80 (0 would select 21 = FTP) and forwards to
    // 0x11952810(bHttp, Host, Port, User, Password, RemotePath, LocalFile, 0, Version, TimeoutMs).
    void Init(INT bHttp, const ANSICHAR* Host, const ANSICHAR* User, const ANSICHAR* Password, const ANSICHAR* RemotePath,
              const ANSICHAR* LocalFile, FIGSShopVersion Version, INT TimeoutMs);
    FHxShopImpl* Impl;                                                       // exe: CListManager members +4 .. +0x8C0
    void* pShopScript;                                                       // +0x8C4 parsed script (CShopScript*, HuxleySubsystem_05); non-NULL once loaded (64BIT)
};
#endif

#pragma pack(pop)
