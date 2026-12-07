// HuxleySubsystem_05.types.h - C++-only types used by huxleysubsystem.cpp slice 05 (functions idx 312-342).
// No .uc source: the in-game-shop script object model (CShopCategory / CShopPackage / CShopProduct and the three tables that
// hold them) that UHuxleySubsystem::LoadShopScript (0x111CE110) walks, and the packed result blocks of the three
// SendBattleResult / SendQuestResult / SendPlayerQuestResult senders.
// The shop classes are MSVC-STL based (checked iterators, std::map / std::vector inside); only the offsets LoadShopScript
// uses are modelled, the rest is opaque. Their methods are declared here and implemented elsewhere in the exe
// (0x1195xxxx, shop client library); names are ours (RTTI gives only the class names CShopCategory/CShopPackage/CShopProduct).
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleySubsystem_02.types.h"      // FIGSShopManager
#include <vector>
#include <map>
#include <time.h>

#ifndef RECOMP_TYPE_HuxleySubsystem05
#define RECOMP_TYPE_HuxleySubsystem05

#pragma pack(push, 1)
// One 3-byte record of the per-player result packets: {inventory, cell, durability} (the 27-byte block = 4 weapons + 5 armors).
struct FResultDurability { BYTE Inven; BYTE Cell; BYTE Durability; };
// One 3-byte weapon-use record (the 12-byte block, one per weapon slot): {category = index % 1000 / 100, kills (WORD)}.
struct FResultWeaponUse  { BYTE Category; WORD Kills; };
// The 48-byte "summary" block (op 3 / 114 / 60). Offsets confirmed against the exe's stores; names are ours except where the
// server (BattleResultRequest.cs) already names them.
struct FResultSummary
{
	INT  nPID;          // +0
	BYTE Unused4;       // +4   never written, stays 0
	BYTE GameType;      // +5   battle: AHuxleyGame::BZGameType (+0x366); quest senders: constant 11
	INT  bWinner;       // +6   PRI->bIsWinTeam
	INT  Kills;         // +10  battle: PRI->Kills (+0x234, APlayerReplicationInfo); quest: PRI->EnemyKills (+0x4F4)
	INT  Deaths;        // +14  (INT)PRI->Deaths (+0x1C8)
	INT  AssistSum;     // +18  Leader+Medic+Hacking+Repair points + EventHealingCount
	INT  ObjectiveSum;  // +22  RadarActivation+Release+Defence + CaptureFlag+ReturnFlag+GoalFlag + PartsPickup
	INT  PlayTime;      // +26  PRI->BattlePlayTime (+0x55C), bit copy
	INT  LevelBP;       // +30  battle: GRI->GetEncodeInt(1, PRI->LevelBP); quest: raw PRI->LevelBP (+0x30C)
	INT  Lunarites;     // +34  PRI->LunarOreAmount (+0x360)
	INT  HeadShots;     // +38  PRI->EventHeadShotCount (+0x404)
	INT  Heals;         // +42  PRI->EventHealingCount (+0x408)
	WORD QT;            // +46  (WORD)PRI->QT (+0x31C)
};                      // 48
#pragma pack(pop)
// The 104-byte "detail" block: 26 INTs (see SendBattleResult for the order).
struct FResultDetail { INT Value[26]; };

// ---------------------------------------------------------------------------------------------------------------------
// Shop script model (names ours). Retail: CShopCategory / CShopPackage / CShopProduct (RTTI names) and the three table classes
// CShopCategoryList / CShopPackageList / CShopProductList (MSVC 2008 std::map / std::multimap + std::vector<int>), owned by the
// CShopList script object (0x119591B0). The members are the exe's, the std containers are modelled with the standard ones.
// Implemented in HuxleySubsystem_ShopLib.cpp.
// ---------------------------------------------------------------------------------------------------------------------
class CShopCategory
{
public:
	CShopCategory();                       // 0x11953F50 (the exe leaves Name/ids uninitialised; here everything is zero)
	~CShopCategory();                      // 0x11953FC0
	void  BeginCategoryList();             // 0x11953D10  iterate the child-category id vector (retail +156)
	UBOOL NextCategory(INT* pOutSeq);      // 0x11953D40  next id; 0 at the end
	void  BeginPackageList();              // 0x11953DE0  iterate the package id vector (retail +180)
	UBOOL NextPackage(INT* pOutSeq);       // 0x11953E10
	void  AddCategory(INT Seq);            // 0x118387D0 on the +156 vector
	void  AddPackage(INT Seq);             // 0x11954080 (vector +180)

	INT   ProductDisplaySeq;               // +4
	ANSICHAR Name[128];                    // +8
	INT   EventFlag;                       // +136
	INT   OpenFlag;                        // +140
	INT   ParentProductDisplaySeq;         // +144
	INT   DisplayOrder;                    // +148
	INT   bRoot;                           // +152
	std::vector<INT> CategoryIds;          // +156 child category ids
	size_t CategoryIter;                   // +172/+176: iterator state (container, current)
	std::vector<INT> PackageIds;           // +180 package ids
	size_t PackageIter;                    // +196/+200
};

class CShopPackage
{
public:
	CShopPackage();                        // 0x11954410 (LeftCount = -1; the exe leaves the rest uninitialised, here zero)
	~CShopPackage();                       // 0x11954490
	void  BeginPriceSeqList();             // 0x11954280  iterate the price-seq vector (retail +4088)
	UBOOL NextPriceSeq(INT* pOut);         // 0x11954370
	void  BeginProductSeqList();           // 0x119540F0  iterate the product-seq vector (retail +4064)
	UBOOL NextProductSeq(INT* pOut);       // 0x119541E0

	INT   CategorySeq;                     // +4   first script field (the category the package is listed in)
	INT   ViewOrder;                       // +8
	INT   PackageProductSeq;               // +12
	ANSICHAR PackageProductName[512];      // +16
	INT   PackageProductType;              // +528
	INT   Price;                           // +532
	ANSICHAR Description[2048];            // +536   '#' stands for a line break
	ANSICHAR Caution[1024];                // +2584
	INT   SalesFlag;                       // +3608
	INT   GiftFlag;                        // +3612
	struct tm SalesStart;                  // +3616  (36 bytes) sales period, 14-digit YYYYMMDDhhmmss -> mktime
	struct tm SalesEnd;                    // +3652
	INT   CapsuleFlag;                     // +3688
	INT   CapsuleCount;                    // +3692
	ANSICHAR ProductCashName[256];         // +3696
	ANSICHAR PricUnitName[64];             // +3952  (sic: the script struct spells it PricUnitName)
	INT   DeleteFlag;                      // +4016
	INT   EventFlag;                       // +4020
	INT   ProductAmount;                   // +4024
	ANSICHAR InGamePackageID[20];          // +4028
	INT   ProductCashSeq;                  // +4048
	INT   PriceCount;                      // +4052
	BYTE  DeductMileageFlag;               // +4056
	INT   LeftCount;                       // +4060
	std::vector<INT> ProductSeqs;          // +4064 (first +4068)
	size_t ProductSeqIter;                 // +4080/+4084
	std::vector<INT> PriceSeqs;            // +4088 (first +4092)
	size_t PriceSeqIter;                   // +4104/+4108
};

class CShopProduct
{
public:
	CShopProduct();                        // 0x119509C0 (only sets the vtable; here zeroed)
	~CShopProduct();                       // 0x119509D0
	INT   ProductSeq;                      // +4
	ANSICHAR Name[128];                    // +8
	ANSICHAR Text1[128];                   // +136
	ANSICHAR Text2[512];                   // +264
	ANSICHAR Text3[64];                    // +776
	INT   Num[8];                          // +840..+868
	ANSICHAR Value[32];                    // +872  the item-index text that LoadShopScript runs atoi() on (retail field: 20 bytes)
	INT   Num2[3];                         // +892..+900
};

// CShopCategoryList (0x11957E00): std::map<INT, CShopCategory> keyed by ProductDisplaySeq + the insertion-order id vector (+24).
class CShopCategoryTable
{
public:
	CShopCategoryTable();
	void  Clear();                                  // 0x119578E0
	void  Insert(const CShopCategory& Category);    // vtable slot 0 0x11958140 (map insert; a new non-root category is added to its parent's child list)
	UBOOL AddPackage(INT CategorySeq, INT PackageSeq); // 0x11957560
	void  BeginCategories();                        // 0x11957110 (map order = ascending seq)
	UBOOL NextCategory(CShopCategory* pOut);        // 0x11957B70 (copies the current value into *pOut)
	UBOOL FindCategory(INT Seq, CShopCategory* pOut); // 0x11957950
	std::map<INT, CShopCategory> Map;               // +4
	std::map<INT, CShopCategory>::iterator Iter;    // +16/+20
	std::vector<INT> Order;                         // +24
};
// CShopPackageList (0x119565A0): std::map<INT, CShopPackage> keyed by PackageProductSeq (+12).
class CShopPackageTable
{
public:
	void  Clear();                                  // 0x11955F60
	void  Insert(const CShopPackage& Package);      // vtable slot 0 0x119568E0
	UBOOL FindPackage(INT Seq, CShopPackage* pOut); // 0x11955FD0
	std::map<INT, CShopPackage> Map;
};
// CShopProductList (0x11952640): std::multimap<INT, CShopProduct> keyed by ProductSeq (+4).
class CShopProductTable
{
public:
	CShopProductTable();
	void  Clear();                         // 0x11952440
	void  Insert(const CShopProduct& Product);      // vtable slot 0 0x11952470
	void  BeginProducts(INT ProductSeq);   // 0x11951FA0 (equal_range of the key; held inside the table)
	UBOOL NextProduct(CShopProduct* pOut); // 0x11952220
	std::multimap<INT, CShopProduct> Map;
	std::multimap<INT, CShopProduct>::iterator Cur, End;
};
// CShopList (vftable 0x121A3350, ctor 0x119591B0): the three tables. Deleting destructor slot 0 0x11959610 -> 0x119593A0.
struct CShopScript
{
	CShopScript();
	~CShopScript();
	CShopCategoryTable* Categories;        // +4
	CShopPackageTable*  Packages;          // +8
	CShopProductTable*  Products;          // +12
};

// The result object of the shop library (CResult, 2056 bytes: error code, sub code, 1024 wchar message; ctor 0x11AF5830 =
// "Successed"). The download / parse calls return it by value; ShopDownloadResult_IsOk tests the two codes.
struct FShopDownloadResult
{
	INT   Code;
	INT   SubCode;
	WCHAR Message[1024];
	FShopDownloadResult();                 // 0x11AF5830 (0, 0, L"Successed")
};
extern UBOOL ShopDownloadResult_IsOk(const FShopDownloadResult* Result);                 // 0x11AF57A0
// 0x119533B0 thiscall(manager, out result, BYTE bForce): obtain the script files (download when bForce or the versioned local
// copy is incomplete) and parse them into the manager's script; result.IsOk() tells whether it worked.
extern void IGSShopManager_GetScript(FIGSShopManager* Manager, FShopDownloadResult* Out, BYTE bForce);

#endif
