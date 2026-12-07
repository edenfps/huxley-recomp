// HuxleyUI_14.cpp - huxleyui.cpp reconstruction, slice 14 (functions idx 792-822 of huxleyui.tags.tsv,
// 0x11205860 - 0x11207250, decomp/huxleyui.c lines 27197-29119). See HuxleyUI_14.NOTES.md.
//
// 31 functions; 5 are source (below). The other 26 are generated (IMPLEMENT_CLASS pieces and Cast<T> instances) and are
// only listed in NOTES.
//   UHuxleyUIComp_ListPresenterWidgets::AddElementInstances, CalculateVisibleElements, ApplyListFormatting
//   UHuxleyUIBarGraph::PostEditChange
//   UHuxleyGameUISceneClient::RenderToolTipAndDragIcon (slot 106, tooltip placement and the drag icon)
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	Routines called from this slice that live elsewhere
-----------------------------------------------------------------------------*/

// 0x111EFD60  (slice 07) re-targets every data-store binding of Widget and its descendants to ListMarkup / ElementIndex.
extern void HuxleyUI_BindWidgetTree(const FString* ListMarkup, INT ElementIndex, UUIObject* Widget);
// 0x10E8C010  UUIString::ApplyFormatting(FRenderParameters& Parameters, UBOOL bIgnoreMarkup) (thiscall, 3240 68 byte parameters).

// UGameUISceneClient::PendingActiveControl: exe +0x16C (same macro as slices 01 / 04).
#define HXUI_PENDING_ACTIVE_CONTROL(Client)	(*(UUIScreenObject**)((BYTE*)(Client) + 0x16C))

// 0x123F1110  a data global the exe writes the canvas into inside RenderToolTipAndDragIcon and reads back for the last DrawTile.
// (Looks like a compiler/source quirk, probably a file static; reproduced as one.)
static FCanvas* GHxDragCanvas;

/*-----------------------------------------------------------------------------
	UHuxleyUIComp_ListPresenterWidgets
-----------------------------------------------------------------------------*/

// 0x112069E0  vtable slot 94 (+376)  (execAddElementInstances calls it). Appends Count element containers to the owner list.
// Every container is created as a child of the list, gets a duplicate of each template widget as its own child, is registered in
// Elements and in the list's Items (item value = element index), and its children are bound to the element ("list markup;index>").
// Note: no check on the owner (the exe uses the Outer pointer at +0x28 directly); a NULL container from the casts is passed on.
void UHuxleyUIComp_ListPresenterWidgets::AddElementInstances(INT Count)
{
	UUIList* OwnerList = *(UUIList**)((BYTE*)this + 0x28);	// UUIComp_ListComponentBase owner (= Outer)

	// the list's own data binding with every ">" removed is the markup prefix of its elements (0x10970540 = FString::Replace)
	FString ListMarkup = OwnerList->GetDataStoreBinding(INDEX_NONE).Replace(TEXT(">"), TEXT(""));

	for (INT InstanceIndex = 0; InstanceIndex < Count; InstanceIndex++)
	{
		UHuxleyUIWidgetContainer* Container = Cast<UHuxleyUIWidgetContainer>(
			OwnerList->CreateWidget(OwnerList, UHuxleyUIWidgetContainer::StaticClass(), NULL, NAME_None));	// 0x10D11090
		OwnerList->InsertChild(Container, INDEX_NONE, TRUE);	// vtable +288 (slot 72)

		const INT ElementIndex = Elements.Num();
		Elements.AddItem(Container);
		OwnerList->Items.AddItem(ElementIndex);	// UUIList::Items at +0x618

		for (INT TemplateIndex = 0; TemplateIndex < ElementTemplate.Num(); TemplateIndex++)
		{
			UUIObject* Template = ElementTemplate(TemplateIndex);
			// 0x109B44A0: StaticDuplicateObject(Template, Template, Container, NULL name, all flags, no class, FALSE)
			UUIObject* Widget = Cast<UUIObject>(StaticDuplicateObject(Template, Template, Container, NULL, ~(EObjectFlags)0, NULL, FALSE));
			Container->InsertChild(Widget, INDEX_NONE, TRUE);	// vtable +288 (Container is not checked for NULL)
		}

		TArray<UUIObject*> Children;
		Container->GetChildren(Children, TRUE, NULL);	// 0x10D029F0
		for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
		{
			HuxleyUI_BindWidgetTree(&ListMarkup, ElementIndex, Children(ChildIndex));	// 0x111EFD60
		}
	}
}

#if RECOMP_PENDING_DECLS
// 0x11206CD0  vtable slot 81 (+324) UUIComp_ListPresenter::CalculateVisibleElements(FRenderParameters&) (base 0x10D5CDB0 calls it).
// A list of widget rows shows as many rows as fit into the list's height. The exe returns the computed count in eax; the base ignores it.
// DrawYL is at +12 of the parameters. The conversion is appFloor (MXCSR rounded down around cvtss2si).
void UHuxleyUIComp_ListPresenterWidgets::CalculateVisibleElements(FRenderParameters& Parameters)
{
	UHuxleyUIWidgetList* Owner = Cast<UHuxleyUIWidgetList>(GetOuter());	// 0x112060E0, HuxleyUI.cpp line 1759
	check(Owner);

	const FLOAT RowHeightPixels = Owner->RowHeight.GetValue(Owner);	// 0x10C33180, UUIList::RowHeight at +0x454
	if (RowHeightPixels > 0.f)
	{
		Owner->MaxVisibleItems = appFloor(Parameters.DrawYL / RowHeightPixels);
	}
	else
	{
		Owner->MaxVisibleItems = 0;
	}
}

// 0x11206DB0  vtable slot 84 (+336) UUIComp_ListPresenter::ApplyListFormatting(FRenderParameters&) (Super = 0x10D5CDB0).
// In game: every element container inside the visible window [TopIndex, TopIndex + MaxVisibleItems) is placed at its row (top edge
// = RowHeight * (index - TopIndex), bottom edge = RowHeight, both with InputType 3) and made visible; the others are hidden.
// The exe evaluates RowHeight.GetValue twice (once per SetPosition); the event is the engine's SetVisibility.
void UHuxleyUIComp_ListPresenterWidgets::ApplyListFormatting(FRenderParameters& Parameters)
{
	UUIComp_ListPresenter::ApplyListFormatting(Parameters);	// 0x10D5CDB0

	if (GIsGame)
	{
		UHuxleyUIWidgetList* OwnerList = Cast<UHuxleyUIWidgetList>(GetOuter());	// 0x112060E0, HuxleyUI.cpp line 1772
		check(OwnerList);

		for (INT ElementIndex = 0; ElementIndex < Elements.Num(); ElementIndex++)
		{
			UHuxleyUIWidgetContainer* Container = Elements(ElementIndex);
			if (ElementIndex >= OwnerList->TopIndex && ElementIndex < OwnerList->TopIndex + OwnerList->MaxVisibleItems)
			{
				const DOUBLE RowHeightPixels = OwnerList->RowHeight.GetValue(OwnerList);
				Container->SetPosition((FLOAT)(RowHeightPixels * (DOUBLE)(ElementIndex - OwnerList->TopIndex)), (BYTE)UIFACE_Top, (BYTE)3, FALSE);	// 0x10D02C30
				Container->SetPosition(OwnerList->RowHeight.GetValue(OwnerList), (BYTE)UIFACE_Bottom, (BYTE)3, FALSE);
				Container->eventSetVisibility(TRUE);	// 0x10CEBEB0
			}
			else
			{
				Container->eventSetVisibility(FALSE);
			}
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIBarGraph
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11206F60  vtable slot 21 (+84) PostEditChange(FEditPropertyChain&) (name is a judgement; same slot as 0x111E3A10 in slice 03).
// Editor only. When the background or a bar image component (or its ImageRef) was edited, the component takes the style resolver
// tag of the archetype's component, is registered as a style subscriber again and the image is re-applied; when ImageRef was the
// edited property of a deeper chain the image is pushed through SetBackgroundImage / SetBarImage instead.
// Quirks reproduced: ObjectArchetype is cast and dereferenced without a NULL test (a NULL / foreign archetype crashes), the bar loop
// re-reads the archetype every pass and GetImage() is called twice before SetBarImage.
void UHuxleyUIBarGraph::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	if (PropertyThatChanged.Num() > 0)	// chain +12 in 3240
	{
		UProperty* ActiveProperty = PropertyThatChanged.GetActiveMemberNode()->GetValue();	// 0x10A07550 = *(chain+20)
		if (ActiveProperty != NULL)
		{
			const FName ActiveName = ActiveProperty->GetFName();	// "<uninitialized>" when the object index is -1

			if (ActiveName == FName(TEXT("BackgroundImageComponent")))
			{
				UProperty* HeadProperty = PropertyThatChanged.GetHead()->GetValue();	// **(chain+8)
				if (ActiveProperty == HeadProperty)
				{
					if (BackgroundImageComponent != NULL)
					{
						UUIComp_DrawImage* ArchetypeComponent = Cast<UHuxleyUIBarGraph>(GetArchetype())->BackgroundImageComponent;	// 0x11206140
						if (ArchetypeComponent != NULL)
						{
							BackgroundImageComponent->StyleResolverTag = ArchetypeComponent->StyleResolverTag;	// 8 bytes at +0x88
						}
						TScriptInterface<IUIStyleResolver> Subscriber(BackgroundImageComponent);	// {obj, obj+0x80}
						AddStyleSubscriber(Subscriber);	// 0x10CFDC30
						BackgroundImageComponent->SetImage(BackgroundImageComponent->GetImage());	// 0x10D4BBF0, 0x10D515B0
					}
				}
				else if (BackgroundImageComponent != NULL)
				{
					if (HeadProperty->GetFName() == FName(TEXT("ImageRef")))
					{
						if (BackgroundImageComponent->GetImage() != NULL)
						{
							SetBackgroundImage(BackgroundImageComponent->GetImage());	// vtable +712 (slot 178)
						}
					}
				}
			}

			if (ActiveName == FName(TEXT("BarImageComponent")))
			{
				UProperty* HeadProperty = PropertyThatChanged.GetHead()->GetValue();
				for (INT SectionIndex = 0; SectionIndex < BarSections.Num(); SectionIndex++)	// 44 byte entries
				{
					if (ActiveProperty == HeadProperty)
					{
						if (BarSections(SectionIndex).BarImageComponent != NULL)
						{
							UUIComp_DrawImage* ArchetypeComponent = Cast<UHuxleyUIBarGraph>(GetArchetype())->BarSections(SectionIndex).BarImageComponent;	// 0x11206140
							if (ArchetypeComponent != NULL)
							{
								BarSections(SectionIndex).BarImageComponent->StyleResolverTag = ArchetypeComponent->StyleResolverTag;
							}
							TScriptInterface<IUIStyleResolver> Subscriber(BarSections(SectionIndex).BarImageComponent);
							AddStyleSubscriber(Subscriber);	// 0x10CFDC30
							BarSections(SectionIndex).BarImageComponent->SetImage(BarSections(SectionIndex).BarImageComponent->GetImage());
						}
					}
					else if (BarSections(SectionIndex).BarImageComponent != NULL)
					{
						if (HeadProperty->GetFName() == FName(TEXT("ImageRef")) && BarSections(SectionIndex).BarImageComponent->GetImage() != NULL)
						{
							SetBarImage(SectionIndex, BarSections(SectionIndex).BarImageComponent->GetImage());	// vtable +716 (slot 179)
						}
					}
				}
			}
		}
	}
	Super::PostEditChange(PropertyThatChanged);	// 0x10D1B010
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyGameUISceneClient
-----------------------------------------------------------------------------*/

// parameters of a text/image render as the exe builds them: whole rectangle, scale 1, default alignment (3,3), the rest zero
static FORCEINLINE void HxMakeRenderParameters(FRenderParameters& Parameters, FLOAT X, FLOAT Y, FLOAT XL, FLOAT YL)
{
	Parameters = FRenderParameters(X, Y, XL, YL);
}

#if RECOMP_PENDING_DECLS
// 0x11207250  vtable slot 106 (+424)  (the name is mine: UGameUISceneClient::RenderScenes (0x10C3C290) calls this after the scenes and
// before the cursor, base 0x10C40390 just returns 1). Always returns TRUE.
// Part 1: tooltip of the control under the cursor. The tooltip string comes from the widget's own tooltip label (vtable +684, slot 171),
// or, for an event button, from its GetToolTipString event; an event button may add a second string (GetSecondaryToolTipString)
// that is drawn to the right. The pair is placed at the cursor + ToolTipOffset, moved to the left of the cursor if it would leave the
// canvas, and up if it would leave the bottom (never above y = 10), then drawn through RenderToolTipBackground (0x111DE9A0).
// Part 2: while an object is dragged, its button background is drawn centred on the cursor and the drop cursor image next to it.
// Quirks reproduced: Cast<UUIObject>(PendingActiveControl) is dereferenced without a NULL test; the width that goes with the tooltip
// string is shared by both strings (the second event call overwrites it, and the re-format of the first string after a move
// uses that value); the tooltip block is skipped silently when no string has nodes.
UBOOL UHuxleyGameUISceneClient::RenderToolTipAndDragIcon(FCanvas* Canvas)
{
	UUIString* ToolTip1 = NULL;
	UUIString* ToolTip2 = NULL;
	UUIEventButton* EventButton = NULL;
	FLOAT ToolTipWidth = 0.f;

	UUIScreenObject* Pending = HXUI_PENDING_ACTIVE_CONTROL(this);	// +0x16C
	if (Pending != NULL && (ActiveControl == NULL || Pending == ActiveControl))
	{
		UUIObject* Widget = Cast<UUIObject>(Pending);	// 0x10C34E90 (not tested for NULL below)
		if (Widget->OwnerScene != NULL)	// +0x1A0
		{
			// retail vtable +684 (slot 171, 0x10D189F0 for UUIObject) = UUIObject::ActivateToolTip (query delegate, ToolTip binding,
			// default scene tooltip, propagate to the owner). Ours is non-virtual and our UUIObject vtable ends at slot 169, so
			// the raw call read past it: named call.
			UUILabel* ToolTipLabel = Widget->ActivateToolTip();
			if (ToolTipLabel != NULL)
			{
				ToolTip1 = ToolTipLabel->StringRenderComponent->ValueString;	// label +0x484, component +0x94
			}
		}

		EventButton = Cast<UUIEventButton>(Widget);	// 0x112061A0
		if (EventButton != NULL)
		{
			UUIString* ButtonToolTip = EventButton->eventGetToolTipString(ToolTipWidth);	// 0x111DBD30
			if (ButtonToolTip != NULL && ButtonToolTip->Nodes.Num() > 0)
			{
				ToolTip1 = ButtonToolTip;
			}
		}

		if (ToolTip1 != NULL && ToolTip1->Nodes.Num() > 0)
		{
			FLOAT X1 = (FLOAT)(MousePosition.X + ToolTipOffsetX);
			FLOAT Y1 = (FLOAT)(MousePosition.Y + ToolTipOffsetY);

			FRenderParameters Params1;
			HxMakeRenderParameters(Params1, X1, Y1, ToolTipWidth > 0.f ? ToolTipWidth : 1000.f, 1000.f);
			ToolTip1->ApplyFormatting(Params1, FALSE);	// 0x10E8C010
			// exe 0x112073C3..0x1120740B: ApplyFormatting leaves DrawX/DrawY at the end of the text; the exe puts the origin back and clears the font
			Params1.DrawX = X1;
			Params1.DrawY = Y1;
			Params1.DrawFont = NULL;
			Params1.DrawXL = ToolTip1->StringExtent.X;	// UUIString +0xE8 / +0xEC
			Params1.DrawYL = ToolTip1->StringExtent.Y;

			const INT Margin = ToolTipBGCornerMargin;
			FLOAT X2 = (FLOAT)((DOUBLE)Params1.DrawXL + (DOUBLE)X1 + (DOUBLE)(2 * Margin));
			FLOAT Y2 = (FLOAT)((DOUBLE)Margin + (DOUBLE)Y1);

			FRenderParameters Params2;
			HxMakeRenderParameters(Params2, 0.f, 0.f, 0.f, 0.f);
			UBOOL bHasSecond = FALSE;
			if (EventButton != NULL)
			{
				ToolTip2 = EventButton->eventGetSecondaryToolTipString(ToolTipWidth);	// 0x111DBCD0 (ToolTipWidth is in/out)
				if (ToolTip2 != NULL && ToolTip2->Nodes.Num() > 0)
				{
					Params2.DrawX = X2;
					Params2.DrawY = Y2;
					Params2.DrawXL = ToolTipWidth > 0.f ? ToolTipWidth : 1000.f;
					Params2.DrawYL = 1000.f;
					ToolTip2->ApplyFormatting(Params2, FALSE);
					Params2.DrawX = X2;	// exe 0x11207550
					Params2.DrawY = Y2;
					Params2.DrawFont = NULL;
					Params2.DrawXL = ToolTip2->StringExtent.X;
					Params2.DrawYL = ToolTip2->StringExtent.Y;
					bHasSecond = TRUE;
				}
			}

			// size of the button the tooltip belongs to (GetBounds(Dimension, OutputType 1, FALSE), 0x10CEA960 -> 0x10C36240)
			FLOAT ButtonWidth = 0.f;
			FLOAT ButtonHeight = 0.f;
			if (EventButton != NULL)
			{
				ButtonWidth = EventButton->GetBounds(0, 1, FALSE);
				ButtonHeight = EventButton->GetBounds(1, 1, FALSE);
			}

			// canvas size the tooltip must fit into
			FLOAT ViewportWidth = (FLOAT)(UINT)RenderViewport->GetSizeX();
			FLOAT ViewportHeight = (FLOAT)(UINT)RenderViewport->GetSizeY();
			if (bFixedUISceneSize)
			{
				ViewportWidth = (FLOAT)MinCanvasWidth;
				ViewportHeight = (FLOAT)MinCanvasHeight;
			}
			else
			{
				if (Port3240_IsLunarite())
				{
					// LUNARITE: uniform UI scale - the tooltip's width bound is the canvas width (W * MaxCanvasHeight / H when H is above
					// the limit), not MaxCanvasWidth. The height clamp below is unchanged. (live patch: tools/patches/ui_uniform_scale.py
					// TOOLTIP, retail site 0x1120763E)
					const FLOAT MaxHeightLimit = (FLOAT)MaxCanvasHeight;
					if (ViewportHeight > MaxHeightLimit)
					{
						ViewportWidth = (FLOAT)((DOUBLE)MaxHeightLimit / (DOUBLE)ViewportHeight * (DOUBLE)ViewportWidth);
					}
				}
				else
				{
				const FLOAT MaxWidth = (FLOAT)MaxCanvasWidth;
				if (ViewportWidth >= (DOUBLE)MaxWidth)
				{
					ViewportWidth = MaxWidth;
				}
				}
				const FLOAT MaxHeight = (FLOAT)MaxCanvasHeight;
				if (ViewportHeight >= (DOUBLE)MaxHeight)
				{
					ViewportHeight = MaxHeight;
				}
			}

			UBOOL bMovedLeft = FALSE;
			if ((DOUBLE)ButtonWidth * 0.5 + (DOUBLE)Params1.DrawXL + (DOUBLE)X1 + (DOUBLE)Params2.DrawXL > (DOUBLE)ViewportWidth)
			{
				bMovedLeft = TRUE;
				X1 = (FLOAT)((DOUBLE)X1 - (DOUBLE)Params1.DrawXL);
				X2 = (FLOAT)((DOUBLE)X1 - (DOUBLE)Params2.DrawXL - (DOUBLE)(2 * Margin));
			}

			const FLOAT MaxToolTipHeight = (Params1.DrawYL < Params2.DrawYL) ? Params2.DrawYL : Params1.DrawYL;
			UBOOL bReformat = bMovedLeft;
			if (0.5 * (DOUBLE)ButtonHeight + (DOUBLE)MaxToolTipHeight + (DOUBLE)Y1 > (DOUBLE)ViewportHeight)
			{
				Y1 = (FLOAT)((DOUBLE)Y1 - (DOUBLE)MaxToolTipHeight);
				Y2 = (FLOAT)((DOUBLE)Y2 - (DOUBLE)MaxToolTipHeight);
				bReformat = TRUE;
			}

			if (bReformat)
			{
				Y1 = Max(Y1, 10.f);	// 0x10907990
				Params1.DrawX = X1;
				Params1.DrawY = Y1;
				Params1.DrawXL = ToolTipWidth > 0.f ? ToolTipWidth : 1000.f;
				Params1.DrawYL = 1000.f;
				ToolTip1->ApplyFormatting(Params1, FALSE);
				Params1.DrawX = X1;
				Params1.DrawY = Y1;
				Params1.DrawXL = ToolTip1->StringExtent.X;
				Params1.DrawYL = ToolTip1->StringExtent.Y;
				Params1.DrawFont = NULL;

				if (bHasSecond)
				{
					Y2 = Max(Y2, (FLOAT)((DOUBLE)Margin + 10.0));
					Params2.DrawX = X2;
					Params2.DrawY = Y2;
					Params2.DrawXL = ToolTipWidth > 0.f ? ToolTipWidth : 1000.f;
					Params2.DrawYL = 1000.f;
					ToolTip2->ApplyFormatting(Params2, FALSE);
					Params2.DrawX = X2;
					Params2.DrawY = Y2;
					Params2.DrawXL = ToolTip2->StringExtent.X;
					Params2.DrawYL = ToolTip2->StringExtent.Y;
					Params2.DrawFont = NULL;
				}
			}

			RenderToolTipBackground(Canvas, Params1, ToolTip1);	// 0x111DE9A0 (3240 parameters are 68 bytes)
			if (bHasSecond)
			{
				RenderToolTipBackground(Canvas, Params2, ToolTip2);
			}
		}
	}

	if (DraggingObject != NULL)
	{
		GHxDragCanvas = Canvas;	// 0x123F1110
		UUIButton* DragButton = Cast<UUIButton>(DraggingObject);	// 0x111E53D0 (class UIButton, size 1136 in the exe's registration)
		if (DragButton != NULL)
		{
			UUIComp_DrawImage* ImageComponent = DragButton->BackgroundImageComponent;	// +0x44C
			const FLOAT IconWidth = (FLOAT)DragIconWidth;
			const FLOAT IconHeight = (FLOAT)DragIconHeight;
			const FLOAT IconX = (FLOAT)((DOUBLE)MousePosition.X - (DOUBLE)IconWidth * 0.5);
			const FLOAT IconY = (FLOAT)((DOUBLE)MousePosition.Y - 0.5 * (DOUBLE)IconHeight);

			FRenderParameters IconParams;
			HxMakeRenderParameters(IconParams, IconX, IconY, IconWidth, IconHeight);
			ImageComponent->RenderComponent(Canvas, IconParams);	// vtable slot 70 (+280)

			if (!bDragCursorSet)
			{
				DragCursorImage = UnableDropIcon.Texture;
				DragCursorCoords = UnableDropIcon.Coordinates;
			}

			UTexture* CursorTexture = Cast<UTexture>(DragCursorImage);	// 0x10C375F0
			if (CursorTexture != NULL)
			{
				const FLOAT SurfaceWidth = CursorTexture->GetSurfaceWidth();	// vtable +276
				const FLOAT SurfaceHeight = CursorTexture->GetSurfaceHeight();	// vtable +280
				// the drop cursor is half the icon size, placed a quarter of the icon width right of the icon's left edge, one
				// icon height below its top (global DrawTile 0x10CB8400)
				::DrawTile(GHxDragCanvas,
					(FLOAT)(0.25 * (DOUBLE)IconWidth + (DOUBLE)IconX),
					IconY + IconHeight,
					(FLOAT)((DOUBLE)IconWidth * 0.5),
					(FLOAT)(0.5 * (DOUBLE)IconHeight),
					DragCursorCoords.U / SurfaceWidth,
					DragCursorCoords.V / SurfaceHeight,
					DragCursorCoords.UL / SurfaceWidth,
					(FLOAT)((DOUBLE)DragCursorCoords.VL / (DOUBLE)SurfaceHeight),
					FLinearColor(1.f, 1.f, 1.f, 1.f), CursorTexture->Resource, 1);
			}
		}
	}
	return TRUE;
}
#endif
