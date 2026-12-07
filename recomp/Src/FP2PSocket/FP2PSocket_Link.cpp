// FP2PSocket_Link.cpp - link wave 1 ("net"): the P2P pieces the FP2PSocket slices reference but nobody defined.
//   * GHuxley_Flag_123A2BF8 (0x123A2BF8) is the engine's GIsRequestingExit: appRequestExit (0x1097B680) ends by storing 1 there and the
//     P2P suspend/resume/close paths test it before logging. Aliased at link time instead of defining a second variable.
//   * the MSVC8 std::map / std::list members of the ping bookkeeping the slices only declared (constructors, destructors, find,
//     iterator ++), and the relay route find (0x111D5B10).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "FP2PSocket_02.types.h"

// ?GHuxley_Flag_123A2BF8@@3HA is `int GHuxley_Flag_123A2BF8`; ?GIsRequestingExit@@3HA is the engine's `UBOOL GIsRequestingExit`.
// (call sites now use GIsRequestingExit directly)

/*-----------------------------------------------------------------------------
	std::list<FP2PPingInfo>
-----------------------------------------------------------------------------*/

// 0x111D3170 allocates the sentinel node (Next = Prev = itself); the container itself is {proxy, head, size}
FP2PPingInfoList::FP2PPingInfoList()
{
	Proxy = 0;
	Head = P2PListNewHead<FP2PPingInfoNode>();
	Size = 0;
}

// clear + free the sentinel
FP2PPingInfoList::~FP2PPingInfoList()
{
	P2PListClear(Head, Size);
	P2P_FREE(Head);
	Head = NULL;
	Size = 0;
}

/*-----------------------------------------------------------------------------
	std::map<INT, FP2PPingClient*>
-----------------------------------------------------------------------------*/

// 0x111D3430 allocates the head node (24 bytes: links, colour = black, IsNil), _Init points root / leftmost / rightmost at it
FP2PPingClientMap::FP2PPingClientMap()
{
	Proxy = 0;
	Head = (FP2PPingClientMapNode*)P2P_ALLOC(sizeof(FP2PPingClientMapNode));
	Head->Left = Head;
	Head->Parent = Head;
	Head->Right = Head;
	Head->Key = 0;
	Head->Value = NULL;
	Head->Color = 1;
	Head->IsNil = 1;
	Size = 0;
}

static void P2PPingClientMapFreeSubtree(FP2PPingClientMapNode* Node)
{
	while (!Node->IsNil)
	{
		P2PPingClientMapFreeSubtree(Node->Right);
		FP2PPingClientMapNode* Left = Node->Left;
		P2P_FREE(Node);
		Node = Left;
	}
}

// 0x111D5BB0: erase everything (the values are not owned), free the head
FP2PPingClientMap::~FP2PPingClientMap()
{
	P2PPingClientMapFreeSubtree(Head->Parent);
	P2P_FREE(Head);
	Head = NULL;
	Size = 0;
}

// 0x111D5980 lower_bound on the key, then "equal?" test; returns Head (end) when the key is absent
FP2PPingClientMapNode* FP2PPingClientMap::Find(INT InKey)
{
	FP2PPingClientMapNode* Where = Head;
	FP2PPingClientMapNode* Node = Head->Parent;
	while (!Node->IsNil)
	{
		if (Node->Key >= InKey)
		{
			Where = Node;
			Node = Node->Left;
		}
		else
		{
			Node = Node->Right;
		}
	}
	if (Where == Head || InKey < Where->Key)
	{
		return Head;
	}
	return Where;
}

// 0x111CFF50 iterator ++ (in-order successor)
FP2PPingClientMapNode* FP2PPingClientMap::Next(FP2PPingClientMapNode* Node)
{
	return P2PTreeNext(Node);
}

/*-----------------------------------------------------------------------------
	std::map<QWORD, sockaddr_in> (FP2PSocket::RelayMap)
-----------------------------------------------------------------------------*/

// 0x111D5B10 (lower_bound 0x111D1050 + equality test). pRelayMap is the map header at FP2PSocket+0x114, pKey a QWORD key
// {port widened to INT, address}. Returns the node or NULL when the key is absent.
FP2PRelayMapNode* P2PSocket_FindRelayPeer(void* pRelayMap, const void* pKey)
{
	FP2PRelayRouteMap* Map = (FP2PRelayRouteMap*)pRelayMap;
	const QWORD Key = *(const QWORD*)pKey;
	FP2PRelayRouteNode* Where = Map->Head;
	FP2PRelayRouteNode* Node = Map->Head->Parent;
	while (!Node->IsNil)
	{
		if (Node->Key >= Key)
		{
			Where = Node;
			Node = Node->Left;
		}
		else
		{
			Node = Node->Right;
		}
	}
	if (Where == Map->Head || Key < Where->Key)
	{
		return NULL;
	}
	return (FP2PRelayMapNode*)Where;
}
