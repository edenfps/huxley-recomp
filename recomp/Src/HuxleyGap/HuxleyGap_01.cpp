// HuxleyGap_01.cpp - unattributed functions idx 1-36 of decomp/huxleygap.tags.tsv (0x11106A70 .. 0x11137D40).
// Mostly the tail of huxleyaieditormenu.cpp (the Huxley AI Kismet editor's "New object" popup menu, wxWidgets), plus a few
// CClientTcpLink leftovers and ten per-class native-lookup walkers. Template instantiations, deleting dtors and the like
// are NOT written here; they are listed in HuxleyGap_01.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyGap_01.types.h"

// Editor-only: the AI Kismet editor menu is written against the 3240 editor's wx API; the game does not need it, so it
// compiles out unless HUXLEY_WITH_EDITOR is set.
#ifndef HUXLEY_WITH_EDITOR
#define HUXLEY_WITH_EDITOR 0
#endif

#if HUXLEY_WITH_EDITOR
// ================================================================================================================
// huxleyaieditormenu.cpp : WxMBHuxleyAIEditorNewObject
// ================================================================================================================

// Menu command ids. The exe uses these literals (decimal in the decompile). The two 27193/28194-based ranges are shared by
// the Think, Event and Variable sections; the Action section uses its own pair (+2002 on both).
enum
{
    HX_IDM_NEW_AI_THINK          = 27189,
    HX_IDM_NEW_AI_ACTION         = 27190,
    HX_IDM_NEW_AI_EVENT          = 27191,
    HX_IDM_NEW_AI_VARIABLE       = 27192,
    HX_IDM_CATEGORY_START        = 27193,   // + Submenus->Num()
    HX_IDM_OBJECT_START          = 28194,   // + index into SeqObjClasses
    HX_IDM_ACTION_CATEGORY_START = 29195,
    HX_IDM_ACTION_OBJECT_START   = 30196,
    HX_IDM_NEW_AI_GROUP_START    = 8378,    // + index into SeqObjClasses (the "New Huxley AI Group" command)
};

typedef TEdMapOld<UClass*, wxMenu*>              FClassMenuMap;
typedef TEdStrMap<wxMenu*>                       FCategoryMenuMap;
typedef TEdMapOld<wxMenu*, FCategoryMenuMap*>    FSubmenuMap;

// The exe's inlined "first map entry whose key is SeqClass or one of its ancestors" scan (it skips entries whose menu is NULL).
static wxMenu* FindMenuForClass(const FClassMenuMap& Map, UClass* SeqClass)
{
    wxMenu* Menu = NULL;
    for (INT j = 0; j >= 0 && j < Map.Pairs.Num(); j++)
    {
        if (Menu)
        {
            break;
        }
        for (UClass* Test = SeqClass; Test; Test = Test->GetSuperClass())
        {
            if (Test == Map.Pairs(j).Key)
            {
                Menu = Map.Pairs(j).Value;
                break;
            }
        }
    }
    return Menu;
}

// One of the four near-identical blocks the exe has inlined in the class loop (Think / Action / Event / Variable).
// bVariableSection = the Variable block, which only lets through a few categories / the "Bool" op.
// Differences from WxMBKismetNewObject::WxMBKismetNewObject (reference KismetMenus.cpp), which this is a copy of: no
// localisation, no special cases for Interp/Frame, ids are the Huxley constants above.
static void AddClassToMenu(const FClassMenuMap& MenuMap, FSubmenuMap& SubmenuMap, UClass* SeqClass, INT ClassIndex,
                           USequenceObject* SeqObjDefault, INT CategoryStartId, INT ObjectStartId, UBOOL bVariableSection)
{
    wxMenu* Menu = FindMenuForClass(MenuMap, SeqClass);
    if (!Menu)
    {
        return;
    }

    // GetSequenceObjectCategory(): OpName = ObjName; the category counts only when ObjCategory.Len() > 0.
    FString OpName = SeqObjDefault->ObjName;
    if (SeqObjDefault->ObjCategory.Len() > 0)
    {
        FString CategoryName = SeqObjDefault->ObjCategory;

        FCategoryMenuMap* Submenus = SubmenuMap.FindRef(Menu);
        if (bVariableSection)
        {
            // exe: compares CategoryName (case sensitive) with L"Huxley Var", L"Int", L"Float" and skips everything else.
            if (appStrcmp(*CategoryName, TEXT("Huxley Var")) != 0 &&
                appStrcmp(*CategoryName, TEXT("Int")) != 0 &&
                appStrcmp(*CategoryName, TEXT("Float")) != 0)
            {
                return;
            }
        }
        if (!Submenus)
        {
            return;
        }
        wxMenu* Submenu = Submenus->FindRef(CategoryName);
        if (!Submenu)
        {
            // create a new submenu for the category, remember it and hang it off the parent menu
            Submenu = new wxMenu(0);
            Submenus->Set(*CategoryName, Submenu);
            Menu->Append(Submenus->Num() + CategoryStartId, wxString(*CategoryName), Submenu, wxString(wxEmptyString));
        }
        Submenu->Append(ClassIndex + ObjectStartId, wxString(*OpName), wxString(wxEmptyString), 0);
    }
    else
    {
        if (bVariableSection)
        {
            // exe: without a category only the op named "Bool" is added.
            if (appStrcmp(*OpName, TEXT("Bool")) != 0)
            {
                return;
            }
        }
        Menu->Append(ClassIndex + ObjectStartId, wxString(*OpName), wxString(wxEmptyString), 0);
    }
}

// 0x11107160  WxMBHuxleyAIEditorNewObject::BuildMenus (name is ours; the IDB has sub_11107160, userpurge with this in ecx and
// the editor on the stack). Hex-Rays shows four copies of the per-class block; they are folded into AddClassToMenu above.
void WxMBHuxleyAIEditorNewObject::BuildMenus(WxHuxleyAIEditor* Editor)
{
    // create the four top-level menus, in this order (the exe allocates each wxMenu with GMalloc->Malloc(116, 8))
    ThinkMenu = new wxMenu(0);
    Append(HX_IDM_NEW_AI_THINK, wxString(TEXT("New Huxley AI Think")), ThinkMenu, wxString(wxEmptyString));
    ActionMenu = new wxMenu(0);
    Append(HX_IDM_NEW_AI_ACTION, wxString(TEXT("New Huxley AI Action")), ActionMenu, wxString(wxEmptyString));
    EventMenu = new wxMenu(0);
    Append(HX_IDM_NEW_AI_EVENT, wxString(TEXT("New Huxley AI Event")), EventMenu, wxString(wxEmptyString));
    VariableMenu = new wxMenu(0);
    Append(HX_IDM_NEW_AI_VARIABLE, wxString(TEXT("New Huxley AI Variable")), VariableMenu, wxString(wxEmptyString));

    // Unlike Kismet there is one class->menu map PER top-level menu (they are searched one after the other).
    FClassMenuMap ThinkClasses, ActionClasses, EventClasses, VariableClasses;
    ThinkClasses.Set(UHuxleySequenceAIThink::StaticClass(), ThinkMenu);               // 0x123F0FA0
    ActionClasses.Set(UHuxleySequenceAIAction::StaticClass(), ActionMenu);            // 0x123F0FA4
    ActionClasses.Set(UHuxleySeqAct_AILatent::StaticClass(), ActionMenu);             // 0x123F0F8C
    EventClasses.Set(UHuxleySequenceEvent_AIEditor::StaticClass(), EventMenu);        // 0x123F0FAC
    VariableClasses.Set(USequenceVariable::StaticClass(), VariableMenu);              // 0x123DBD04 ("Engine" SequenceVariable)

    // per-menu category submenus, and menu -> its category map
    FCategoryMenuMap ThinkSubmenus, ActionSubmenus, EventSubmenus, VariableSubmenus;
    FSubmenuMap SubmenuMap;
    SubmenuMap.Set(ThinkMenu, &ThinkSubmenus);
    SubmenuMap.Set(ActionMenu, &ActionSubmenus);
    SubmenuMap.Set(EventMenu, &EventSubmenus);
    SubmenuMap.Set(VariableMenu, &VariableSubmenus);

    for (INT i = 0; i < Editor->SeqObjClasses.Num(); i++)
    {
        UClass* SeqClass = Editor->SeqObjClasses(i);
        if (!SeqClass)
        {
            continue;
        }
        // 0x123DBCF4 = Engine.SequenceFrame (comment frames are not offered): skip it and its children
        if (SeqClass->IsChildOf(USequenceFrame::StaticClass()))
        {
            continue;
        }
        USequenceObject* SeqObjDefault = (USequenceObject*)SeqClass->GetDefaultObject(0);

        AddClassToMenu(ThinkClasses,    SubmenuMap, SeqClass, i, SeqObjDefault, HX_IDM_CATEGORY_START,        HX_IDM_OBJECT_START,        0);
        AddClassToMenu(ActionClasses,   SubmenuMap, SeqClass, i, SeqObjDefault, HX_IDM_ACTION_CATEGORY_START, HX_IDM_ACTION_OBJECT_START, 0);
        AddClassToMenu(EventClasses,    SubmenuMap, SeqClass, i, SeqObjDefault, HX_IDM_CATEGORY_START,        HX_IDM_OBJECT_START,        0);
        AddClassToMenu(VariableClasses, SubmenuMap, SeqClass, i, SeqObjDefault, HX_IDM_CATEGORY_START,        HX_IDM_OBJECT_START,        1);
    }
}

// 0x11108780  WxMBHuxleyAIEditorNewObject::WxMBHuxleyAIEditorNewObject(WxHuxleyAIEditor*)
WxMBHuxleyAIEditorNewObject::WxMBHuxleyAIEditorNewObject(WxHuxleyAIEditor* Editor)
    : wxMenu(0)
{
    // (vptr = WxMBHuxleyAIEditorNewObject vftable, set by the compiler)
    // The LAST class in the editor's class list that derives from UHuxleySeqAIAct_Group (0x123F0FA8) gets a "New Huxley AI
    // Group" command appended after the menus are built.
    INT GroupIndex = -1;
    for (INT i = 0; i < Editor->SeqObjClasses.Num(); i++)
    {
        if (Editor->SeqObjClasses(i))
        {
            for (UClass* Test = Editor->SeqObjClasses(i); Test; Test = Test->GetSuperClass())
            {
                if (Test == UHuxleySeqAIAct_Group::StaticClass())
                {
                    GroupIndex = i;
                    break;
                }
            }
        }
    }

    BuildMenus(Editor);

    if (GroupIndex != -1)
    {
        AppendSeparator();
        Append(GroupIndex + HX_IDM_NEW_AI_GROUP_START, wxString(TEXT("New Huxley AI Group")), wxString(TEXT("")), 0);
        Editor->NewGroupMenuID = GroupIndex + HX_IDM_NEW_AI_GROUP_START;
    }
    Editor->Slot_110F1F20();
}

#endif // HUXLEY_WITH_EDITOR

// ================================================================================================================
// clienttcplink.cpp neighbours (the exe's link order put these between the editor menu and the packet handlers)
// ================================================================================================================

extern INT g_nGameGuardState;    // 0x12371EC8 (ClientTcpLink_04.cpp: set by op 235)

// 0x111088E0  nobody calls it and no vtable holds it: returns the dword at +0x5C of whatever it is called on. Class unknown
// (UNRESOLVED), written as a free function over the raw object.
INT Gap_GetDwordAt5C(const BYTE* This)
{
    return *(const INT*)(This + 0x5C);
}

// 0x11108900  GameGuard state getter (the global is written by OnGameGuardState, op 235). Called from core code as a callback.
INT GetGameGuardState()
{
    return g_nGameGuardState;
}

// 0x11108920  CClientTcpLink vtable slot 25 (+0x64), one stack arg (retn 4). Hex-Rays names the callee "vtbl_22" but the
// call is [vtable+0x5C] = slot 23 = OnClose. Base FHuxleyTcpLink::Slot25 (0x1093F000) is empty. The header declares
// Slot25() without the argument: corrected declaration in HuxleyGap_01.decls.
#if RECOMP_PENDING_DECLS
void CClientTcpLink::Slot25(INT bClose)
{
    if (bClose)
    {
        OnClose();
    }
}
#endif

// 0x11108940  background pump started by SendAndWait (ClientTcpLink_05.cpp): runs vtable slot 12 (Tick) with a 0 second
// wait for one second of wall time, then exits.
DWORD WINAPI ClientTcpLink_PumpThreadProc(LPVOID lpParameter)
{
    DWORD StartTime = GetTickCount();
    while (GetTickCount() - StartTime < 1000)
    {
        ((FHuxleyTcpLink*)lpParameter)->Tick(0);
    }
    return 0;
}

// 0x111089B0  (IDB nullsub_1138) empty free function, no references.
void Gap_Nullsub_111089B0()
{
}

// ================================================================================================================
// 0x111379C0 (+ the empty stubs 0x111379A0 / 0x111379B0 just before it)
// ================================================================================================================

// 0x111379A0, 0x111379B0  (IDB nullsub_1145 / nullsub_1146) empty, no references: left-over empty functions.

// 0x111379C0  identity on a QWORD (cdecl, returned in edx:eax). No references. Looks like an inlined-template leftover
// (e.g. a cast helper); kept as written.
QWORD Gap_IdentityQWORD(QWORD Value)
{
    return Value;
}
