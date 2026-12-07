// HanSdk.h - the Hangame client SDK DLLs the retail exe imports (HanAuthForClient.dll, HanReportForClient.dll,
// HanPollForClient.dll; all shipped in Binaries). __stdcall, undecorated export names: the import libraries in recomp/lib
// (built from stub DLLs by recomp/lib/mk.cmd) export the undecorated names, so the stdcall __imp_ references are bound
// to them with /alternatename. Retail calls them through the IAT (e.g. 0x1090598A call ds:__imp_HanAuthInit).
#pragma once
extern "C"
{
__declspec(dllimport) INT __stdcall HanAuthInit(const ANSICHAR* GameId, INT ServiceCode);
__declspec(dllimport) INT __stdcall HanAuthInitGameString(const ANSICHAR* GameString);
__declspec(dllimport) INT __stdcall HanAuthForClientGameString(const ANSICHAR* GameString);
__declspec(dllimport) INT __stdcall HanAuthGetServiceTypeCode(const ANSICHAR* GameString, INT* OutCode);
__declspec(dllimport) INT __stdcall HanAuthGetId(const ANSICHAR* GameString, ANSICHAR* OutId, INT Size);
__declspec(dllimport) INT __stdcall HanAuthRefresh(const ANSICHAR* Id);
__declspec(dllimport) INT __stdcall GetAuthString(ANSICHAR* Buffer, INT BufferSize);
__declspec(dllimport) INT __stdcall HanReportInitGameString(const ANSICHAR* GameString, INT Flag);
__declspec(dllimport) INT __stdcall HanReportSendPosLog(const ANSICHAR* szLog);
__declspec(dllimport) INT __stdcall HanPollInitGameString(const ANSICHAR* GameString);
__declspec(dllimport) INT __stdcall HanPollProcess(const ANSICHAR* Unused);
}
#pragma comment(lib, "HanAuthForClient.lib")
#pragma comment(lib, "HanReportForClient.lib")
#pragma comment(lib, "HanPollForClient.lib")
#pragma comment(linker, "/alternatename:__imp__HanAuthInit@8=__imp_HanAuthInit")
#pragma comment(linker, "/alternatename:__imp__HanAuthInitGameString@4=__imp_HanAuthInitGameString")
#pragma comment(linker, "/alternatename:__imp__HanAuthForClientGameString@4=__imp_HanAuthForClientGameString")
#pragma comment(linker, "/alternatename:__imp__HanAuthGetServiceTypeCode@8=__imp_HanAuthGetServiceTypeCode")
#pragma comment(linker, "/alternatename:__imp__HanAuthGetId@12=__imp_HanAuthGetId")
#pragma comment(linker, "/alternatename:__imp__HanAuthRefresh@4=__imp_HanAuthRefresh")
#pragma comment(linker, "/alternatename:__imp__GetAuthString@8=__imp_GetAuthString")
#pragma comment(linker, "/alternatename:__imp__HanReportInitGameString@8=__imp_HanReportInitGameString")
#pragma comment(linker, "/alternatename:__imp__HanReportSendPosLog@4=__imp_HanReportSendPosLog")
#pragma comment(linker, "/alternatename:__imp__HanPollInitGameString@4=__imp_HanPollInitGameString")
#pragma comment(linker, "/alternatename:__imp__HanPollProcess@4=__imp_HanPollProcess")
