// HuxleySequence_01.types.h - helpers defined in huxleysequence.cpp slice 01 (idx 1-32, 0x11252920-0x11254E00)
// that other slices of the same file also call. They are file-level (non-member) functions of huxleysequence.cpp.
#pragma once

#ifndef RECOMP_TYPE_HxSeqHelpers01
#define RECOMP_TYPE_HxSeqHelpers01

// 0x112547C0 (cdecl, caller cleans: Op, Desc, Out): collects the objects linked to the object-variable links of Op whose
// link description is Desc (USequenceOp::GetObjectVars), skipping null and pending-kill objects, and adds each one to
// Out with AddUniqueItem. Returns Out.Num(). A NULL Op just returns Out.Num(). Called by GetProperty::Activated
// (0x11254E00) and by the function at 0x1126FCD0 (a later slice).
extern INT HxSeq_GetValidObjectVars(USequenceOp* Op, const TCHAR* Desc, TArray<UObject*>& Out);

// 0x11254890 (cdecl): resolves a property path of the form  Name  /  Name(Index)  /  Name.Rest  /  Name(Index).Rest
// against the data block Base that has the layout of Struct. Returns the address of the property value (for an array
// element the address of the element, for an array without index the address of the FArray) and stores the last
// property found in OutProp. Returns NULL (with a log line) when the path does not resolve. Recurses through object
// and struct properties. File: HuxleySequence.cpp (check at line 455).
extern BYTE* HxSeq_FindPropertyAddress(BYTE* Base, UStruct* Struct, const TCHAR* Path, UProperty*& OutProp);

// 0x11254DE0 (cdecl): same, with the struct taken from the object's own class (Obj->GetClass()).
extern BYTE* HxSeq_FindPropertyAddress(UObject* Obj, const TCHAR* Path, UProperty*& OutProp);

#endif
