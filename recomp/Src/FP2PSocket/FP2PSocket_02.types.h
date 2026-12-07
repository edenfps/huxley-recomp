// FP2PSocket_02.types.h - helpers for fp2psocket.cpp slice 02 (idx 59-102, 0x111D4260 - 0x111D6130).
// Offsets are the 32-bit retail ones (64BIT: every pointer, SOCKET, vtable and CRITICAL_SECTION member moves).
//
// This slice adds no new data class: the types it works on (FUDPSocketHelper, FP2PSocketManager, FP2PSocket, FP2PHolePack,
// FP2PHolePackQueue, FP2PPingManager, FP2PPingClientMap, FP2PNatTestPeer) are declared by FP2PSocket_01.types.h,
// FP2PSocket_03.types.h and ClientTcpLink_12.types.h; this header only includes them (03 first, so that FP2PSocket is the
// fully typed one) and adds
//   * small free helpers that stand in for the exe's std::list / std::map instantiations (the exe's containers are MSVC10
//     std::list / std::map backed by GMalloc; the helpers below keep that exact node layout and algorithm, written out
//     once instead of once per element type),
//   * FP2PRelayRouteNode, the std::map<__int64, sockaddr_in> node of FP2PSocket::RelayMap (slice 03 guessed its layout),
//   * FP2PNetworkAddrWire, the 12-byte packed record of client opcode 196,
//   * accessors for fields whose names differ between the 01 and 03 headers.
// Every type is wrapped in RECOMP_TYPE_<Name> for the integrator.
#pragma once

// The container helpers can be compiled stand-alone for testing (-DRECOMP_P2P_CONTAINER_TEST): the allocator is then malloc/free
// and no engine header is pulled in.
#ifndef RECOMP_P2P_CONTAINER_TEST
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "FP2PSocket_03.types.h"
#include "FP2PSocket_01.types.h"
#define P2P_ALLOC(Size) appMalloc((Size), 8)         // GMalloc->Malloc(Size, 8) (vtable slot 1)
#define P2P_FREE(Ptr)   appFree(Ptr)                 // GMalloc->Free(Ptr)      (vtable slot 3)
#else
#include <stdlib.h>
typedef int INT;
typedef unsigned char BYTE;
typedef unsigned long long QWORD;
#define P2P_ALLOC(Size) malloc(Size)
#define P2P_FREE(Ptr)   free(Ptr)
#endif

/*-----------------------------------------------------------------------------
	std::list<T*> as the exe lays it out. Node = {Next, Prev, Value}; the head is a node whose Value is never used.
	Head allocation: 0x111D3130 (GMalloc->Malloc(12, 8), Next = Prev = itself).
-----------------------------------------------------------------------------*/
#ifndef RECOMP_P2P_CONTAINER_HELPERS
#define RECOMP_P2P_CONTAINER_HELPERS

// 0x111D3130
template<class N> inline N* P2PListNewHead()
{
	N* Head = (N*)P2P_ALLOC(sizeof(N));
	if( Head )
	{
		Head->Next = Head;
		Head->Prev = Head;
	}
	return Head;
}

// std::list::clear: 0x111D2190 / 0x111D21E0 (identical copies). Unlinks everything first, then frees the nodes.
template<class N> inline void P2PListClear(N* Head, INT& Size)
{
	N* Node = Head->Next;
	Head->Next = Head;
	Head->Prev = Head;
	Size = 0;
	while( Node != Head )
	{
		N* NextNode = Node->Next;
		P2P_FREE(Node);
		Node = NextNode;
	}
}

// std::list::push_back: node 0x111D3280 / 0x111D3340, size++ 0x111D2420 / 0x111D2590 (the exe throws length_error("list<T> too long")
// when Size would pass 0x3FFFFFFF; not reproduced), then the splice in front of the head.
template<class N, class V> inline N* P2PListPushBack(N* Head, INT& Size, V Value)
{
	N* Node = (N*)P2P_ALLOC(sizeof(N));
	if( Node )
	{
		Node->Next = Head;
		Node->Prev = Head->Prev;
		Node->Value = Value;
	}
	++Size;
	Head->Prev = Node;
	Node->Prev->Next = Node;
	return Node;
}

// std::list::erase(iterator): 0x111D2110. Returns the following node; erasing the head is a no-op.
template<class N> inline N* P2PListErase(N* Head, INT& Size, N* Where)
{
	N* NextNode = Where->Next;
	if( Where != Head )
	{
		Where->Prev->Next = NextNode;
		NextNode->Prev = Where->Prev;
		P2P_FREE(Where);
		--Size;
	}
	return NextNode;
}

/*-----------------------------------------------------------------------------
	std::map red-black tree as the exe lays it out (MSVC10 xtree). Node = {Left, Parent, Right, <pair>, Color, IsNil};
	Color: 0 = red, 1 = black. The head node (IsNil = 1, Color = 1) keeps the root in Parent, begin() in Left and the
	rightmost node in Right; an empty tree has all three pointing at the head.
	Head allocation is one per map type in the exe (0x111D3430 for the INT map, 0x111D3480-ish for the QWORD map).
-----------------------------------------------------------------------------*/

template<class N> inline N* P2PTreeMin(N* Node) { while( !Node->Left->IsNil ) Node = Node->Left; return Node; }
template<class N> inline N* P2PTreeMax(N* Node) { while( !Node->Right->IsNil ) Node = Node->Right; return Node; }

// iterator ++ : 0x111CFF50 (INT map), 0x111D0170 (QWORD map)
template<class N> inline N* P2PTreeNext(N* Ptr)
{
	if( Ptr->IsNil )
	{
		return Ptr;
	}
	if( !Ptr->Right->IsNil )
	{
		return P2PTreeMin(Ptr->Right);
	}
	N* ParentNode;
	while( !(ParentNode = Ptr->Parent)->IsNil && Ptr == ParentNode->Right )
	{
		Ptr = ParentNode;
	}
	return ParentNode;
}

// rotate left / right around Where: 0x111D0E00 / 0x111CFAC0 (INT map), 0x111D1090 / 0x111D10E0 (QWORD map)
template<class N> inline void P2PTreeLRotate(N* Head, N* Where)
{
	N* Node = Where->Right;
	Where->Right = Node->Left;
	if( !Node->Left->IsNil )
	{
		Node->Left->Parent = Where;
	}
	Node->Parent = Where->Parent;
	if( Where == Head->Parent )
	{
		Head->Parent = Node;
	}
	else if( Where == Where->Parent->Left )
	{
		Where->Parent->Left = Node;
	}
	else
	{
		Where->Parent->Right = Node;
	}
	Node->Left = Where;
	Where->Parent = Node;
}

template<class N> inline void P2PTreeRRotate(N* Head, N* Where)
{
	N* Node = Where->Left;
	Where->Left = Node->Right;
	if( !Node->Right->IsNil )
	{
		Node->Right->Parent = Where;
	}
	Node->Parent = Where->Parent;
	if( Where == Head->Parent )
	{
		Head->Parent = Node;
	}
	else if( Where == Where->Parent->Right )
	{
		Where->Parent->Right = Node;
	}
	else
	{
		Where->Parent->Left = Node;
	}
	Node->Right = Where;
	Where->Parent = Node;
}

// std::map::_Erase(root): 0x111D2330 (INT map) / 0x111D23C0 (QWORD map). Frees the subtree, recursing on the right child.
template<class N> inline void P2PTreeFreeSubtree(N* Node)
{
	while( !Node->IsNil )
	{
		P2PTreeFreeSubtree(Node->Right);
		N* LeftNode = Node->Left;
		P2P_FREE(Node);
		Node = LeftNode;
	}
}

// std::map::clear tail shared by 0x111D5660 / 0x111D5BB0 / 0x111D45B0 / 0x111D4E40: free every node, head points at itself.
template<class N> inline void P2PTreeClear(N* Head, INT& Size)
{
	P2PTreeFreeSubtree(Head->Parent);
	Head->Parent = Head;
	Size = 0;
	Head->Left = Head;
	Head->Right = Head;
}

// std::map::erase(iterator): 0x111D2CF0 (INT map), 0x111D2FC0-family (QWORD map). Returns the iterator after Where.
template<class N> inline N* P2PTreeErase(N* Head, INT& Size, N* Where)
{
	N* Erased = Where;
	N* Result = P2PTreeNext(Where);       // ++Where before the unlink
	N* Node = Erased;
	N* Fix;
	N* FixParent;

	if( Node->Left->IsNil )
	{
		Fix = Node->Right;
	}
	else if( Node->Right->IsNil )
	{
		Fix = Node->Left;
	}
	else
	{
		Node = Result;                    // two subtrees: the successor takes the erased node's place
		Fix = Node->Right;
	}

	if( Node == Erased )                  // at most one subtree: relink it
	{
		FixParent = Erased->Parent;
		if( !Fix->IsNil )
		{
			Fix->Parent = FixParent;
		}
		if( Head->Parent == Erased )
		{
			Head->Parent = Fix;
		}
		else if( FixParent->Left == Erased )
		{
			FixParent->Left = Fix;
		}
		else
		{
			FixParent->Right = Fix;
		}
		if( Head->Left == Erased )
		{
			Head->Left = Fix->IsNil ? FixParent : P2PTreeMin(Fix);
		}
		if( Head->Right == Erased )
		{
			Head->Right = Fix->IsNil ? FixParent : P2PTreeMax(Fix);
		}
	}
	else                                  // two subtrees, Node is the successor
	{
		Erased->Left->Parent = Node;
		Node->Left = Erased->Left;
		if( Node == Erased->Right )
		{
			FixParent = Node;
		}
		else
		{
			FixParent = Node->Parent;
			if( !Fix->IsNil )
			{
				Fix->Parent = FixParent;
			}
			FixParent->Left = Fix;
			Node->Right = Erased->Right;
			Erased->Right->Parent = Node;
		}
		if( Head->Parent == Erased )
		{
			Head->Parent = Node;
		}
		else if( Erased->Parent->Left == Erased )
		{
			Erased->Parent->Left = Node;
		}
		else
		{
			Erased->Parent->Right = Node;
		}
		Node->Parent = Erased->Parent;
		BYTE SwapColor = Node->Color;
		Node->Color = Erased->Color;
		Erased->Color = SwapColor;
	}

	if( Erased->Color == 1 )              // an erased black link: rebalance
	{
		while( Fix != Head->Parent && Fix->Color == 1 )
		{
			if( Fix == FixParent->Left )
			{
				N* Sibling = FixParent->Right;
				if( Sibling->Color == 0 )
				{
					Sibling->Color = 1;
					FixParent->Color = 0;
					P2PTreeLRotate(Head, FixParent);
					Sibling = FixParent->Right;
				}
				if( Sibling->IsNil )
				{
					Fix = FixParent;
				}
				else if( Sibling->Left->Color == 1 && Sibling->Right->Color == 1 )
				{
					Sibling->Color = 0;
					Fix = FixParent;
				}
				else
				{
					if( Sibling->Right->Color == 1 )
					{
						Sibling->Left->Color = 1;
						Sibling->Color = 0;
						P2PTreeRRotate(Head, Sibling);
						Sibling = FixParent->Right;
					}
					Sibling->Color = FixParent->Color;
					FixParent->Color = 1;
					Sibling->Right->Color = 1;
					P2PTreeLRotate(Head, FixParent);
					break;
				}
			}
			else
			{
				N* Sibling = FixParent->Left;
				if( Sibling->Color == 0 )
				{
					Sibling->Color = 1;
					FixParent->Color = 0;
					P2PTreeRRotate(Head, FixParent);
					Sibling = FixParent->Left;
				}
				if( Sibling->IsNil )
				{
					Fix = FixParent;
				}
				else if( Sibling->Right->Color == 1 && Sibling->Left->Color == 1 )
				{
					Sibling->Color = 0;
					Fix = FixParent;
				}
				else
				{
					if( Sibling->Left->Color == 1 )
					{
						Sibling->Right->Color = 1;
						Sibling->Color = 0;
						P2PTreeLRotate(Head, Sibling);
						Sibling = FixParent->Left;
					}
					Sibling->Color = FixParent->Color;
					FixParent->Color = 1;
					Sibling->Left->Color = 1;
					P2PTreeRRotate(Head, FixParent);
					break;
				}
			}
			FixParent = Fix->Parent;
		}
		Fix->Color = 1;
	}

	P2P_FREE(Erased);
	if( Size )
	{
		--Size;
	}
	return Result;
}

#endif // RECOMP_P2P_CONTAINER_HELPERS

#ifndef RECOMP_P2P_CONTAINER_TEST

/*-----------------------------------------------------------------------------
	Slice 02 types
-----------------------------------------------------------------------------*/

// The node of FP2PSocket::RelayMap (std::map<unsigned __int64, sockaddr_in>, head at socket+0x114). The key is {port WORD
// (zero-extended) in the low dword, address in the high dword} as SendTo (0x111D6BB0) builds it; the value is the relay
// sockaddr_in that SendTo then sends to. 48 bytes, allocated with 8-byte alignment (QWORD key). Slice 03's FP2PRelayMapNode
// has the same offsets for the value (+0x18) but treats the key as two INTs at +0x0C/+0x10 and has no colour byte; the exe
// (0x111D4C40 insert, 0x111D5A30 find: key at +0x10, colour at +0x28, IsNil at +0x29) puts the key at +0x10 only.
#ifndef RECOMP_TYPE_FP2PRelayRouteNode
#define RECOMP_TYPE_FP2PRelayRouteNode
struct FP2PRelayRouteNode
{
	FP2PRelayRouteNode* Left;     // +0x00
	FP2PRelayRouteNode* Parent;   // +0x04
	FP2PRelayRouteNode* Right;    // +0x08
	DWORD               Pad0C;    // +0x0C  alignment of the QWORD
	QWORD               Key;      // +0x10  port (low dword) | address << 32
	sockaddr_in         Value;    // +0x18  the relay endpoint (port at +0x1A, address at +0x1C)
	BYTE                Color;    // +0x28  0 = red, 1 = black
	BYTE                IsNil;    // +0x29
};
#endif

// The std::map header at FP2PSocket+0x114 (proxy, head, size).
#ifndef RECOMP_TYPE_FP2PRelayRouteMap
#define RECOMP_TYPE_FP2PRelayRouteMap
struct FP2PRelayRouteMap
{
	DWORD               Proxy;    // +0x00
	FP2PRelayRouteNode* Head;     // +0x04
	INT                 Size;     // +0x08
};
#endif

// Client opcode 196 payload element (UDPSocketHelper::SendP2PNetworkAddresses), 12 bytes, UNALIGNED (the exe stores with
// 16-bit moves at +4 and +10): my view of the relay table, one entry per relay server.
#ifndef RECOMP_TYPE_FP2PNetworkAddrWire
#define RECOMP_TYPE_FP2PNetworkAddrWire
#pragma pack(push, 1)
struct FP2PNetworkAddrWire
{
	DWORD RelayAddress;     // +0   relay server sin_addr as stored (network order)
	WORD  RelayPort;        // +4   ntohs(relay sin_port) = host order
	DWORD MyAddress;        // +6   my address as that relay server saw it (network order)
	WORD  MyPort;           // +10  ntohs(that port) = host order
};
#pragma pack(pop)
#endif

/*-----------------------------------------------------------------------------
	Field accessors that do not depend on which slice's spelling of FP2PRelayServer / FP2PSocket is in force.
-----------------------------------------------------------------------------*/

// FP2PRelayServer (36 bytes): +0x10 flag word (slice 01 "Mask", slice 03 "Flags"), +0x14 my address as the server saw it
// (slice 01 "Public", slice 03 "MyAddress"). Bit 0 = still waiting for the NATTypeCheck reply, the reply sets the word to 2.
inline INT&         P2PRelayFlags(FP2PRelayServer& Server)   { return *(INT*)((BYTE*)&Server + 0x10); }
inline sockaddr_in& P2PRelayMyAddr(FP2PRelayServer& Server)  { return *(sockaddr_in*)((BYTE*)&Server + 0x14); }

inline FP2PRelayRouteMap& P2PSocket_RelayRoutes(FP2PSocket* Socket) { return *(FP2PRelayRouteMap*)Socket->RelayMap; }    // +0x114
inline INT&               P2PSocket_HolePunchOKSent(FP2PSocket* Socket){ return Socket->Unknown10C; }                    // +0x10C, name ours

// Slice 02 defines these as free functions (the classes are owned by slices 01/03, whose headers declare the other members):
// FP2PHolePackQueue is a member of the socket, so its constructor / destructor / Clear / AddTestHolePack are written as helpers.
void P2PHolePackQueue_Construct(FP2PHolePackQueue* Queue);                // 0x111D54A0
void P2PHolePackQueue_Destruct(FP2PHolePackQueue* Queue);                 // 0x111D5F10
void FP2PSocket_ClearRelayRoutes(FP2PSocket* Socket);                     // 0x111D45B0
void P2PRelayRouteMap_Destruct(FP2PRelayRouteMap* Routes);                // 0x111D5C30
INT  FP2PSocket_RecvThreadMain(FP2PSocket* Socket);                       // 0x111D45F0
void FP2PSocket_ClearPingClients(FP2PSocket* Socket);                     // 0x111D5860

// Names the other modules already call, defined in FP2PSocket_02.cpp (only those listed here are new; the rest are declared by
// ClientTcpLink_12.types.h and FP2PSocket_03.types.h):
void DestructHuxleyP2PSharedState(FHuxleyP2PSharedState* State);          // 0x111D4750 (ClientTcpLink_04 declares it locally)
// Older ClientTcpLink aliases of functions of this slice (kept so those slices link; each forwards to the canonical one):
void HuxleyP2PSocket_Reset(FSocket* Socket);                              // ClientTcpLink_11 name of 0x111D5860
void HuxleyP2PSocket_ClearHoleList(FSocket* Socket);                      // ClientTcpLink_11 name of 0x111D45B0 (it clears the relay route map, not a hole list)
void HuxleyP2PSocket_AddTestHolePack(void* pHolePunch, sockaddr_in Peer, sockaddr_in Second, INT nStartMs, INT nStepMs);   // ClientTcpLink_11 name of 0x111D5FA0
void FP2PSocket_ClearPeerTable(FSocket* pSocket);                         // ClientTcpLink_14 name of 0x111D54E0 (applies +0x18 itself)
void FP2PSocket_ClearPeerSockets(FSocket* pSocket);                       // ClientTcpLink_14 name of 0x111D5860
void FP2PSocket_ClearRelayMap(FSocket* pSocket);                          // ClientTcpLink_14 name of 0x111D45B0

#endif // RECOMP_P2P_CONTAINER_TEST
