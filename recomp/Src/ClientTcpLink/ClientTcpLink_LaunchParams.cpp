// ClientTcpLink_LaunchParams.cpp - the Webzen (Korea) launcher command-line parser of Launch.cpp (0x10903E90).
//
// Called from GuardedMain (0x10904BA0) only when the nation type is "Korea" and the auto-patch launcher check is on; a non-zero
// return makes GuardedMain return -999 (exit the process). Not used by any other nation.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

// 0x1239A7B4 (data) / 0x1239A7B8 (num) / 0x1239A7BC (max): the web id (HuxleySubsystem_Link.cpp; g_strWebID is an alias).
extern FString GHuxleyWebID;
// 0x1239A7C0 / 0x1239A7C4 / 0x1239A7C8: the web key (HuxleySubsystem_Link.cpp).
extern FString g_strWebKey;
// 0x1239A7B0: the payment type, sent as the last field of the Verify packet (HuxleyGap_Link.cpp, GetPaymentType).
extern INT GHuxleyPaymentType;

// 0x10903E90  int __cdecl sub_10903E90(wchar_t* CmdLine)
//
// The Webzen launcher starts the game as   "<path to exe>" <WebID>|<WebKey>|<PaymentType>|...   (the tail after the payment
// type's own '|' is ignored). Steps:
//   1. Src = CmdLine. Strip the exe path: for every '"' in the line, Src = Right(len - 2 - index) of the ORIGINAL line, i.e. everything
//      after that quote AND one more character (the space). The last quote wins, because Str is never shortened inside the loop.
//   2. WebID = text before the first '|' (InStr is case sensitive, wcsstr). No '|' -> "WebzenParameterIDisfailed" box, return -999.
//      WebID empty (stricmp against byte_11CA833E, which is an ANSI "") -> same box, return -999. Else GHuxleyWebID = WebID.
//   3. Rest = text after that '|'. WebKey = text before the next '|'. No second '|' -> "WebzenParameterKeyisfailed" box, -999
//      (the missing-PaymentType case is therefore reported as a key failure). WebKey empty (byte_11CA833F, ANSI "") -> same box,
//      -999. Else g_strWebKey = WebKey.
//   4. Rest = text after the second '|'. A third '|' is looked for:
//        - none: GHuxleyPaymentType = atoi((char*)Rest)
//        - found: Type = text before it; empty (byte_11CA834A, ANSI "") -> "WebzenParameterPaymentTypeisfailed" box, -999;
//          else GHuxleyPaymentType = atoi((char*)Type).
//      Quirk: atoi is called on the raw WIDE buffer reinterpreted as char*, so only the first character is read ("12" parses as 1,
//      since the bytes are '1',0,'2',0 and the 0 ends the number). Kept as in retail.
//   5. Return 0.
// Every failure path shows the localized text (empty text if the key is missing) with appMsgf(0, text) (0x1097D8F0, AMT_OK).
// The three ANSI literals are empty strings; the exe pools them at odd addresses 0x11CA833E / 833F / 834A inside other literals.
INT HuxleyLaunch_ParseWebzenParameters(const TCHAR* CmdLine)
{
	FString Src(CmdLine);
	FString Str = Src;						// 0x10903EC0

	// 1. Skip the quoted exe path (see the quirk above).
	const INT Len = appStrlen(*Src);
	for (INT i = 0, Remaining = Len - 2; i < Len; i++, Remaining--)
	{
		if ((*Str)[i] == TEXT('"'))
		{
			Src = Str.Right(Remaining);		// 0x10903F61
		}
	}
	Str = Src;
	const INT SrcLen = appStrlen(*Src);

	// 2. WebID
	const INT IdEnd = Str.InStr(TEXT("|"));	// 0x10904086, case sensitive
	if (IdEnd == INDEX_NONE)
	{
		appMsgf(AMT_OK, *LocalizeError(TEXT("WebzenParameterIDisfailed"), TEXT("Launch")));	// 0x10904619
		return -999;
	}
	FString WebID = Str.Left(IdEnd);
	if (appStricmp(*WebID, TEXT("")) == 0)	// 0x10904135, vs byte_11CA833E = ""
	{
		appMsgf(AMT_OK, *LocalizeError(TEXT("WebzenParameterIDisfailed"), TEXT("Launch")));	// 0x1090417C
		return -999;
	}
	GHuxleyWebID = WebID;					// 0x109041EE..0x10904221
	Src = Str.Right(SrcLen - IdEnd - 1);	// 0x10904238
	Str = Src;
	const INT KeyRestLen = appStrlen(*Src);

	// 3. WebKey
	const INT KeyEnd = Str.InStr(TEXT("|"));	// 0x10904343
	if (KeyEnd == INDEX_NONE)
	{
		appMsgf(AMT_OK, *LocalizeError(TEXT("WebzenParameterKeyisfailed"), TEXT("Launch")));	// 0x109045CE
		return -999;
	}
	FString WebKey = Str.Left(KeyEnd);
	if (appStricmp(*WebKey, TEXT("")) == 0)	// 0x109043B0, vs byte_11CA833F = ""
	{
		appMsgf(AMT_OK, *LocalizeError(TEXT("WebzenParameterKeyisfailed"), TEXT("Launch")));	// 0x109043CD
		return -999;
	}
	g_strWebKey = WebKey;					// 0x10904413
	Src = Str.Right(KeyRestLen - KeyEnd - 1);	// 0x10904427
	Str = Src;

	// 4. Payment type
	const INT TypeEnd = Str.InStr(TEXT("|"));	// 0x10904499
	if (TypeEnd == INDEX_NONE)
	{
		GHuxleyPaymentType = atoi((const char*)*Src);	// 0x10904585, wide buffer read as char* (see quirk)
	}
	else
	{
		FString PaymentType = Str.Left(TypeEnd);	// 0x109044B8
		if (appStricmp(*PaymentType, TEXT("")) == 0)	// 0x109044E3, vs byte_11CA834A = ""
		{
			appMsgf(AMT_OK, *LocalizeError(TEXT("WebzenParameterPaymentTypeisfailed"), TEXT("Launch")));	// 0x109044FF
			return -999;
		}
		GHuxleyPaymentType = atoi((const char*)*PaymentType);	// 0x1090455A
	}
	return 0;
}
