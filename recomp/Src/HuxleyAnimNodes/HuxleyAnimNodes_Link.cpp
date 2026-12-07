// HuxleyAnimNodes_Link.cpp - link wave 1 ("gap" agent): symbols HuxleyAnimNodes references and nobody defined.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

// 0x10D760E0 (__stdcall, 3240 UAnimNodeBlendBase code, not in the 490 engine): index of the direct child of Parent that is Node (an
// anim-sequence child), or that contains Node further down (a non-sequence child that is a blend node, searched recursively);
// -1 when Node is not below Parent. A NULL child is skipped.
INT __stdcall HxAnimBlendBase_FindChildContaining(UAnimNodeBlendBase* Parent, UAnimNodeSequence* Node)
{
	for (INT ChildIndex = 0; ChildIndex < Parent->Children.Num(); ChildIndex++)
	{
		UAnimNode* Child = Parent->Children(ChildIndex).Anim;
		if (Child && Child->IsA(UAnimNodeSequence::StaticClass()))
		{
			if (Child == Node)
			{
				return ChildIndex;
			}
			continue;
		}
		UAnimNodeBlendBase* BlendChild = Cast<UAnimNodeBlendBase>(Child);
		if (BlendChild && HxAnimBlendBase_FindChildContaining(BlendChild, Node) >= 0)
		{
			return ChildIndex;
		}
	}
	return -1;
}
