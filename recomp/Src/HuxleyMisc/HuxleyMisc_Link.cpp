// HuxleyMisc_Link.cpp - link wave 1 ("net"): globals of the HuxleyMisc slices that nobody defined.
//   * g_pServerPacketTypeFunctions: the 12-entry opcode table of CServerTcpLink (0x123F0F4C, filled in the exe by the start-up
//     routine 0x111AC320; a constant-initialised array here)
// (the cipher tables g_nEncryptTable / g_nDecryptTable are in HuxleyMisc_Link2.cpp)
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyMisc_01.types.h"

// handlers defined in HuxleyGap_06.cpp (opcodes 3, 7, 11)
extern void ServerProcBattleStart(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);   // 0x111AC010
extern void ServerProcBattleLevel(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);   // 0x111ABF00
extern void ServerProcOccupation(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);    // 0x111AB930

// 0x111AAF30 / 0x111AAF70 / 0x111AAF80: opcodes the server link ignores (nullsub_102/103/104)
static void ServerProcNull(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
}

// opcode -> handler (0x111AC320)
FServerPacketHandler g_pServerPacketTypeFunctions[12] =
{
	ServerProcVerify,				//  0  0x111AB2B0
	ServerProcNull,					//  1  0x111AAF30
	ServerProcClose,				//  2  0x111AAF40
	ServerProcBattleStart,			//  3  0x111AC010
	ServerProcPermissionRegister,	//  4  0x111AAF50
	ServerProcNull,					//  5  0x111AAF70
	ServerProcNull,					//  6  0x111AAF80
	ServerProcBattleLevel,			//  7  0x111ABF00
	ServerProcUpdateItem,			//  8  0x111AB320
	ServerProcSubItem,				//  9  0x111AB520
	ServerProcUpdateSkillSlot,		// 10  0x111AB710
	ServerProcOccupation,			// 11  0x111AB930
};

// FPlayerItem2::Alloc / Dealloc: static function pointers declared by the FPlayerItem2 structcpptext. The exe holds them in
// dword_123F1078 / dword_123F1074 and assigns them in the start-up routine 0x11C7D4F0 (bodies 0x111D99D0 / 0x111D9720 in
// HuxleyMisc_01.cpp); a constant initialiser does the same here.
extern void HuxleyItemSystem_AllocPlayerItem(FPlayerItem2* pPlayerItem);
extern void HuxleyItemSystem_DeallocPlayerItem(FPlayerItem2* pPlayerItem);
void (*FPlayerItem2::Alloc)(FPlayerItem2* pPlayerItem) = HuxleyItemSystem_AllocPlayerItem;
void (*FPlayerItem2::Dealloc)(FPlayerItem2* pPlayerItem) = HuxleyItemSystem_DeallocPlayerItem;
