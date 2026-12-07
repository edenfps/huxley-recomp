// HuxleyGap_01.types.h - types for the tail of huxleyaieditormenu.cpp (the Huxley AI Kismet editor's "New object" menu).
// None of these exist in the reference engine headers: wxWidgets is not in the include path at all, so the wx types are
// minimal declaration-only stand-ins (enough to compile; they are never linked). Layouts are the 3240 exe's (32-bit).
// To be merged into one header later.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

// ---------------------------------------------------------------------------------------------------------------
// wxWidgets stand-ins (wx 2.x Unicode build; wxString is a single pointer, wxMenu is allocated as 116 bytes)
// ---------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_wxString
#define RECOMP_TYPE_wxString
class wxString
{
public:
    wxString(const TCHAR* psz);                 // 0x1109xxxx wxString::wxString(const wchar_t*)
    ~wxString();
private:
    TCHAR* m_pchData;                           // wxString = one pointer to the refcounted data
};
extern const TCHAR* wxEmptyString;              // wx global (const wxChar*)
#endif

#ifndef RECOMP_TYPE_wxMenu
#define RECOMP_TYPE_wxMenu
class wxMenuBase
{
public:
    virtual ~wxMenuBase();
    // wxMenuBase::Append(id, item, submenu, help)
    void* Append(INT Id, const wxString& Item, class wxMenu* Submenu, const wxString& Help);
    // wxMenuBase::Append(id, item, help, checkable)
    void* Append(INT Id, const wxString& Item, const wxString& Help, UBOOL bCheckable = 0);
    void* AppendSeparator();
protected:
    BYTE m_Base[0x70];                          // wxMenu is 116 bytes in total
};
class wxMenu : public wxMenuBase
{
public:
    wxMenu(long Style = 0);
};
#endif

// ---------------------------------------------------------------------------------------------------------------
// The exe's pre-2008 TMap (what script `map{}` / RECOMP_MAP_MIRROR mirrors by size): 20 bytes
//   +0 Pairs.Data  +4 Pairs.Num  +8 Pairs.Max  +12 Hash (INT*)  +16 HashCount (starts at 8)
// Pair = { INT HashNext; K Key; V Value }  (12 bytes for pointer keys, 20 for FString keys).
// Method bodies are template instantiations the linker placed in huxleyaieditormenu.cpp's neighbourhood (see NOTES).
// ---------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_TEdMapOld
#define RECOMP_TYPE_TEdMapOld
// Pointer-keyed map; Hash = GetTypeHash(Key). For UClass* keys the hash is Key ? Key->ObjectInternalInteger : 0.
template<class K, class V>
struct TEdMapOld
{
    struct FPair { INT HashNext; K Key; V Value; };
    TArray<FPair> Pairs;
    INT*          Hash;
    INT           HashCount;
    TEdMapOld() : Hash(NULL), HashCount(8) {}
    ~TEdMapOld();                               // frees Hash, then Pairs.Empty()
    V* Set(K Key, V Value);                     // UClass*->wxMenu*: 0x11103AB0; wxMenu*->TEdStrMap*: 0x11103B30
    V  FindRef(K Key) const;                    // wxMenu*->TEdStrMap*: 0x110FF850 (returns 0 when absent)
};

// FString-keyed map (keys compared with _wcsicmp, hashed with appStrihash).
template<class V>
struct TEdStrMap
{
    struct FPair { INT HashNext; FString Key; V Value; };
    TArray<FPair> Pairs;
    INT*          Hash;
    INT           HashCount;
    TEdStrMap() : Hash(NULL), HashCount(8) {}
    ~TEdStrMap();                               // 0x11107070 (Hash freed, then 0x11106DF0 = Pairs.Empty)
    V* Set(const TCHAR* Key, V Value);          // 0x11106A70 (find-or-add; add = 0x11103BC0)
    V  FindRef(const FString& Key) const;       // 0x110FF7B0
    INT Num() const { return Pairs.Num(); }
};
#endif

// ---------------------------------------------------------------------------------------------------------------
// The Huxley AI editor window (huxleyaieditor.cpp, the Huxley copy of WxKismet). Only the members this slice touches.
// ---------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_WxHuxleyAIEditor
#define RECOMP_TYPE_WxHuxleyAIEditor
class WxHuxleyAIEditor
{
public:
    BYTE            GAP_0[0x240];
    TArray<UClass*> SeqObjClasses;              // +0x240 (576)/+0x244 (580): all SequenceObject classes (WxKismet::SeqObjClasses)
    BYTE            GAP_24C[0x14];
    INT             NewGroupMenuID;             // +0x260 (608) command id of "New Huxley AI Group" (written by the menu ctor)
    void            Slot_110F1F20();            // 0x110F1F20 called at the end of the menu ctor (WxKismet::BuildSelectedActorLists equivalent; GUESS)
};
#endif

// ---------------------------------------------------------------------------------------------------------------
// WxMBHuxleyAIEditorNewObject : wxMenu  (Huxley copy of WxMBKismetNewObject). Vtable 0x11B83570-ish (IDB name
// WxMBHuxleyAIEditorNewObject::`vftable'); extra members start after the 116-byte wxMenu, the first 20 bytes of them unknown.
// ---------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_WxMBHuxleyAIEditorNewObject
#define RECOMP_TYPE_WxMBHuxleyAIEditorNewObject
class WxMBHuxleyAIEditorNewObject : public wxMenu
{
public:
    BYTE    GAP_74[0x14];                       // +0x74 unknown (not touched by the ctor)
    wxMenu* ActionMenu;                         // +0x88 (a1[34])  "New Huxley AI Action"
    wxMenu* ThinkMenu;                          // +0x8C (a1[35])  "New Huxley AI Think"
    wxMenu* EventMenu;                          // +0x90 (a1[36])  "New Huxley AI Event"
    wxMenu* VariableMenu;                       // +0x94 (a1[37])  "New Huxley AI Variable"

    WxMBHuxleyAIEditorNewObject(WxHuxleyAIEditor* Editor);   // 0x11108780
    void BuildMenus(WxHuxleyAIEditor* Editor);               // 0x11107160 (non-virtual, called once from the ctor)
};
#endif

// ---------------------------------------------------------------------------------------------------------------
// WxTreeCtrl (3240 layout has two extra TMaps the 490 header lacks) and WxAIEditorSequenceTreeCtrl. Declaration only:
// every function of these in the slice is compiler-generated (inline ctor/dtor, deleting dtor, wx dynamic-create).
// ---------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_WxAIEditorSequenceTreeCtrl
#define RECOMP_TYPE_WxAIEditorSequenceTreeCtrl
class wxTreeCtrl
{
public:
    virtual ~wxTreeCtrl();
    BYTE m_Base[404];                           // wxTreeCtrl is 408 bytes including the vptr (0x11453140 = its dtor)
};
class WxTreeCtrl : public wxTreeCtrl
{
public:
    void*          ContextMenu;                 // +0x198 (102) = 0   (order of this and bInSetFocus is a guess)
    INT            bInSetFocus;                 // +0x19C (103) = 0
    FMap_Mirror    MapA;                        // +0x1A0 (104..108) {0,0,0,0,8}  not in the 490 header
    FMap_Mirror    MapB;                        // +0x1B4 (109..113) {0,0,0,0,8}  not in the 490 header
    WxTreeCtrl();                               // 0x11106E80 (generated inline default ctor)
};
class WxAIEditorSequenceTreeCtrl : public WxTreeCtrl, public FSerializableObject
{
public:
    void*                 Unk1CC;               // +0x1CC (115) = 0
    TEdMapOld<void*,void*> ItemMap;             // +0x1D0 (116..120) {0,0,0,0,8}; value types unknown (dtor 0x11106CE0 -> 0x11101E30)
    WxAIEditorSequenceTreeCtrl();               // 0x11106F70 (generated)
    virtual ~WxAIEditorSequenceTreeCtrl();      // 0x11106D60 body, 0x11106F30 scalar deleting, 0x11106DE0 thunk
    virtual void Serialize(FArchive& Ar);
};
#endif
