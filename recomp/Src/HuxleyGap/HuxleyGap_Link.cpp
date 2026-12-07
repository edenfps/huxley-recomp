// HuxleyGap_Link.cpp - link wave 1 ("gap" agent): definitions of the Huxley-side symbols the HuxleyGap slices reference and nobody wrote.
//
//   * globals (GHuxUnknownInt123DA2CC, GHuxleyAITemplateCounter, GHuxleyPaymentType)
//   * Huxley item converters 0x11425740 / 0x114257A0 / 0x11425900 / 0x11425950 / 0x11425CE0
//   * the two MSVC std::map<>::insert instantiations of the P2P code (0x111D58C0, 0x111D5A30): a red-black tree insert that follows
//     the MSVC9 _Tree::_Insert algorithm (the lookup / erase / iteration code of FP2PSocket_02/03 reads the same node layout)
//   * USequenceEvent "simple" activation 0x10B7F750, UObject::MarkWithFlagRecursive 0x109A0150, FHuxStatFileBase::Destroy 0x10A1EDB0
//   * stand-in names that other slices (not owned here) still reference: HxEditComp_GetDisplayString / SetCaretPosition,
//     HxEngine_UIObject_GetDefaultDataStores / UIString_GetResolvedDataStores (thin forwards to the engine API)
//   * the Huxley-only UI key FNames HxUIKey_EditBoxDrag / MoveCursorUp / MoveCursorDown (+ HxGap_InitUIKeys)
//
// NOT done here (see the wave report): HxObject_UnloadLazyProperty (3240 lazy-load framework), WxHuxleyAIEditor::Slot_110F1F20 (editor).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyGap_10.types.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	Globals
-----------------------------------------------------------------------------*/

INT GHuxUnknownInt123DA2CC = 0;		// 0x123DA2CC, written only by HuxSetUnknownInt123DA2CC (HuxleyGap_05)
INT GHuxleyAITemplateCounter = 0;	// 0x123F12EC, serial of the "AITemplate%d" wrapper sequences (HuxleyGap_15)
INT GHuxleyPaymentType = 0;			// 0x1239A7B0, last field of the Verify packet (HuxleySubsystem_02 / HuxleyGap_09 GetPaymentType)

/*-----------------------------------------------------------------------------
	Item converters (0x114257xx-0x11425Dxx). FGenericItem (32 bytes) <-> FItemWeapon (24) / FItemGoods (20).
	byState: generic bit 0 -> typed state 2, generic bit 1 -> typed state 1 (typed states are left untouched otherwise, as in the exe).
-----------------------------------------------------------------------------*/

extern INT HuxleyItem_GetItemType(INT nItemID);
static inline INT Huxley_GetItemClass(INT nItemID) { return HuxleyItem_GetItemType(nItemID); }														// 0x114254C0 (ClientTcpLink_06)
extern void Huxley_ConvertGeneric2Armor(const FGenericItem* pGeneric, FItemArmor* pArmor);			// 0x11425800

// 0x11425740  generic -> weapon: nDurability = generic.nGeneral3, nTuneUpOptions = generic.nTuneUpOptions
void Huxley_ConvertGeneric2Weapon(const FGenericItem* pGeneric, FItemWeapon* pWeapon)
{
	pWeapon->Base.nItemID = pGeneric->nItemID;
	pWeapon->Base.nCount = pGeneric->nCount;
	pWeapon->Base.bInventoryIndex = pGeneric->bInventoryIndex;
	pWeapon->Base.bInventoryCell = pGeneric->bInventoryCell;
	if (pGeneric->byState & 1)
	{
		pWeapon->Base.byState = 2;
	}
	else if (pGeneric->byState & 2)
	{
		pWeapon->Base.byState = 1;
	}
	pWeapon->Base.nLimitTime = pGeneric->nLimitTime;
	pWeapon->nDurability = pGeneric->nGeneral3;
	pWeapon->nTuneUpOptions = pGeneric->nTuneUpOptions;
}

// 0x114257A0  weapon -> generic (the inverse; byState is OR-ed into the existing generic state)
void Huxley_ConvertWeapon2Generic(const FItemWeapon* pWeapon, FGenericItem* pGeneric)
{
	pGeneric->nItemID = pWeapon->Base.nItemID;
	pGeneric->nCount = pWeapon->Base.nCount;
	pGeneric->bInventoryIndex = pWeapon->Base.bInventoryIndex;
	pGeneric->bInventoryCell = pWeapon->Base.bInventoryCell;
	if (pWeapon->Base.byState == 2)
	{
		pGeneric->byState |= 1;
	}
	else if (pWeapon->Base.byState == 1)
	{
		pGeneric->byState |= 2;
	}
	pGeneric->nLimitTime = pWeapon->Base.nLimitTime;
	pGeneric->nGeneral3 = pWeapon->nDurability;
	pGeneric->nTuneUpOptions = pWeapon->nTuneUpOptions;
}

// 0x11425900  generic -> goods: nAmount = generic.nGeneral1
void Huxley_Generic2Goods(const FGenericItem* pGeneric, FItemGoods* pGoods)
{
	pGoods->Base.nItemID = pGeneric->nItemID;
	pGoods->Base.nCount = pGeneric->nCount;
	pGoods->Base.bInventoryIndex = pGeneric->bInventoryIndex;
	pGoods->Base.bInventoryCell = pGeneric->bInventoryCell;
	if (pGeneric->byState & 1)
	{
		pGoods->Base.byState = 2;
	}
	else if (pGeneric->byState & 2)
	{
		pGoods->Base.byState = 1;
	}
	pGoods->Base.nLimitTime = pGeneric->nLimitTime;
	pGoods->nAmount = pGeneric->nGeneral1;
}

// 0x11425950  goods -> generic
void Huxley_Goods2Generic(const FItemGoods* pGoods, FGenericItem* pGeneric)
{
	pGeneric->nItemID = pGoods->Base.nItemID;
	pGeneric->nCount = pGoods->Base.nCount;
	pGeneric->bInventoryIndex = pGoods->Base.bInventoryIndex;
	pGeneric->bInventoryCell = pGoods->Base.bInventoryCell;
	if (pGoods->Base.byState == 2)
	{
		pGeneric->byState |= 1;
	}
	else if (pGoods->Base.byState == 1)
	{
		pGeneric->byState |= 2;
	}
	pGeneric->nLimitTime = pGoods->Base.nLimitTime;
	pGeneric->nGeneral1 = pGoods->nAmount;
}

// 0x11425CE0  durability of a generic item: weapons and armor convert to their typed form and report nDurability, everything else is 100
INT Huxley_GetItemDurability(const FGenericItem* pItem)
{
	const INT ItemType = Huxley_GetItemClass(pItem->nItemID);
	if (ItemType == ITEM_TYPE_WEAPON)
	{
		FItemWeapon Weapon;
		Weapon.nDurability = 0;
		Huxley_ConvertGeneric2Weapon(pItem, &Weapon);
		return Weapon.nDurability;
	}
	if (ItemType == ITEM_TYPE_ARMOR)
	{
		FItemArmor Armor;
		Armor.nDurability = 0;
		Huxley_ConvertGeneric2Armor(pItem, &Armor);
		return Armor.nDurability;
	}
	return 100;
}

/*-----------------------------------------------------------------------------
	std::map insert (MSVC 9 _Tree::_Insert). Both maps use the same node shape: Left / Parent / Right at +0, +4, +8, a colour byte
	(0 red, 1 black) and an IsNil byte; the header node's Parent is the root, Left the leftmost, Right the rightmost node.
-----------------------------------------------------------------------------*/

namespace
{
	template<class NodeT> NodeT*& HxRBRoot(NodeT* Head) { return Head->Parent; }

	template<class NodeT> void HxRBRotateLeft(NodeT* Head, NodeT* Where)
	{
		NodeT* Right = Where->Right;
		Where->Right = Right->Left;
		if (!Right->Left->IsNil)
		{
			Right->Left->Parent = Where;
		}
		Right->Parent = Where->Parent;
		if (Where == HxRBRoot(Head))
		{
			HxRBRoot(Head) = Right;
		}
		else if (Where == Where->Parent->Left)
		{
			Where->Parent->Left = Right;
		}
		else
		{
			Where->Parent->Right = Right;
		}
		Right->Left = Where;
		Where->Parent = Right;
	}

	template<class NodeT> void HxRBRotateRight(NodeT* Head, NodeT* Where)
	{
		NodeT* Left = Where->Left;
		Where->Left = Left->Right;
		if (!Left->Right->IsNil)
		{
			Left->Right->Parent = Where;
		}
		Left->Parent = Where->Parent;
		if (Where == HxRBRoot(Head))
		{
			HxRBRoot(Head) = Left;
		}
		else if (Where == Where->Parent->Right)
		{
			Where->Parent->Right = Left;
		}
		else
		{
			Where->Parent->Left = Left;
		}
		Left->Right = Where;
		Where->Parent = Left;
	}

	// Links the freshly allocated NewNode under Where (Head when the tree is empty) and rebalances. Size is the map's element count.
	template<class NodeT> void HxRBLinkNode(NodeT* Head, INT& Size, NodeT* Where, UBOOL bLeft, NodeT* NewNode)
	{
		NewNode->Parent = Where;
		NewNode->Left = Head;
		NewNode->Right = Head;
		NewNode->Color = 0;
		NewNode->IsNil = 0;
		++Size;

		if (Where == Head)
		{
			HxRBRoot(Head) = NewNode;
			Head->Left = NewNode;
			Head->Right = NewNode;
		}
		else if (bLeft)
		{
			Where->Left = NewNode;
			if (Where == Head->Left)
			{
				Head->Left = NewNode;
			}
		}
		else
		{
			Where->Right = NewNode;
			if (Where == Head->Right)
			{
				Head->Right = NewNode;
			}
		}

		for (NodeT* Node = NewNode; Node->Parent->Color == 0; )
		{
			if (Node->Parent == Node->Parent->Parent->Left)
			{
				NodeT* Uncle = Node->Parent->Parent->Right;
				if (Uncle->Color == 0)
				{
					Node->Parent->Color = 1;
					Uncle->Color = 1;
					Node->Parent->Parent->Color = 0;
					Node = Node->Parent->Parent;
				}
				else
				{
					if (Node == Node->Parent->Right)
					{
						Node = Node->Parent;
						HxRBRotateLeft(Head, Node);
					}
					Node->Parent->Color = 1;
					Node->Parent->Parent->Color = 0;
					HxRBRotateRight(Head, Node->Parent->Parent);
				}
			}
			else
			{
				NodeT* Uncle = Node->Parent->Parent->Left;
				if (Uncle->Color == 0)
				{
					Node->Parent->Color = 1;
					Uncle->Color = 1;
					Node->Parent->Parent->Color = 0;
					Node = Node->Parent->Parent;
				}
				else
				{
					if (Node == Node->Parent->Left)
					{
						Node = Node->Parent;
						HxRBRotateRight(Head, Node);
					}
					Node->Parent->Color = 1;
					Node->Parent->Parent->Color = 0;
					HxRBRotateLeft(Head, Node->Parent->Parent);
				}
			}
		}
		HxRBRoot(Head)->Color = 1;
	}

	// std::_Tree::iterator::operator-- (Node may be the header = end())
	template<class NodeT> NodeT* HxRBPrev(NodeT* Head, NodeT* Node)
	{
		if (Node == Head)
		{
			return Head->Right;
		}
		if (!Node->Left->IsNil)
		{
			NodeT* Walk = Node->Left;
			while (!Walk->Right->IsNil)
			{
				Walk = Walk->Right;
			}
			return Walk;
		}
		NodeT* Parent = Node->Parent;
		while (!Parent->IsNil && Node == Parent->Left)
		{
			Node = Parent;
			Parent = Parent->Parent;
		}
		return Parent->IsNil ? Node : Parent;
	}
}

// 0x111D58C0  std::map<INT, FP2PPingClient*>::insert(pair): nothing happens when the key already exists
void P2PPingClientMap_Insert(FP2PPingClientMap* Map, INT Key, FP2PPingClient* Client)
{
	FP2PPingClientMapNode* Head = Map->Head;
	FP2PPingClientMapNode* Where = Head;
	FP2PPingClientMapNode* Try = HxRBRoot(Head);
	UBOOL bLeft = TRUE;
	while (!Try->IsNil)
	{
		Where = Try;
		bLeft = Key < Try->Key;
		Try = bLeft ? Try->Left : Try->Right;
	}

	if (bLeft)
	{
		if (Where != Head->Left)
		{
			if (!(HxRBPrev(Head, Where)->Key < Key))
			{
				return;
			}
		}
	}
	else if (!(Where->Key < Key))
	{
		return;
	}

	FP2PPingClientMapNode* NewNode = (FP2PPingClientMapNode*)::operator new(sizeof(FP2PPingClientMapNode));
	NewNode->Key = Key;
	NewNode->Value = Client;
	HxRBLinkNode(Head, Map->Size, Where, bLeft, NewNode);
}

// 0x111D5A30  std::map<unsigned __int64, sockaddr_in>::insert(pair): nothing happens when the key already exists
void P2PRelayRouteMap_Insert(FP2PRelayRouteMap* Map, QWORD Key, const sockaddr_in& Value)
{
	FP2PRelayRouteNode* Head = Map->Head;
	FP2PRelayRouteNode* Where = Head;
	FP2PRelayRouteNode* Try = HxRBRoot(Head);
	UBOOL bLeft = TRUE;
	while (!Try->IsNil)
	{
		Where = Try;
		bLeft = Key < Try->Key;
		Try = bLeft ? Try->Left : Try->Right;
	}

	if (bLeft)
	{
		if (Where != Head->Left)
		{
			if (!(HxRBPrev(Head, Where)->Key < Key))
			{
				return;
			}
		}
	}
	else if (!(Where->Key < Key))
	{
		return;
	}

	FP2PRelayRouteNode* NewNode = (FP2PRelayRouteNode*)::operator new(sizeof(FP2PRelayRouteNode));
	NewNode->Key = Key;
	NewNode->Value = Value;		// the pair constructor 0x111D28E0 has already forced sin_family = AF_INET (done by the caller)
	HxRBLinkNode(Head, Map->Size, Where, bLeft, NewNode);
}

/*-----------------------------------------------------------------------------
	USequenceEvent::ActivateSimple (0x10B7F750). Not the engine's CheckActivate (no originator / instigator): the event must be
	enabled, on the right side (client-side-only events need a client world, others a server), and below its trigger limit;
	then, unless only testing, ActivateEvent(NULL, NULL, NULL, FALSE) runs (vtable +400).
-----------------------------------------------------------------------------*/

struct HxSequenceEventAccess : public USequenceEvent
{
	static void Activate(USequenceEvent* Event) { ((HxSequenceEventAccess*)Event)->ActivateEvent(NULL, NULL, NULL, FALSE); }
};	// ActivateEvent is protected in the engine class (cast-through access)

UBOOL HuxleyEngine_SequenceEvent_ActivateSimple(USequenceEvent* Event, UBOOL bTest)
{
	if (!Event->bEnabled)
	{
		return FALSE;
	}
	if (!(Event->bClientSideOnly ? GWorld->IsClient() : GWorld->IsServer()))
	{
		return FALSE;
	}
	if (Event->MaxTriggerCount != 0 && Event->TriggerCount >= Event->MaxTriggerCount)
	{
		return FALSE;
	}
	if (!bTest)
	{
		HxSequenceEventAccess::Activate(Event);
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	UObject helper 0x109A0150: sets flag 0x800000 on the object and on every object whose Outer chain contains it.
-----------------------------------------------------------------------------*/

void __fastcall HxObject_MarkWithFlagRecursive(UObject* This, void* Edx)
{
	for (FObjectIterator It; It; ++It)
	{
		UObject* Object = *It;
		if (Object->IsIn(This))
		{
			Object->SetFlags((EObjectFlags)0x800000);
		}
	}
	This->SetFlags((EObjectFlags)0x800000);
}

/*-----------------------------------------------------------------------------
	FHuxStatFileBase::Destroy (0x10A1EDB0): deletes the open stat file archive (the FArchive* member at +0x10) and clears it.
	The struct is the stand-in HuxleyGap_05 declares; the member is read by raw offset.   // 64BIT: raw offset
-----------------------------------------------------------------------------*/

struct FHuxStatFileBase { void Destroy(); };
void FHuxStatFileBase::Destroy()
{
	FArchive*& File = *(FArchive**)((BYTE*)this + 0x10);
	if (File)
	{
		delete File;
	}
	File = NULL;
}

/*-----------------------------------------------------------------------------
	Stand-ins other slices still call: forwards to the engine API.
-----------------------------------------------------------------------------*/

// 0x10D53D70  UUIComp_DrawStringEditbox::GetDisplayString (hidden-return form: Out is uninitialised memory)
FString* __fastcall HxEditComp_GetDisplayString(UUIComp_DrawStringEditbox* Comp, void* Edx, FString* Out)
{
	new(Out) FString(Comp->GetDisplayString());
	return Out;
}

// 0x10D5AE80  UUIComp_DrawStringEditbox::SetCaretPosition(NewCaretPosition, bExtendSelection)  (3240 signature).
// The 3240 component has a SelectionRegion (+0x1C8 / +0x1CC) the 490 engine class lacks; it is only touched when the engine
// tree is switched to the 3240 layout (RECOMP_ENGINE_3240). Otherwise this is the engine's SetCaretPosition.
// UserText is protected in the engine class (UIEditboxString is its friend); cast-through access for the two reads below
struct HxEditboxAccess : public UUIComp_DrawStringEditbox
{
	static const FString& GetUserText(UUIComp_DrawStringEditbox* Comp) { return ((HxEditboxAccess*)Comp)->UserText; }
};

UBOOL __fastcall HxEditComp_SetCaretPosition(UUIComp_DrawStringEditbox* Comp, void* Edx, INT NewCaretPosition, UBOOL bExtendSelection)
{
	const INT PreviousCaretPosition = Comp->StringCaret.CaretPosition;
	Comp->StringCaret.CaretPosition = Clamp(NewCaretPosition, 0, HxEditboxAccess::GetUserText(Comp).Len());
#if RECOMP_ENGINE_3240
	INT* SelectionStart = (INT*)((BYTE*)Comp + 0x1C8);
	INT* SelectionEnd = (INT*)((BYTE*)Comp + 0x1CC);
	if (!bExtendSelection)
	{
		*SelectionStart = -1;
		*SelectionEnd = -1;
	}
#endif
	if (Comp->StringCaret.CaretPosition == PreviousCaretPosition)
	{
		return FALSE;
	}
#if RECOMP_ENGINE_3240
	if (bExtendSelection)
	{
		const UBOOL bRegionValid = *SelectionStart >= 0 && *SelectionEnd >= 0 && *SelectionStart != *SelectionEnd;
		if (!bRegionValid && PreviousCaretPosition != -1)
		{
			*SelectionStart = PreviousCaretPosition;
		}
		if (NewCaretPosition != -1)
		{
			*SelectionEnd = NewCaretPosition;
		}
	}
#endif
	Comp->UUIComp_DrawString::SetValue(HxEditboxAccess::GetUserText(Comp));		// 0x10D5A520
	Comp->ReapplyFormatting();
	return TRUE;
}

// 0x10D04B80  UUIObject::GetDefaultDataStores
void HxEngine_UIObject_GetDefaultDataStores(UUIObject* Widget, TArray<UUIDataStore*>& out_BoundDataStores)
{
	Widget->GetDefaultDataStores(out_BoundDataStores);
}

// 0x10E8B570  UUIString::GetResolvedDataStores
void HxEngine_UIString_GetResolvedDataStores(UUIString* String, TArray<UUIDataStore*>& out_DataStores)
{
	String->GetResolvedDataStores(out_DataStores);
}

/*-----------------------------------------------------------------------------
	Huxley-only UI input alias FNames (the 3240 UnUIKeys.h has more entries than the 2007 one). Created from their names once the
	name table exists; HxGap_InitUIKeys must run next to UUIInteraction::InitializeUIInputAliasNames (see the wave report).
-----------------------------------------------------------------------------*/

FName HxUIKey_EditBoxDrag;			// 0x123DC2F8
FName HxUIKey_MoveCursorUp;			// 0x123DC2C0
FName HxUIKey_MoveCursorDown;		// 0x123DC2C8

void HxGap_InitUIKeys()
{
	HxUIKey_EditBoxDrag = FName(TEXT("MouseSelect"));		// the exe string at 0x10C43414;
	HxUIKey_MoveCursorUp = FName(TEXT("MoveCursorUp"));
	HxUIKey_MoveCursorDown = FName(TEXT("MoveCursorDown"));
}
