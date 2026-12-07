/*=============================================================================
	Port3240_HuxleyKismet.cpp: WxHuxleyKismet (exe 0x11A84B90..0x11A85B30), the Kismet window of the Huxley editor.
	Not part of the 2007 reference.

	Huxley edited the engine's Kismet in three places (all under GAMENAME == HUXLEYGAME in Kismet.cpp):
	  - WxKismet::OpenKismet creates a WxHuxleyKismet instead of a WxKismet (exe 0x114C1B70);
	  - WxKismet::OpenNewObjectMenu pops up WxHuxleyKismetNewObject (exe 0x114BE910);
	  - WxHuxleyKismet::OpenObjectOptionsMenu pops up WxHuxleyMBKismetObjectOptions (exe 0x11A853C0).
	The menu classes are in Port3240_HuxleyAIEditorMenus.cpp.

	PORT3240 notes: UnrealEd cannot see the HuxleyGame headers, so
	  - HuxleyCharacter / HuxleySeqAct_AIProxy / HuxleyQuestSequenceProxy are reached by class lookup and property names;
	  - the two HuxleyGame members the exe calls directly are declared on local mirror classes with the exe's names:
	    UHuxleySeqAct_AIProxy::AddExternalVariableLinks (non-virtual, HuxleyAISequence 0x111B3CA0, resolved at the final
	    link) and UHuxleyQuestSequenceProxy::RebuildInputLinks (virtual slot 95 = first slot after USequenceOp, +380).
=============================================================================*/

#include "UnrealEd.h"
#include "HuxleyAIEditor.h"
#include "Kismet.h"
#include "EngineSequenceClasses.h"
#include "UnLinkedObjEditor.h"
#include "UnLinkedObjDrawUtils.h"
#include "ScopedTransaction.h"
#include "Port3240_HuxleyEdClasses.h"

#if GAMENAME == HUXLEYGAME

/** Mirrors of the HuxleyGame members the exe calls (see the file comment); never instantiated here. */
class UHuxleySeqAct_AIProxy : public USequenceAction
{
public:
	void AddExternalVariableLinks( USequence* AISequence );
};

class UHuxleyQuestSequenceProxy : public USequenceOp
{
public:
	virtual void RebuildInputLinks();
};

/** Retail values: the spacing of several new objects (exe dword_1239311C = Kismet's MultiEventSpacing) and the sequence size limit (dword_1239308C). */
static const INT HuxKismetMultiEventSpacing = 100;
static const INT HuxKismetMaxSequenceSize = 10000;


/** Reads an object valued property of a HuxleyGame object by name. */
static UObject* HuxGetObjectProperty( UObject* Object, const TCHAR* PropertyName )
{
	UObjectProperty* Property = FindField<UObjectProperty>( Object->GetClass(), PropertyName );
	check( Property );
	return *(UObject**)((BYTE*)Object + Property->Offset);
}

static void HuxSetObjectProperty( UObject* Object, const TCHAR* PropertyName, UObject* Value )
{
	UObjectProperty* Property = FindField<UObjectProperty>( Object->GetClass(), PropertyName );
	check( Property );
	*(UObject**)((BYTE*)Object + Property->Offset) = Value;
}

/** retail 0x11A84C90: the object when it is a HuxleyQuestSequenceProxy, NULL otherwise. */
static UHuxleyQuestSequenceProxy* HuxCastQuestProxy( UObject* Object )
{
	UClass* ProxyClass = Port3240_SC_HuxleyQuestSequenceProxy();
	if( Object && Object->IsA( ProxyClass ) )
	{
		return (UHuxleyQuestSequenceProxy*)Object;
	}
	return NULL;
}

/*-----------------------------------------------------------------------------
	WxHuxleyKismet
-----------------------------------------------------------------------------*/

BEGIN_EVENT_TABLE( WxHuxleyKismet, WxKismet )
	EVT_MENU( IDM_HAIM_QUEST_NEW_AIPROXY_VAR, WxHuxleyKismet::OnContextCreateAIProxy )
	EVT_MENU( IDM_HAIM_QUEST_NEW_QUESTPROXY, WxHuxleyKismet::OnContextCreateQuestProxy )
	EVT_MENU( IDM_HAIM_QUEST_UPDATE_CONNECTORS, WxHuxleyKismet::OnContextUpdateQuestProxyConnectors )
END_EVENT_TABLE()

WxHuxleyKismet::WxHuxleyKismet( wxWindow* InParent, wxWindowID InID, USequence* InSequence, const TCHAR* Title )
:	WxKismet( InParent, InID, InSequence, Title )
{
	// PORT3240: retail 0x11A84B90 (WxKismet constructor 0x114C5F00 and the vtables)
}

/** PORT3240: retail 0x11A853C0 */
void WxHuxleyKismet::OpenObjectOptionsMenu()
{
	WxHuxleyMBKismetObjectOptions menu( this );
	FTrackPopupMenu tpm( this, &menu );
	tpm.Show();
}

/** PORT3240: retail 0x11A84FC0: creates one HuxleySeqAct_AIProxy per actor in NewObjActors, wired to the actor's AI sequence. */
void WxHuxleyKismet::OnContextCreateAIProxy( wxCommandEvent& In )
{
	if( NewObjActors.Num() <= 0 )
	{
		return;
	}

	GEditor->Trans->Begin( TEXT("NewEvent") );
	Sequence->Modify();
	EmptySelection();

	UClass* CharacterClass = Port3240_SC_HuxleyCharacter();
	UClass* ProxyClass = Port3240_SC_HuxleySeqAct_AIProxy();

	for( INT i = 0 ; i < NewObjActors.Num() ; i++ )
	{
		AActor* Pawn = NewObjActors(i);
		UObject* AIComponent = ( Pawn && Pawn->IsA( CharacterClass ) ) ? HuxGetObjectProperty( Pawn, TEXT("AIComponent") ) : NULL;
		if( !AIComponent )
		{
			GEditor->Trans->End();
			RefreshViewport();
			appMsgf( AMT_OK, TEXT("It's not Huxley character type!") );
			return;
		}

		USequence* AISequence = (USequence*)HuxGetObjectProperty( AIComponent, TEXT("AISequence") );
		if( !AISequence )
		{
			GEditor->Trans->End();
			RefreshViewport();
			appMsgf( AMT_OK, TEXT("AISequence is NULL!") );
			return;
		}

		USequenceAction* NewProxy = ConstructObject<USequenceAction>( ProxyClass, Sequence, NAME_None, RF_Transactional );
		debugf( TEXT("Created new AI Proxy %s in sequence %s"), *NewProxy->GetName(), *Sequence->GetName() );

		if( bAttachVarsToConnector && ConnSeqOp && ConnType == LOC_VARIABLE )
		{
			// next to the variable connector the user dragged from
			FIntPoint ConnLoc = ConnSeqOp->GetConnectionLocation( ConnType, ConnIndex );
			NewProxy->ObjPosX = ConnLoc.X + (HuxKismetMultiEventSpacing * i) - 32;
			NewProxy->ObjPosY = ConnLoc.Y + 10;
		}
		else
		{
			NewProxy->ObjPosX = (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D + (FLOAT)(HuxKismetMultiEventSpacing * i));
			NewProxy->ObjPosY = (INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D);
			NewProxy->SnapPosition( KISMET_GRIDSIZE, HuxKismetMaxSequenceSize );
		}

		NewProxy->Modify();
		NewProxy->ObjName = FString::Printf( TEXT("%s AI Proxy"), *Pawn->GetName() );
		HuxSetObjectProperty( NewProxy, TEXT("AIProxyCharacter"), Pawn );
		((UHuxleySeqAct_AIProxy*)NewProxy)->AddExternalVariableLinks( AISequence );

		// the exe sets the parent and adds to SequenceObjects by hand (no AddSequenceObject)
		NewProxy->ParentSequence = Sequence;
		Sequence->SequenceObjects.AddItem( NewProxy );
		NewProxy->OnCreated();
		AddToSelection( NewProxy );
	}

	GEditor->Trans->End();
	RefreshViewport();
}

/** PORT3240: retail 0x11A85790: makes a HuxleyQuestSequenceProxy for the sequence selected in the generic browser. */
void WxHuxleyKismet::OnContextCreateQuestProxy( wxCommandEvent& In )
{
	USequence* SelectedSeq = Cast<USequence>( GEditor->GetSelectedObjects()->GetTop( USequence::StaticClass() ) );
	if( !SelectedSeq )
	{
		return;
	}

	const FScopedTransaction Transaction( TEXT("Create Quest Proxy") );
	Sequence->Modify();

	// Iterate over all objects making sure they import/export flags are unset (the exe does this and discards the text of the export that follows).
	for( FObjectIterator It; It; ++It )
	{
		It->ClearFlags( RF_TagImp | RF_TagExp );
	}

	FStringOutputDevice Ar;
	const FExportObjectInnerContext Context;
	UExporter::ExportToOutputDevice( &Context, SelectedSeq, NULL, Ar, TEXT("t3d"), 0, PPF_ExportsNotFullyQualified );

	INT NewPosX = (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D);
	INT NewPosY = (INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D);
	USequenceObject* NewObj = NewSequenceObject( Port3240_SC_HuxleyQuestSequenceProxy(), NewPosX, NewPosY, FALSE );
	UHuxleyQuestSequenceProxy* Proxy = HuxCastQuestProxy( NewObj );
	check( Proxy );

	HuxSetObjectProperty( Proxy, TEXT("SequenceTemplate"), SelectedSeq );
	Proxy->ObjName = FString::Printf( TEXT("Quest Proxy for %s"), *SelectedSeq->GetName() );
	Proxy->RebuildInputLinks();

	UpdatePropertyWindow();
	NotifyObjectsChanged();

	GetRootSequence()->UpdateNamedVarStatus();
}

/** PORT3240: retail 0x11A84D60 */
void WxHuxleyKismet::OnContextUpdateQuestProxyConnectors( wxCommandEvent& In )
{
	UHuxleyQuestSequenceProxy* Proxy = HuxCastQuestProxy( SelectedSeqObjs(0) );
	if( Proxy )
	{
		Proxy->RebuildInputLinks();
	}
}

#endif	// GAMENAME == HUXLEYGAME
