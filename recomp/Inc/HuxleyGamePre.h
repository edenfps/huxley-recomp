// Everything that must be declared before the real 3240 script-compiler headers of HuxleyGame / HuxleyMMOGame
// (C:\HuxleyEngine3240\Src\HuxleyGame\Inc, Src\HuxleyMMOGame\Inc; private tree, reached through the include path only):
//   * the engine headers (RecompEngine.h),
//   * forward declarations of every Huxley class (class cpptext written by tools/decls2cpptext.py names classes bare),
//   * the Webzen native types that Huxley's own structcpptext in the .uc refers to (USERSTATUS_*, LPCUSTOM, byte ...).
// Hand-written headers of this folder (HuxleyTcpLink.h, HuxleyNativeOnly.h, *.types.h) come after the generated ones.
#pragma once
#include "RecompEngine.h"
#include "HuxleyForward.h"

// Webzen's protocol-layer types used by structcpptext (HuxleyPlayerWrapper.uc: F_Player_, F_Custom_; ...).
typedef BYTE byte;
enum { USERSTATUS_NORMAL = 1 };             // F_Player_ default (docs/COMPLETION.md: exported value 1)
// Wire-form (protocol) structs the structcpptext constructors copy from. Only the members the constructors read are declared;
// the real layouts are Webzen's shared protocol headers (not in the exported .uc). F_Custom_ is 25 bytes of BYTEs.
#pragma pack(push, 1)
struct _Custom_
{
    BYTE byHair, byColor, bySkin, byEye1, byEye2, byEye3, byNose1, byNose2, byNose3, byNose4,
         byMouth1, byMouth2, byMouth3, byJaws1, byJaws2, byFace1, byFace2,
         byEyeBrow1, byEyeBrow2, byEyeBrow3, byEyeBrow4, byMakeUp, byPersonality, byPersonalityX, byPersonalityY;
};
struct _CharInfoWire    { SWORD snLevel; BYTE byStyle, byRank, byJob; INT nLunaritesFuel, nNick, nTitle; };
struct _PointInfoWire   { INT nBP; WORD wLP; };
struct _PlayerPropertyWire { INT nRespawnCount; BYTE byInvenExpandStep, byBankExpandStep; };
#pragma pack(pop)
typedef _Custom_* LPCUSTOM;
typedef _CharInfoWire* LPCHARINFO;
typedef _PointInfoWire* LPPOINTINFO;
typedef _PlayerPropertyWire* LPPLAYERPROPERTY;
