// HuxleyUI_03.cpp - huxleyui.cpp reconstruction, slice 03 (functions idx 139-193 of huxleyui.tags.tsv,
// 0x111E35B0 - 0x111E6590, huxleyui.c lines 3598-5381). See HuxleyUI_03.NOTES.md.
//
// 55 functions. Only 8 of them are hand-written code: the BattleInfoPanel / ColorBox2D / HueSlider / EditBox_Chat /
// LicenseButton virtuals below. The rest is generated (static-class / config-name / HasParentClassChanged pieces of
// IMPLEMENT_CLASS, ConstructObject<T> and Cast<T> instantiations, TArray / TMap template bodies) and is only listed in
// the NOTES.
//
// Member offsets used by name below are the ones in recomp/Inc; where the exe disagrees (EditBox_Chat, HueSlider,
// LicenseButton, UUIObject::RenderBounds) the NOTES file lists both offsets.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif

// generated script-name constant (AUTOGENERATE_NAME in the retail class header)
extern FName HUXLEYGAME_OnChatModeChanged;	// 0x123EFF18

/*-----------------------------------------------------------------------------
	UHuxleyBattleInfoPanel
-----------------------------------------------------------------------------*/

// 0x111E3880  vtable slot 178 +712 of UHuxleyBattleInfoPanel (per decomp/vtables.tsv; the table is 0x11FB58BC).
// A real virtual (slice 15: 0x11209DF0 calls it through [vtable+2C8h]); it never reads `this`, which is why it looked like
// __stdcall (thiscall with two stack args is also `retn 8`). Integration 2026-11-18: made a member. Behaviour = what
// UUIScreenObject::SetPosition(FUIScreenValue_Bounds) would be: mark all four faces invalid (inlined InvalidatePosition(Face),
// Face 0..3 = Left, Top, Right, Bottom), copy the 28-byte bounds into Position (+0x44), then RefreshPosition().
#if RECOMP_PENDING_DECLS
void UHuxleyBattleInfoPanel::SetChildPosition(UUIScreenObject* Widget, const FUIScreenValue_Bounds& NewPosition)
{
	if (Widget != NULL)
	{
		// inlined UUIScreenObject::InvalidatePosition(Face): Position.bInvalidated[Face] = 1 (Widget+0x58..0x5B), then the
		// virtual InvalidatePositionDependencies(Face) (vtable +504, slot 126)
		Widget->InvalidatePosition(0);
		Widget->InvalidatePosition(1);
		Widget->InvalidatePosition(2);
		Widget->InvalidatePosition(3);
		appMemcpy((BYTE*)Widget + 0x44, &NewPosition, 0x1C);	// FUIScreenValue_Bounds is 28 bytes in 3240 (rep movsd x7)
		Widget->RefreshPosition();	// vtable +488 (slot 122)
	}
}
#endif

#if RECOMP_PENDING_DECLS

// 0x111E3900  vtable slot 101 +404 (RequestSceneUpdate; Super call = 0x10CEB700, which forwards to the owner scene's slot 101)
// Pushes the cached values into the script widgets (events), then lets the base class request the scene update.
void UHuxleyBattleInfoPanel::RequestSceneUpdate(UBOOL bDockingStackChanged, UBOOL bPositionsChanged, UBOOL bNavLinksOutdated, UBOOL bWidgetStylesChanged)
{
	eventSetMapID(MapID);
	eventSetPlayerCount(FriendPlayerCount, FoePlayerCount);
	eventSetOccupationStatus(Occupy, OccupyBySapi, Safe);
	eventSetWinStatus(WinBySapi, WinCount);
	UUIPanel::RequestSceneUpdate(bDockingStackChanged, bPositionsChanged, bNavLinksOutdated, bWidgetStylesChanged);	// 0x10CEB700
}

namespace
{
// Shared tail of the label/image branches of PostEditChange: keep the child list in sync with the member. A member that is
// NULL removes the same-named child if one is present; a member that is set inserts it when no child of that name exists.
// (Each branch is spelled out separately in the exe; the code is identical.)
void SyncChildWidget(UUIScreenObject* Panel, const TCHAR* ChildName, UUIObject* Widget)
{
	UUIObject* Existing = Panel->FindChild(FName(ChildName), FALSE);	// 0x10CEF520
	if (Widget == NULL)
	{
		if (Existing != NULL)
		{
			Panel->RemoveChild(Existing, NULL);	// 0x10D07740
		}
	}
	else if (Existing == NULL)
	{
		Panel->InsertChild(Widget, -1, TRUE);	// vtable +288 (slot 72)
	}
}
}

// 0x111E3A10  vtable slot 21 +84 (PostEditChange(FEditPropertyChain&); the name is a judgement - see NOTES)
// Editor property changes: re-push the changed property to the script events / re-sync the child widgets.
void UHuxleyBattleInfoPanel::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	if (PropertyThatChanged.Num() <= 0)	// ListSize at +12 in the exe
	{
		return;
	}
	UProperty* Property = PropertyThatChanged.GetActiveMemberNode()->GetValue();	// 0x10A07550 = *(chain+20)
	if (Property == NULL)
	{
		return;
	}
	const FName PropertyName = Property->GetFName();	// "<uninitialized>" when the object has no index

	if (PropertyName == FName(TEXT("MapID")))
	{
		eventSetMapID(MapID);
		return;
	}
	if (PropertyName == FName(TEXT("FriendPlayerCount")) || PropertyName == FName(TEXT("FoePlayerCount"))
		|| PropertyName == FName(TEXT("MaxFriendPlayerCount")) || PropertyName == FName(TEXT("MaxFoePlayerCount")))
	{
		eventSetPlayerCount(FriendPlayerCount, FoePlayerCount);
		return;
	}
	if (PropertyName == FName(TEXT("Occupy")) || PropertyName == FName(TEXT("OccupyBySapi")) || PropertyName == FName(TEXT("Safe")))
	{
		eventSetOccupationStatus(Occupy, OccupyBySapi, Safe);
		return;
	}
	if (PropertyName == FName(TEXT("WinBySapi")) || PropertyName == FName(TEXT("WinCount")))
	{
		eventSetWinStatus(WinBySapi, WinCount);
		return;
	}
	if (PropertyName == FName(TEXT("MapNameLabel")))
	{
		SyncChildWidget(this, TEXT("MapNameLabel"), MapNameLabel);
		return;
	}
	if (PropertyName == FName(TEXT("GameTypeTitleLabel")))
	{
		SyncChildWidget(this, TEXT("GameTypeTitleLabel"), GameTypeTitleLabel);
		return;
	}
	if (PropertyName == FName(TEXT("GameTypeLabel")))
	{
		SyncChildWidget(this, TEXT("GameTypeLabel"), GameTypeLabel);
		return;
	}
	if (PropertyName == FName(TEXT("PlayerCountTitleLabel")))
	{
		SyncChildWidget(this, TEXT("PlayerCountTitleLabel"), PlayerCountTitleLabel);
		return;
	}
	if (PropertyName == FName(TEXT("PlayerCountLabel")))
	{
		SyncChildWidget(this, TEXT("PlayerCountLabel"), PlayerCountLabel);
		return;
	}
	if (PropertyName == FName(TEXT("MinLevelLabel")))
	{
		SyncChildWidget(this, TEXT("MinLevelLabel"), MinLevelLabel);
		return;
	}
	if (PropertyName == FName(TEXT("OccupationStatusImage")))
	{
		SyncChildWidget(this, TEXT("OccupationStatusImage"), OccupationStatusImage);
		return;
	}
	if (PropertyName == FName(TEXT("WinStatusImage")))
	{
		SyncChildWidget(this, TEXT("WinStatusImage"), WinStatusImage);
		return;
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIColorBox2D
-----------------------------------------------------------------------------*/

// 0x111E4090  vtable slot 158 +632 (UUIObject::Render_Widget(FCanvas*))
// Fills the widget's render bounds with BoxColor.
void UHuxleyUIColorBox2D::Render_Widget(FCanvas* Canvas)
{
	const FLOAT Left = RenderBounds[0];
	const FLOAT Top = RenderBounds[1];
	const FLOAT Width = RenderBounds[2] - Left;
	const FLOAT Height = RenderBounds[3] - Top;
	const FLinearColor Color(BoxColor);	// 0x10A1E590: FColor -> FLinearColor with pow(c/255, 2.2) (see NOTES)
	::DrawTile(Canvas, Left, Top, Width, Height, 0.0f, 0.0f, 0.0f, 0.0f, Color, NULL, TRUE);	// global DrawTile 0x10CB8400
}

/*-----------------------------------------------------------------------------
	UHuxleyUIHueSlider
-----------------------------------------------------------------------------*/

// 0x111E43E0  vtable slot 177 +708 [UHuxleyUIHueSlider::GetColor]  (hidden return pointer: FColor has constructors)
// Hue from the slider (GetHue(), vtable +704), then Saturation and Brightness -> HSV -> linear -> FColor (gamma 1/2.2).
FColor UHuxleyUIHueSlider::GetColor()
{
	const BYTE Hue = GetHue();
	const FLinearColor Linear = FLinearColor::FGetHSV(Hue, Saturation, Brightness);	// 0x10A1E7A0 (Saturation is read first)
	return FColor(Linear);															// 0x10A1EA30
}

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBox_Chat
-----------------------------------------------------------------------------*/

// 0x111E4430  vtable slot 195 +780 (new virtual, no script name)
// Finds the chat mode that has Command among its slash-commands and whose bNeedUserID agrees with whether a user id was
// given (modes that need a user id match only a non-empty UserID, the others only an empty one). -1 when none matches.
INT UHuxleyUIEditBox_Chat::FindChatModeByCommand(const FString& Command, const FString& UserID)
{
	for (INT ModeIndex = 0; ModeIndex < ChatModes.Num(); ModeIndex++)
	{
		const FChatMode& Mode = ChatModes(ModeIndex);	// 20-byte elements
		const UBOOL bHasUserID = appStricmp(*UserID, TEXT("")) != 0;
		if ((Mode.bNeedUserID && bHasUserID) || (!Mode.bNeedUserID && !bHasUserID))
		{
			for (INT CommandIndex = 0; CommandIndex < Mode.Commands.Num(); CommandIndex++)
			{
				if (appStricmp(*Mode.Commands(CommandIndex), *Command) == 0)
				{
					return ModeIndex;
				}
			}
		}
	}
	return -1;
}

#endif	// RECOMP_PENDING_DECLS

// 0x111E4540  vtable slot 193 +772 [UHuxleyUIEditBox_Chat::NotifyChatModeChanged]  (header: virtual +772)
// Fires the OnChatModeChanged delegate (Sender = this, PlayerIndex = the argument, or the best player index when -1)
// unless the delegate is unset or its target is pending kill. NotifyFlags is not used.
void UHuxleyUIEditBox_Chat::NotifyChatModeChanged(INT PlayerIndex, INT NotifyFlags)
{
	if (__OnChatModeChanged__Delegate.FunctionName != NAME_None)	// *(this+331) || *(this+332)
	{
		// the exe also tests `this != NULL` when the delegate has no object
		UObject* Target = (__OnChatModeChanged__Delegate.Object != NULL) ? __OnChatModeChanged__Delegate.Object : this;
		if (Target->IsPendingKill())	// vtable +68 (slot 17)
		{
			return;
		}
		if (PlayerIndex == -1)
		{
			PlayerIndex = GetBestPlayerIndex();	// 0x10CF7ED0
		}
		struct { UUIObject* Sender; INT PlayerIndex; } Parms;
		Parms.Sender = this;
		Parms.PlayerIndex = PlayerIndex;
		ProcessDelegate(HUXLEYGAME_OnChatModeChanged, &__OnChatModeChanged__Delegate, &Parms, NULL);	// vtable +248 (slot 62)
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUILicenseButton
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111E4B50  vtable slot 21 +84 (PostEditChange(FEditPropertyChain&); name is a judgement - see NOTES)
// Editor: when LicenseIndex was edited, refresh the button image through the script event.
void UHuxleyUILicenseButton::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	if (PropertyThatChanged.Num() > 0)
	{
		UProperty* Property = PropertyThatChanged.GetActiveMemberNode()->GetValue();
		if (Property != NULL)
		{
			if (Property->GetFName() == FName(TEXT("LicenseIndex")))
			{
				eventSetLicenseButtonImage(LicenseIndex);
			}
		}
	}
}

#endif	// RECOMP_PENDING_DECLS
