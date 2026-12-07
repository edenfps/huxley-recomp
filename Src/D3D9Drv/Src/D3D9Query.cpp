/*=============================================================================
	D3D9Query.cpp: D3D query RHI implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "D3D9DrvPrivate.h"

FOcclusionQueryRHIRef FD3D9DynamicRHI::CreateOcclusionQuery()
{
	TRefCountPtr<FD3D9OcclusionQuery> OcclusionQuery;
	VERIFYD3DRESULT_TEXT(Direct3DDevice->CreateQuery(D3DQUERYTYPE_OCCLUSION,(IDirect3DQuery9**)OcclusionQuery.GetInitReference()),"GDirect3DDevice->CreateQuery(D3DQUERYTYPE_OCCLUSION,OcclusionQuery.GetInitReference())");
	return OcclusionQuery.GetReference();
}

UBOOL FD3D9DynamicRHI::GetOcclusionQueryResult(FOcclusionQueryRHIParamRef OcclusionQueryRHI,DWORD& OutNumPixels,UBOOL bWait)
{
	DYNAMIC_CAST_D3DRESOURCE(OcclusionQuery,OcclusionQuery);
	return GetQueryData(OcclusionQuery,&OutNumPixels,sizeof(OutNumPixels),bWait);
}

/** Retail 0x110D9F80: polls the query without a timeout; a lost device zeroes the result and fails the query. */
UBOOL FD3D9DynamicRHI::GetQueryData(IDirect3DQuery9* Query,void* Data,SIZE_T DataSize,UBOOL bWait)
{
	while(1)
	{
		// Request the data from the query.
		HRESULT Result;
		while((Result = Query->GetData(Data,DataSize,D3DGETDATA_FLUSH)) == S_FALSE)
		{
			// Return failure if the query isn't complete, and waiting wasn't requested.
			if(!bWait)
			{
				return FALSE;
			}
		}

		if(Result == D3DERR_DEVICELOST)
		{
			// This variable is checked periodically by the main thread.
			bDeviceLost = TRUE;
			appMemzero(Data,DataSize);
			return FALSE;
		}

		if(SUCCEEDED(Result))
		{
			return TRUE;
		}
	}
}

void FD3D9EventQuery::IssueEvent()
{
	Query->Issue(D3DISSUE_END);
}

void FD3D9EventQuery::WaitForCompletion()
{
	// Retail 0x110CEE20: polls the event query, yielding the CPU between polls, until it signals, the device is lost or 500 ms passed.
	const DOUBLE StartTime = appSeconds();
	while(1)
	{
		DWORD bRenderingIsFinished = 0;
		const HRESULT Result = Query->GetData(&bRenderingIsFinished,sizeof(bRenderingIsFinished),D3DGETDATA_FLUSH);
		if(SUCCEEDED(Result))
		{
			if(Result == S_OK && bRenderingIsFinished)
			{
				return;
			}
			appSleep(0.0f);
		}
		else if(Result == D3DERR_DEVICELOST)
		{
			// This variable is checked periodically by the main thread.
			D3DRHI->bDeviceLost = TRUE;
			return;
		}
		else
		{
			VERIFYD3DRESULT(Result);
		}

		if((appSeconds() - StartTime) > 0.5)
		{
			GLog->Logf(TEXT("Timed out while waiting for GPU to catch up. (500 ms)"));
			return;
		}
	}
}

void FD3D9EventQuery::InitDynamicRHI()
{
	VERIFYD3DRESULT_TEXT(D3DRHI->GetDevice()->CreateQuery(D3DQUERYTYPE_EVENT,Query.GetInitReference()),"GDirect3DDevice->CreateQuery(D3DQUERYTYPE_EVENT,Query.GetInitReference())");

	// Initialize the query by issuing an initial event.
	IssueEvent();
}
void FD3D9EventQuery::ReleaseDynamicRHI()
{
	Query = NULL;
}
