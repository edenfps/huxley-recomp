// HuxleySubsystem_ShopLib.cpp - the Webzen in-game shop client library the exe links in (0x1195xxxx CShopListManager / CShopList /
// CListManager / CFTPFileDownLoader, 0x11AF5xxx - 0x11AF7xxx CFileDownloader / IConnecter / HTTPConnecter / FTPConnecter / CResult).
//
// What it does (retail behaviour, reproduced):
//   * FIGSShopManager::GetScript (0x119533B0): the script files IBSCategory.txt / IBSPackage.txt / IBSProduct.txt live in the
//     versioned directory "<local>\<zone %03d>.<year %04d>.<id %03d>\" (version = UHuxleySubsystem::m_stShopVersionInfo). Unless
//     bForce, a complete local copy is parsed as it is; otherwise the three files are downloaded from
//     http://<host>/<remote path>/<version>/<file> with WinINet (InternetOpenW / InternetConnectW / HttpOpenRequestW "GET"
//     HTTP/1.0 / InternetReadFile), the whole job under a 4 s time limit (a worker thread, cancelled on timeout), each file
//     through a CFileDownloader (connection made under a 3 s limit, the status code must be 200, the Content-Length is the
//     expected size). A failed download or parse deletes the local copy.
//   * the parsers (0x11959630 / 0x11959840 / 0x11959400): one '@'-separated record per line (CStringToken: consecutive
//     delimiters yield empty fields), into the category map (0x11957E00), the package map (0x119565A0) and the product
//     multimap (0x11952640). Retail's std::map order (ascending key) is kept by std::map.
//   * CResult (0x11AF5830 ..): {code, sub code, 1024 wchar message}; "OK" = both codes zero.
// Differences, on purpose: the FileDownloader progress/complete observer (always NULL in this exe) is not modelled; the
// MSVC 2008 checked-iterator checks are dropped; the objects keep their members as real members (64-bit clean) instead of fixed
// offsets; the fields the exe leaves uninitialised (a default CShopCategory etc.) are zero.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleySubsystem_05.types.h"
#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <process.h>
#include <wininet.h>
#pragma comment(lib, "wininet.lib")

/*-----------------------------------------------------------------------------
	CResult helpers (0x11AF5830 / 0x11AF57A0 / 0x11AF5890 / 0x11AF58E0 / 0x11AF56D0 / 0x11950960)
-----------------------------------------------------------------------------*/

namespace
{
	// 0x11AF56D0: bounded wide string copy (the result is always NUL terminated).
	void HxCopyW(WCHAR* Dst, INT Cch, const WCHAR* Src)
	{
		if (!Cch)
		{
			return;
		}
		while (*Src)
		{
			*Dst++ = *Src++;
			if (!--Cch)
			{
				Dst[-1] = 0;
				return;
			}
		}
		if (!Cch)
		{
			--Dst;
		}
		*Dst = 0;
	}

	// 0x11950960: the same for ANSI text.
	void HxCopyA(ANSICHAR* Dst, INT Cch, const ANSICHAR* Src)
	{
		if (!Cch)
		{
			return;
		}
		while (*Src)
		{
			*Dst++ = *Src++;
			if (!--Cch)
			{
				Dst[-1] = 0;
				return;
			}
		}
		if (!Cch)
		{
			--Dst;
		}
		*Dst = 0;
	}

	// 0x11AF5890: set (code, sub code, formatted message).
	void HxSetResult(FShopDownloadResult* R, INT Code, INT SubCode, const WCHAR* Format, ...)
	{
		va_list Args;
		va_start(Args, Format);
		R->Code = Code;
		R->SubCode = SubCode;
		INT N = (INT)_vsnwprintf_s(R->Message, 1024, 1023, Format, Args);
		va_end(Args);
		if ((unsigned)N > 0x3FE)
		{
			R->Message[1023] = 0;
		}
	}

	// 0x11AF58E0: success with the message "Success" (the constructor's text is "Successed").
	void HxSetOk(FShopDownloadResult* R)
	{
		R->Code = 0;
		R->SubCode = 0;
		HxCopyW(R->Message, 1024, L"Success");
	}

	// 0x11AF5860: copy-assign.
	void HxAssign(FShopDownloadResult* Dst, const FShopDownloadResult* Src)
	{
		Dst->Code = Src->Code;
		Dst->SubCode = Src->SubCode;
		HxCopyW(Dst->Message, 1024, Src->Message);
	}

	std::wstring HxToWide(const std::string& S, UINT CodePage)
	{
		if (S.empty())
		{
			return std::wstring();
		}
		INT N = MultiByteToWideChar(CodePage, 0, S.c_str(), -1, NULL, 0);
		if (N <= 1)
		{
			return std::wstring();
		}
		std::wstring W((size_t)N, L'\0');
		MultiByteToWideChar(CodePage, 0, S.c_str(), -1, &W[0], N);
		W.resize((size_t)N - 1);
		return W;
	}
}

FShopDownloadResult::FShopDownloadResult()
{
	Code = 0;
	SubCode = 0;
	HxCopyW(Message, 1024, L"Successed");		// 0x11AF5830
}

// 0x11AF57A0: the result is OK when its first two words (error code, sub code) are both zero.
UBOOL ShopDownloadResult_IsOk(const FShopDownloadResult* Result)
{
	return Result->Code == 0 && Result->SubCode == 0;
}

/*-----------------------------------------------------------------------------
	Connections: IConnecter (0x11AF6860 ..) with its HTTPConnecter and FTPConnecter implementations
-----------------------------------------------------------------------------*/

namespace
{
	// CServerInfo (0x11AF65D0, 4704 bytes): host / user / password / port / protocol and the transfer settings.
	struct FHxServerInfo
	{
		WCHAR Host[2084];		// +0
		WCHAR User[128];		// +4168
		WCHAR Password[128];	// +4424
		WORD  Port;				// +4680  (default 21)
		INT   bHttp;			// +4684  (1 = HTTP, otherwise FTP)
		INT   BufferSize;		// +4688  (default 4096: read chunk)
		INT   bOverwrite;		// +4692  (default 1)
		INT   bPassive;			// +4696  (FTP passive mode)
		INT   TimeoutMs;		// +4700  (connection time limit; 0 = none)

		FHxServerInfo()
		{
			appMemzero(this, sizeof(*this));
			Port = 21;
			BufferSize = 4096;
			bOverwrite = 1;
		}

		// 0x11AF67B0: "scheme://host" loses the scheme.
		void Set(const std::wstring& InHost, WORD InPort, const std::wstring& InUser, const std::wstring& InPassword)
		{
			const WCHAR* Str = InHost.c_str();
			const WCHAR* Colon = wcschr(Str, L':');
			if (Colon && Colon[1] == L'/' && Colon[2] == L'/')
			{
				HxCopyW(Host, 2084, Colon + 3);
			}
			else
			{
				HxCopyW(Host, 2084, Str);
			}
			Port = InPort;
			HxCopyW(User, 128, InUser.c_str());
			HxCopyW(Password, 128, InPassword.c_str());
		}
	};

	// CFileInfo (0x11AF64D0, 5736 bytes): the file being transferred.
	struct FHxFileInfo
	{
		WCHAR Name[260];		// +0
		WCHAR Local[260];		// +520
		WCHAR Remote[260];		// +1040
		unsigned long long Size;	// +5728

		FHxFileInfo()
		{
			appMemzero(this, sizeof(*this));
		}

		// 0x11AF6750 (the optional fourth path is never given).
		void Set(const std::wstring& InName, const std::wstring& InLocal, const std::wstring& InRemote)
		{
			HxCopyW(Name, 260, InName.c_str());
			HxCopyW(Local, 260, InLocal.c_str());
			HxCopyW(Remote, 260, InRemote.c_str());
		}
	};

	// 0x11AF7250 / 0x11AF72A0 / 0x11AF7550 / 0x11AF7680: path helpers of the library.
	void HxStripFileName(WCHAR* Str)
	{
		if (Str && *Str)
		{
			WCHAR* P = wcsrchr(Str, L'\\');
			if (!P)
			{
				P = wcsrchr(Str, L'/');
			}
			if (P)
			{
				*P = 0;
				return;
			}
			HxCopyW(Str, 260, L".");
		}
	}

	// Literal port, including its quirk: when the first CreateDirectory fails and the parent chain was created, the directory
	// itself is not created again.
	INT HxCreateDirectories(const WCHAR* Path, INT bStripFile)
	{
		if (!Path || !*Path)
		{
			return 0;
		}
		WCHAR PathName[260];
		appMemzero(PathName, sizeof(PathName));
		HxCopyW(PathName, 260, Path);
		if (bStripFile)
		{
			HxStripFileName(PathName);
		}
		INT Result = CreateDirectoryW(PathName, NULL);
		if (!Result)
		{
			WCHAR Str[260];
			appMemzero(Str, sizeof(Str));
			HxCopyW(Str, 260, PathName);
			WCHAR* Last = wcsrchr(Str, L'\\');
			WCHAR* First = wcschr(Str, L'\\');
			if (Last && First && Last != First)
			{
				*Last = 0;
				Result = HxCreateDirectories(Str, 0);
				if (!Result)
				{
					return CreateDirectoryW(PathName, NULL);
				}
			}
			else
			{
				return 0;
			}
		}
		return Result;
	}

	// 0x11AF7680: the executable's name without its directory (the User-Agent of InternetOpen).
	void HxGetAgentName(WCHAR* Filename)
	{
		GetModuleFileNameW(NULL, Filename, 260);
		WCHAR* P = wcsrchr(Filename, L'\\');
		if (!P)
		{
			P = wcsrchr(Filename, L'/');
		}
		if (P)
		{
			HxCopyW(Filename, 260, P + 1);
		}
	}

	// IConnecter (vftable 0x121A....): slot 0 CreateSession, 1 CreateConnection, 2 OpenRemoteFile, 3 ReadRemoteFile.
	class FHxConnecter
	{
	public:
		FHxConnecter(FHxServerInfo* InServer, FHxFileInfo* InFile) : Server(InServer), File(InFile) {}
		virtual ~FHxConnecter() {}
		virtual void CreateSession(FShopDownloadResult* Out, HINTERNET* phInternet) = 0;
		virtual void CreateConnection(FShopDownloadResult* Out, HINTERNET* phInternet, HINTERNET* phConnect) = 0;
		virtual void OpenRemoteFile(FShopDownloadResult* Out, HINTERNET* phConnect, HINTERNET* phRequest, long long* pSize) = 0;
		virtual void ReadRemoteFile(FShopDownloadResult* Out, HINTERNET* phRequest, void* Buffer, DWORD* pBytesRead) = 0;

		FShopDownloadResult Result;		// +4
		FHxServerInfo* Server;			// +0x80C
		FHxFileInfo* File;				// +0x810
	};

	// HTTPConnecter (0x11AF6860: ctor, 0x11AF68B0 / 0x11AF6950 / 0x11AF6A00 / 0x11AF6BB0).
	class FHxHttpConnecter : public FHxConnecter
	{
	public:
		FHxHttpConnecter(FHxServerInfo* S, FHxFileInfo* F) : FHxConnecter(S, F) {}

		virtual void CreateSession(FShopDownloadResult* Out, HINTERNET* phInternet)
		{
			WCHAR Filename[260];
			appMemzero(Filename, sizeof(Filename));
			HxGetAgentName(Filename);
			*phInternet = InternetOpenW(Filename, 0, NULL, NULL, 0);
			if (*phInternet)
			{
				HxSetOk(&Result);
			}
			else
			{
				HxSetResult(&Result, 536870921, (INT)GetLastError(), L"[HTTPConnecter::CreateSession] Fail : InternetOpen");
			}
			*Out = Result;
		}

		virtual void CreateConnection(FShopDownloadResult* Out, HINTERNET* phInternet, HINTERNET* phConnect)
		{
			*phConnect = InternetConnectW(*phInternet, Server->Host, Server->Port, Server->User, Server->Password,
				INTERNET_SERVICE_HTTP, 0, (DWORD_PTR)this);
			if (*phConnect)
			{
				HxSetOk(&Result);
			}
			else
			{
				HxSetResult(&Result, 536870922, (INT)GetLastError(), L"[HTTPConnecter::CreateConnection] Fail : InternetConnect");
			}
			*Out = Result;
		}

		virtual void OpenRemoteFile(FShopDownloadResult* Out, HINTERNET* phConnect, HINTERNET* phRequest, long long* pSize)
		{
			DWORD BufferLength = 0;
			*phRequest = HttpOpenRequestW(*phConnect, L"GET", File->Remote, L"HTTP/1.0", NULL, NULL, INTERNET_FLAG_RELOAD, 0);
			if (!*phRequest)
			{
				HxSetResult(&Result, 536870924, (INT)GetLastError(), L"[HTTPConnecter::OpenRemoteFile] Fail : HttpOpenRequest");
				*Out = Result;
				return;
			}
			HttpSendRequestW(*phRequest, NULL, 0, NULL, 0);
			WCHAR Buffer[32];
			appMemzero(Buffer, sizeof(Buffer));
			BufferLength = 32;
			if (HttpQueryInfoW(*phRequest, HTTP_QUERY_STATUS_CODE, Buffer, &BufferLength, NULL))
			{
				if (_wtoi64(Buffer) == 200)
				{
					appMemzero(Buffer, sizeof(Buffer));
					BufferLength = 32;
					if (HttpQueryInfoW(*phRequest, HTTP_QUERY_CONTENT_LENGTH, Buffer, &BufferLength, NULL))
					{
						*pSize = _wtoi64(Buffer);
						HxSetOk(&Result);
					}
					else
					{
						HxSetResult(&Result, 536870923, (INT)GetLastError(),
							L"[HTTPConnecter::OpenRemoteFile] Fail : HttpQueryInfo - HTTP_QUERY_CONTENT_LENGTH");
					}
				}
				else
				{
					HxSetResult(&Result, 536870927, 0, L"[HTTPConnecter::OpenRemoteFile] Fail : Not HTTP_STATUS_OK");
				}
			}
			else
			{
				HxSetResult(&Result, 536870926, (INT)GetLastError(),
					L"[HTTPConnecter::OpenRemoteFile] Fail : HttpQueryInfo - HTTP_QUERY_STATUS_CODE");
			}
			*Out = Result;
		}

		virtual void ReadRemoteFile(FShopDownloadResult* Out, HINTERNET* phRequest, void* Buffer, DWORD* pBytesRead)
		{
			DWORD Available = 0;
			InternetQueryDataAvailable(*phRequest, &Available, 0, 0);		// result unused
			if (InternetReadFile(*phRequest, Buffer, (DWORD)Server->BufferSize, pBytesRead))
			{
				HxSetOk(&Result);
			}
			else
			{
				HxSetResult(&Result, 536870925, (INT)GetLastError(), L"[HTTPConnecter::ReadRemoteFile] Fail : InternetReadFile");
			}
			*Out = Result;
		}
	};

	// FTPConnecter (0x11AF6C50: ctor, 0x11AF6CA0 / 0x11AF6D40 / 0x11AF6E00 / 0x11AF6F00). Not used by the shop (bHttp = 1).
	class FHxFtpConnecter : public FHxConnecter
	{
	public:
		FHxFtpConnecter(FHxServerInfo* S, FHxFileInfo* F) : FHxConnecter(S, F) {}

		virtual void CreateSession(FShopDownloadResult* Out, HINTERNET* phInternet)
		{
			WCHAR Filename[260];
			appMemzero(Filename, sizeof(Filename));
			HxGetAgentName(Filename);
			*phInternet = InternetOpenW(Filename, 0, NULL, NULL, 0);
			if (*phInternet)
			{
				HxSetOk(&Result);
			}
			else
			{
				HxSetResult(&Result, 536870921, (INT)GetLastError(), L"[FTPConnecter::CreateSession] Fail : InternetOpen");
			}
			*Out = Result;
		}

		virtual void CreateConnection(FShopDownloadResult* Out, HINTERNET* phInternet, HINTERNET* phConnect)
		{
			DWORD Flags = Server->bPassive != 0 ? INTERNET_FLAG_PASSIVE : 0;
			*phConnect = InternetConnectW(*phInternet, Server->Host, Server->Port, Server->User, Server->Password,
				INTERNET_SERVICE_FTP, Flags, (DWORD_PTR)this);
			if (*phConnect)
			{
				HxSetOk(&Result);
			}
			else
			{
				HxSetResult(&Result, 536870922, (INT)GetLastError(), L"[FTPConnecter::CreateConnection] Fail : InternetConnect");
			}
			*Out = Result;
		}

		virtual void OpenRemoteFile(FShopDownloadResult* Out, HINTERNET* phConnect, HINTERNET* phRequest, long long* pSize)
		{
			WIN32_FIND_DATAW FindData;
			HINTERNET hFind = FtpFindFirstFileW(*phConnect, File->Remote, &FindData, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE,
				(DWORD_PTR)this);
			if (hFind)
			{
				*pSize = (long long)((((unsigned long long)FindData.nFileSizeHigh) << 32) + FindData.nFileSizeLow);
				InternetCloseHandle(hFind);
				*phRequest = FtpOpenFileW(*phConnect, File->Remote, GENERIC_READ,
					INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | FTP_TRANSFER_TYPE_BINARY, (DWORD_PTR)this);
				if (*phRequest)
				{
					HxSetOk(&Result);
				}
				else
				{
					HxSetResult(&Result, 536870924, (INT)GetLastError(), L"[FTPConnecter::OpenRemoteFile] Fail : FtpOpenFile");
				}
			}
			else
			{
				HxSetResult(&Result, 536870923, 0, L"[FTPConnecter::OpenRemoteFile] Fail : FtpFindFirstFile");
			}
			*Out = Result;
		}

		virtual void ReadRemoteFile(FShopDownloadResult* Out, HINTERNET* phRequest, void* Buffer, DWORD* pBytesRead)
		{
			if (InternetReadFile(*phRequest, Buffer, (DWORD)Server->BufferSize, pBytesRead))
			{
				HxSetOk(&Result);
			}
			else
			{
				HxSetResult(&Result, 536870925, (INT)GetLastError(), L"[FTPConnecter::ReadRemoteFile] Fail : InternetReadFile");
			}
			*Out = Result;
		}
	};

	/*-----------------------------------------------------------------------------
		CFileDownloader (0x11AF59E0 ctor, Download 0x11AF62A0): one file, step by step
	-----------------------------------------------------------------------------*/

	class FHxFileDownloader
	{
	public:
		FHxFileDownloader(FHxServerInfo* InServer, FHxFileInfo* InFile)
			: bBreak(0), Server(InServer), File(InFile), Conn(NULL), hInternet(NULL), hConnect(NULL), hRequest(NULL),
			  hFile(INVALID_HANDLE_VALUE), Size(0)
		{
		}

		~FHxFileDownloader()
		{
			Cleanup();		// 0x11AF6140
		}

		// 0x11AF5ED0
		void Cleanup()
		{
			if (hFile != INVALID_HANDLE_VALUE)
			{
				CloseHandle(hFile);
				hFile = INVALID_HANDLE_VALUE;
			}
			if (hRequest)
			{
				InternetCloseHandle(hRequest);
				hRequest = NULL;
			}
			if (hConnect)
			{
				InternetCloseHandle(hConnect);
				hConnect = NULL;
			}
			if (hInternet)
			{
				InternetCloseHandle(hInternet);
				hInternet = NULL;
			}
			if (Conn)
			{
				delete Conn;
				Conn = NULL;
			}
		}

		// 0x11AF5A40: a requested break overrides the result; true when the result is OK.
		UBOOL CheckBreak()
		{
			if (bBreak)
			{
				HxSetResult(&Result, 1, 0, L"[FileDownloader] User Break");
			}
			return ShopDownloadResult_IsOk(&Result);
		}

		// 0x11AF5B70: CreateConnection through the connecter (the body of the time-limited thread).
		void ConnectDirect()
		{
			FShopDownloadResult Tmp;
			Conn->CreateConnection(&Tmp, &hInternet, &hConnect);
			HxAssign(&Result, &Tmp);
		}

		static unsigned __stdcall ConnectThread(void* Arg)
		{
			((FHxFileDownloader*)Arg)->ConnectDirect();		// 0x11AF5F60
			return 0;
		}

		// 0x11AF6190: the connection under the server's time limit.
		void CreateConnection(FShopDownloadResult* Out)
		{
			DWORD Timeout = (DWORD)Server->TimeoutMs;
			if (!Timeout)
			{
				ConnectDirect();
				*Out = Result;
				return;
			}
			unsigned ThrdAddr = 0;
			uintptr_t Thread = _beginthreadex(NULL, 0, ConnectThread, this, 0, &ThrdAddr);
			if (Thread == 0 || Thread == (uintptr_t)-1)
			{
				HxSetResult(&Result, 536870915, (INT)GetLastError(), L"[FileDownloader::CreateConnection] Fail : _beginthreadex");
				*Out = Result;
				return;
			}
			HANDLE hThread = (HANDLE)Thread;
			if (WaitForSingleObject(hThread, Timeout) == WAIT_TIMEOUT)
			{
				InternetCloseHandle(hInternet);
				hInternet = NULL;
				WaitForSingleObject(hThread, INFINITE);
				CloseHandle(hThread);
				HxSetResult(&Result, 536870916, 0, L"[FileDownloader::CreateConnection] Fail : WAIT_TIMEOUT");
				*Out = Result;
			}
			else
			{
				CloseHandle(hThread);
				*Out = Result;
			}
		}

		// 0x11AF5C10: create the local file (and its directory).
		void CreateLocalFile(FShopDownloadResult* Out)
		{
			if (GetFileAttributesW(File->Local) == INVALID_FILE_ATTRIBUTES || Server->bOverwrite)
			{
				HxCreateDirectories(File->Local, 1);
				hFile = CreateFileW(File->Local, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
				if (hFile == INVALID_HANDLE_VALUE)
				{
					HxSetResult(&Result, 536870918, (INT)GetLastError(), L"[FileDownloader::CreateLocalFile] Fail : CreateFile - %s",
						File->Local);
				}
				else
				{
					HxSetOk(&Result);
				}
			}
			else
			{
				HxSetResult(&Result, 536870917, 0, L"[FileDownloader::CreateLocalFile] Fail : Local File Exists - %s", File->Local);
			}
			*Out = Result;
		}

		// 0x11AF5D20
		void WriteLocalFile(FShopDownloadResult* Out, const void* Buffer, DWORD Count)
		{
			DWORD Written = 0;
			if (WriteFile(hFile, Buffer, Count, &Written, NULL) && Count == Written)
			{
				HxSetOk(&Result);
			}
			else
			{
				HxSetResult(&Result, 536870920, (INT)GetLastError(), L"[FileDownloader::WriteLocalFile] Fail : WriteFile - %s",
					File->Local);
			}
			*Out = Result;
		}

		// 0x11AF5F90: read the remote file in BufferSize chunks into the local file.
		void TransferRemoteFile(FShopDownloadResult* Out)
		{
			unsigned long long Total = 0;
			std::vector<BYTE> Buffer((size_t)(Server->BufferSize > 0 ? Server->BufferSize : 1));
			// (the exe also tells its NULL observer that the transfer starts, grows and ends)
			for (;;)
			{
				DWORD BytesRead = 0;
				FShopDownloadResult Tmp;
				Conn->ReadRemoteFile(&Tmp, &hRequest, &Buffer[0], &BytesRead);
				HxAssign(&Result, &Tmp);
				if (!CheckBreak())
				{
					break;
				}
				UBOOL bEnd = (BytesRead == 0);
				if (BytesRead)
				{
					FShopDownloadResult Tmp2;
					WriteLocalFile(&Tmp2, &Buffer[0], BytesRead);
					HxAssign(&Result, &Tmp2);
					if (!CheckBreak())
					{
						break;
					}
					Total += BytesRead;
					bEnd = (BytesRead == 0);
				}
				if (bEnd || bBreak)
				{
					if (CheckBreak())
					{
						if (Total >= Size)
						{
							HxSetOk(&Result);
						}
						else
						{
							HxSetResult(&Result, 536870919, 0, L"[FileDownloader::TransferRemoteFile] Fail : Different Down File Size");
						}
					}
					break;
				}
			}
			*Out = Result;
		}

		// 0x11AF62A0: session, connection, remote file, local file, transfer; the first failure ends it.
		void Download(FShopDownloadResult* Out)
		{
			// 0x11AF643E: the whole body runs in a catch(...) that records the failure (observer notification omitted, always NULL)
			try
			{
				DownloadBody(Out);
			}
			catch (...)
			{
				HxSetResult(&Result, 536870913, (INT)GetLastError(), L"[FileDownloader::DownloadFile] Fail : Exception");
				*Out = Result;
			}
		}

		void DownloadBody(FShopDownloadResult* Out)
		{
			bBreak = 0;
			Size = 0;
			Cleanup();
			// 0x11AF5AB0: HTTP when the server info says 1, FTP otherwise.
			Conn = (Server->bHttp == 1) ? (FHxConnecter*)new FHxHttpConnecter(Server, File) : (FHxConnecter*)new FHxFtpConnecter(Server, File);
			FShopDownloadResult Tmp;

			Conn->CreateSession(&Tmp, &hInternet);
			HxAssign(&Result, &Tmp);
			if (!CheckBreak())
			{
				*Out = Result;
				return;
			}

			CreateConnection(&Tmp);
			HxAssign(&Result, &Tmp);
			if (!CheckBreak())
			{
				*Out = Result;
				return;
			}

			long long RemoteSize = 0;
			Conn->OpenRemoteFile(&Tmp, &hConnect, &hRequest, &RemoteSize);
			Size = (unsigned long long)RemoteSize;
			HxAssign(&Result, &Tmp);
			if (!CheckBreak())
			{
				*Out = Result;
				return;
			}

			CreateLocalFile(&Tmp);
			HxAssign(&Result, &Tmp);
			if (!CheckBreak())
			{
				*Out = Result;
				return;
			}

			File->Size = Size;		// 0x11AF65B0
			TransferRemoteFile(Out);
		}

		INT bBreak;						// +0
		FShopDownloadResult Result;		// +4
		FHxServerInfo* Server;			// +2064
		FHxFileInfo* File;				// +2068
		FHxConnecter* Conn;				// +2072
		HINTERNET hInternet;			// +2076
		HINTERNET hConnect;				// +2080
		HINTERNET hRequest;				// +2084
		HANDLE hFile;					// +2088
		unsigned long long Size;		// +2092
	};

	/*-----------------------------------------------------------------------------
		CFTPFileDownLoader (0x11958720, vftable 0x121A3348): the list of files, one CFileDownloader after the other
	-----------------------------------------------------------------------------*/

	class FHxListDownloader
	{
	public:
		FHxListDownloader() : bCancel(0), Current(NULL) {}

		// 0x11958760: ask the running file download to stop.
		void Cancel()
		{
			bCancel = 1;
			if (Current)
			{
				Current->bBreak = 1;
			}
		}

		// 0x11958870 (by-value arguments of the exe passed by reference here). Version = zone | year << 16, YearID.
		void Download(FShopDownloadResult* Out, INT bHttp, const std::string& Host, WORD Port, const std::string& User,
			const std::string& Password, std::string Remote, std::string Local, UBOOL bPassive, DWORD Version, WORD YearID,
			const std::vector<std::string>& Files)
		{
			FShopDownloadResult R;
			FHxServerInfo Server;
			FHxFileInfo File;
			Server.bPassive = bPassive;
			Server.bOverwrite = 1;
			Server.bHttp = bHttp;
			Server.TimeoutMs = 3000;
			UINT CodePage = GetACP();
			Server.Set(HxToWide(Host, CodePage), Port, HxToWide(User, CodePage), HxToWide(Password, CodePage));

			CHAR Buffer[260];
			appMemzero(Buffer, sizeof(Buffer));
			sprintf_s(Buffer, 260, "%03d.%04d.%03d", (INT)(WORD)(Version & 0xFFFF), (INT)(WORD)(Version >> 16), (INT)YearID);
			Remote += Buffer;
			Remote += "/";
			Local += Buffer;
			Local += "\\";

			for (size_t i = 0; i < Files.size(); i++)
			{
				const std::string& Name = Files[i];
				File.Set(HxToWide(Name, CodePage), HxToWide(Local + Name, CodePage), HxToWide(Remote + Name, CodePage));
				FHxFileDownloader* Downloader = new FHxFileDownloader(&Server, &File);
				Current = Downloader;
				FShopDownloadResult One;
				Downloader->Download(&One);
				HxAssign(&R, &One);
				delete Downloader;			// 0x11AF6140 + free
				Current = NULL;
				if (bCancel)
				{
					HxSetResult(&R, 1, 0, L"");
					*Out = R;
					return;
				}
				if (!ShopDownloadResult_IsOk(&R))
				{
					*Out = R;
					return;
				}
			}
			*Out = R;
		}

		INT bCancel;						// +4
		FHxFileDownloader* Current;			// +8
	};
}

/*-----------------------------------------------------------------------------
	The manager's state (CListManager 0x11952FB0 members) and its download / file operations
-----------------------------------------------------------------------------*/

struct FHxShopImpl
{
	INT bHttp;								// +4
	std::string Host;						// +8
	WORD Port;								// +36
	std::string User;						// +40
	std::string Password;					// +68
	std::string Remote;						// +96
	INT bPassive;							// +124
	std::string Local;						// +128
	INT TimeoutMs;							// +156
	DWORD Version;							// +160 (zone | year << 16)
	WORD YearID;							// +164
	std::vector<std::string> Files;			// +168
	FShopDownloadResult Result;				// +184
	FHxListDownloader* Downloader;			// +2240

	FHxShopImpl() : bHttp(0), Port(0), bPassive(0), TimeoutMs(0), Version(0), YearID(0), Downloader(NULL) {}
	~FHxShopImpl()
	{
		delete Downloader;
	}

	// 0x11952A40: "<local dir><zone>.<year>.<id>\"
	std::string VersionDir() const
	{
		CHAR Buffer[260];
		appMemzero(Buffer, sizeof(Buffer));
		sprintf_s(Buffer, 260, "%03d.%04d.%03d", (INT)(WORD)(Version & 0xFFFF), (INT)(WORD)(Version >> 16), (INT)YearID);
		std::string Dir = Local;
		Dir += Buffer;
		Dir += "\\";
		return Dir;
	}

	// 0x11952C50: all script files are in the versioned directory.
	UBOOL FilesExist() const
	{
		std::string Dir = VersionDir();
		for (size_t i = 0; i < Files.size(); i++)
		{
			if (GetFileAttributesA((Dir + Files[i]).c_str()) == INVALID_FILE_ATTRIBUTES)
			{
				return FALSE;
			}
		}
		return TRUE;
	}

	// 0x11952DA0: delete them.
	void DeleteFiles() const
	{
		std::string Dir = VersionDir();
		for (size_t i = 0; i < Files.size(); i++)
		{
			DeleteFileA((Dir + Files[i]).c_str());
		}
	}

	// 0x119530B0: a fresh list downloader runs the whole download; the result is also kept in the manager (+184).
	void DoDownload()
	{
		delete Downloader;
		Downloader = new FHxListDownloader();
		std::vector<std::string> FilesCopy = Files;			// 0x11952EE0
		FShopDownloadResult R;
		Downloader->Download(&R, bHttp, Host, Port, User, Password, Remote, Local, (UBOOL)(bPassive == 1), Version, YearID, FilesCopy);
		HxAssign(&Result, &R);
	}

	static unsigned __stdcall DownloadThread(void* Arg)
	{
		((FHxShopImpl*)Arg)->DoDownload();		// 0x11953280
		return 0;
	}

	// 0x119532B0: the download under the manager's time limit (TimeoutMs); a timeout cancels the list downloader.
	void DownloadWithTimeout(FShopDownloadResult* Out)
	{
		if (!TimeoutMs)
		{
			DoDownload();
			*Out = Result;
			return;
		}
		unsigned ThrdAddr = 0;
		uintptr_t Thread = _beginthreadex(NULL, 0, DownloadThread, this, 0, &ThrdAddr);
		if (Thread == 0 || Thread == (uintptr_t)-1)
		{
			HxSetResult(Out, 1, (INT)GetLastError(), L"Fail : _beginthreadex");
			return;
		}
		HANDLE hThread = (HANDLE)Thread;
		if (WaitForSingleObject(hThread, (DWORD)TimeoutMs) == WAIT_TIMEOUT)
		{
			if (Downloader)
			{
				Downloader->Cancel();			// 0x11958760
			}
			WaitForSingleObject(hThread, INFINITE);
			delete Downloader;
			Downloader = NULL;
			CloseHandle(hThread);
			HxSetResult(Out, 1, 0, L"Fail : Over Max Time");
			return;
		}
		CloseHandle(hThread);
		*Out = Result;
	}
};

/*-----------------------------------------------------------------------------
	String tokens (CStringToken 0x11958650 / 0x11958540 / 0x11958460 / 0x11958300)
-----------------------------------------------------------------------------*/

namespace
{
	class FHxTokens
	{
	public:
		// 0x11958540: tokens between runs of delimiters; 0x11958460 adds an empty token for every further delimiter that
		// follows a token directly ("a@@b" gives a, "", b).
		FHxTokens(const std::string& Text, const char* InDelims) : Str(Text), Delims(InDelims), Next(0)
		{
			size_t FirstNotOf = Str.find_first_not_of(Delims, 0);
			for (;;)
			{
				size_t FirstOf = Str.find_first_of(Delims, FirstNotOf);
				if (FirstOf == std::string::npos && FirstNotOf == std::string::npos)
				{
					break;
				}
				Tokens.push_back(Str.substr(FirstNotOf, FirstOf - FirstNotOf));
				AddEmptyTokens(FirstOf);
				FirstNotOf = Str.find_first_not_of(Delims, FirstOf);
			}
		}

		// 0x11958300: the next token, "" when there is none.
		std::string NextToken()
		{
			if (Next >= Tokens.size())
			{
				return std::string();
			}
			return Tokens[Next++];
		}

		INT NextInt()
		{
			return atoi(NextToken().c_str());
		}

	private:
		void AddEmptyTokens(size_t Pos)
		{
			for (;;)
			{
				size_t From = Pos + 1;
				if (From > Str.size() || Str.substr(From, Delims.size()) != Delims)
				{
					return;
				}
				Tokens.push_back(std::string());
				Pos = Pos + 1;
			}
		}

		std::string Str;
		std::string Delims;
		std::vector<std::string> Tokens;
		size_t Next;
	};

	// 0x11959AA0: "YYYYMMDDhhmmss" (as many digits as there are) into a tm, then mktime.
	void HxParseDate(struct tm* Tm, const std::string& S)
	{
		if (S.size() >= 4)
		{
			Tm->tm_year = atoi(S.substr(0, 4).c_str()) - 1900;
		}
		if (S.size() >= 6)
		{
			Tm->tm_mon = atoi(S.substr(4, 2).c_str()) - 1;
		}
		if (S.size() >= 8)
		{
			Tm->tm_mday = atoi(S.substr(6, 2).c_str());
		}
		if (S.size() >= 10)
		{
			Tm->tm_hour = atoi(S.substr(8, 2).c_str());
		}
		if (S.size() >= 12)
		{
			Tm->tm_min = atoi(S.substr(10, 2).c_str());
		}
		if (S.size() >= 14)
		{
			Tm->tm_sec = atoi(S.substr(12, 2).c_str());
		}
		_mktime64(Tm);
	}

	// 0x11954510 / 0x11954630: "a|b|c" seq lists (an empty token ends the list).
	void HxParseSeqList(std::vector<INT>& Out, const std::string& S)
	{
		FHxTokens Tokens(S, "|");
		for (;;)
		{
			std::string Token = Tokens.NextToken();
			if (Token.empty())
			{
				break;
			}
			Out.push_back(atoi(Token.c_str()));
		}
	}

	// 0x11953A10: seq@name@event@open@parent@order@root
	UBOOL HxParseCategoryLine(CShopCategory* C, const std::string& Line)
	{
		FHxTokens T(Line, "@");
		C->ProductDisplaySeq = T.NextInt();
		HxCopyA(C->Name, 128, T.NextToken().c_str());
		C->EventFlag = T.NextInt();
		C->OpenFlag = T.NextInt();
		C->ParentProductDisplaySeq = T.NextInt();
		C->DisplayOrder = T.NextInt();
		C->bRoot = T.NextInt();
		return TRUE;
	}

	// 0x11954750
	UBOOL HxParsePackageLine(CShopPackage* P, const std::string& Line)
	{
		FHxTokens T(Line, "@");
		P->CategorySeq = T.NextInt();
		P->ViewOrder = T.NextInt();
		P->PackageProductSeq = T.NextInt();
		HxCopyA(P->PackageProductName, 512, T.NextToken().c_str());
		P->PackageProductType = T.NextInt();
		P->Price = T.NextInt();
		HxCopyA(P->Description, 2048, T.NextToken().c_str());
		HxCopyA(P->Caution, 1024, T.NextToken().c_str());
		P->SalesFlag = T.NextInt();
		P->GiftFlag = T.NextInt();
		HxParseDate(&P->SalesStart, T.NextToken());
		HxParseDate(&P->SalesEnd, T.NextToken());
		P->CapsuleFlag = T.NextInt();
		P->CapsuleCount = T.NextInt();
		HxCopyA(P->ProductCashName, 256, T.NextToken().c_str());
		HxCopyA(P->PricUnitName, 64, T.NextToken().c_str());
		P->DeleteFlag = T.NextInt();
		P->EventFlag = T.NextInt();
		P->ProductAmount = T.NextInt();
		HxParseSeqList(P->ProductSeqs, T.NextToken());			// 0x11954510 (vector +4064)
		HxCopyA(P->InGamePackageID, 20, T.NextToken().c_str());
		P->ProductCashSeq = T.NextInt();
		P->PriceCount = T.NextInt();
		HxParseSeqList(P->PriceSeqs, T.NextToken());			// 0x11954630 (vector +4088)
		P->DeductMileageFlag = (BYTE)(T.NextInt() != 0);
		return TRUE;
	}

	// 0x11950A20
	UBOOL HxParseProductLine(CShopProduct* P, const std::string& Line)
	{
		FHxTokens T(Line, "@");
		P->ProductSeq = T.NextInt();
		HxCopyA(P->Name, 128, T.NextToken().c_str());
		HxCopyA(P->Text1, 128, T.NextToken().c_str());
		HxCopyA(P->Text2, 512, T.NextToken().c_str());
		HxCopyA(P->Text3, 64, T.NextToken().c_str());
		for (INT i = 0; i < 8; i++)
		{
			P->Num[i] = T.NextInt();
		}
		HxCopyA(P->Value, 20, T.NextToken().c_str());
		for (INT i = 0; i < 3; i++)
		{
			P->Num2[i] = T.NextInt();
		}
		return TRUE;
	}
}

/*-----------------------------------------------------------------------------
	Script model: CShopCategory / CShopPackage / CShopProduct and the tables
-----------------------------------------------------------------------------*/

CShopCategory::CShopCategory()
	: ProductDisplaySeq(0), EventFlag(0), OpenFlag(0), ParentProductDisplaySeq(0), DisplayOrder(0), bRoot(0), CategoryIter(0), PackageIter(0)
{
	appMemzero(Name, sizeof(Name));
}

CShopCategory::~CShopCategory()
{
}

void CShopCategory::BeginCategoryList()
{
	CategoryIter = 0;
}

UBOOL CShopCategory::NextCategory(INT* pOutSeq)
{
	if (CategoryIter >= CategoryIds.size())
	{
		return FALSE;
	}
	*pOutSeq = CategoryIds[CategoryIter++];
	return TRUE;
}

void CShopCategory::BeginPackageList()
{
	PackageIter = 0;
}

UBOOL CShopCategory::NextPackage(INT* pOutSeq)
{
	if (PackageIter >= PackageIds.size())
	{
		return FALSE;
	}
	*pOutSeq = PackageIds[PackageIter++];
	return TRUE;
}

void CShopCategory::AddCategory(INT Seq)
{
	CategoryIds.push_back(Seq);
}

void CShopCategory::AddPackage(INT Seq)
{
	PackageIds.push_back(Seq);
}

CShopPackage::CShopPackage()
{
	CategorySeq = 0;
	ViewOrder = 0;
	PackageProductSeq = 0;
	appMemzero(PackageProductName, sizeof(PackageProductName));
	PackageProductType = 0;
	Price = 0;
	appMemzero(Description, sizeof(Description));
	appMemzero(Caution, sizeof(Caution));
	SalesFlag = 0;
	GiftFlag = 0;
	appMemzero(&SalesStart, sizeof(SalesStart));
	appMemzero(&SalesEnd, sizeof(SalesEnd));
	CapsuleFlag = 0;
	CapsuleCount = 0;
	appMemzero(ProductCashName, sizeof(ProductCashName));
	appMemzero(PricUnitName, sizeof(PricUnitName));
	DeleteFlag = 0;
	EventFlag = 0;
	ProductAmount = 0;
	appMemzero(InGamePackageID, sizeof(InGamePackageID));
	ProductCashSeq = 0;
	PriceCount = 0;
	DeductMileageFlag = 0;
	LeftCount = -1;				// 0x11954410
	ProductSeqIter = 0;
	PriceSeqIter = 0;
}

CShopPackage::~CShopPackage()
{
}

void CShopPackage::BeginProductSeqList()
{
	ProductSeqIter = 0;
}

UBOOL CShopPackage::NextProductSeq(INT* pOut)
{
	if (ProductSeqIter >= ProductSeqs.size())
	{
		return FALSE;
	}
	*pOut = ProductSeqs[ProductSeqIter++];
	return TRUE;
}

void CShopPackage::BeginPriceSeqList()
{
	PriceSeqIter = 0;
}

UBOOL CShopPackage::NextPriceSeq(INT* pOut)
{
	if (PriceSeqIter >= PriceSeqs.size())
	{
		return FALSE;
	}
	*pOut = PriceSeqs[PriceSeqIter++];
	return TRUE;
}

CShopProduct::CShopProduct()
{
	ProductSeq = 0;
	appMemzero(Name, sizeof(Name));
	appMemzero(Text1, sizeof(Text1));
	appMemzero(Text2, sizeof(Text2));
	appMemzero(Text3, sizeof(Text3));
	appMemzero(Num, sizeof(Num));
	appMemzero(Value, sizeof(Value));
	appMemzero(Num2, sizeof(Num2));
}

CShopProduct::~CShopProduct()
{
}

CShopCategoryTable::CShopCategoryTable()
{
	Iter = Map.end();
}

void CShopCategoryTable::Clear()
{
	Map.clear();
	Order.clear();
	Iter = Map.end();
}

// Vtable slot 0 (0x11958140): map insert; when it inserted, the id joins the order vector and, for a non-root category whose
// parent is already in the map, the parent's child-category list.
void CShopCategoryTable::Insert(const CShopCategory& Category)
{
	std::pair<std::map<INT, CShopCategory>::iterator, bool> Inserted = Map.insert(std::make_pair(Category.ProductDisplaySeq, Category));
	if (!Inserted.second)
	{
		return;
	}
	Order.push_back(Category.ProductDisplaySeq);
	if (Category.bRoot != 1)
	{
		std::map<INT, CShopCategory>::iterator Parent = Map.find(Category.ParentProductDisplaySeq);
		if (Parent != Map.end())
		{
			Parent->second.AddCategory(Category.ProductDisplaySeq);
		}
	}
}

// 0x11957560: add a package seq to a category's package list.
UBOOL CShopCategoryTable::AddPackage(INT CategorySeq, INT PackageSeq)
{
	std::map<INT, CShopCategory>::iterator It = Map.find(CategorySeq);
	if (It == Map.end())
	{
		return FALSE;
	}
	It->second.AddPackage(PackageSeq);
	return TRUE;
}

void CShopCategoryTable::BeginCategories()
{
	Iter = Map.begin();
}

UBOOL CShopCategoryTable::NextCategory(CShopCategory* pOut)
{
	if (Iter == Map.end())
	{
		return FALSE;
	}
	*pOut = Iter->second;
	++Iter;
	return TRUE;
}

UBOOL CShopCategoryTable::FindCategory(INT Seq, CShopCategory* pOut)
{
	std::map<INT, CShopCategory>::iterator It = Map.find(Seq);
	if (It == Map.end())
	{
		return FALSE;
	}
	*pOut = It->second;
	return TRUE;
}

void CShopPackageTable::Clear()
{
	Map.clear();
}

void CShopPackageTable::Insert(const CShopPackage& Package)
{
	Map.insert(std::make_pair(Package.PackageProductSeq, Package));
}

UBOOL CShopPackageTable::FindPackage(INT Seq, CShopPackage* pOut)
{
	std::map<INT, CShopPackage>::iterator It = Map.find(Seq);
	if (It == Map.end())
	{
		return FALSE;
	}
	*pOut = It->second;
	return TRUE;
}

CShopProductTable::CShopProductTable()
{
	Cur = Map.end();
	End = Map.end();
}

void CShopProductTable::Clear()
{
	Map.clear();
	Cur = Map.end();
	End = Map.end();
}

void CShopProductTable::Insert(const CShopProduct& Product)
{
	Map.insert(std::make_pair(Product.ProductSeq, Product));
}

void CShopProductTable::BeginProducts(INT ProductSeq)
{
	std::pair<std::multimap<INT, CShopProduct>::iterator, std::multimap<INT, CShopProduct>::iterator> Range = Map.equal_range(ProductSeq);
	Cur = Range.first;
	End = Range.second;
}

UBOOL CShopProductTable::NextProduct(CShopProduct* pOut)
{
	if (Cur == End)
	{
		return FALSE;
	}
	*pOut = Cur->second;
	++Cur;
	return TRUE;
}

// 0x119591B0
CShopScript::CShopScript()
{
	Categories = new CShopCategoryTable();
	Packages = new CShopPackageTable();
	Products = new CShopProductTable();
}

// 0x119593A0
CShopScript::~CShopScript()
{
	delete Categories;
	delete Packages;
	delete Products;
}

/*-----------------------------------------------------------------------------
	The script files (CShopList::Load* 0x11959630 / 0x11959840 / 0x11959400)
-----------------------------------------------------------------------------*/

namespace
{
	enum EHxScriptFile { HX_FILE_CATEGORY, HX_FILE_PACKAGE, HX_FILE_PRODUCT };

	void HxLoadScriptFile(CShopScript* Script, EHxScriptFile Which, const std::string& Path, FShopDownloadResult* Out)
	{
		FShopDownloadResult R;
		std::ifstream File(Path.c_str());
		if (!File.is_open())
		{
			HxSetResult(&R, 1, (INT)GetLastError(),
				Which == HX_FILE_CATEGORY ? L"Category file open fail" : (Which == HX_FILE_PACKAGE ? L"package file open fail" : L"Product file open fail"));
			*Out = R;
			return;
		}
		if (Which == HX_FILE_CATEGORY)
		{
			Script->Categories->Clear();
		}
		else if (Which == HX_FILE_PACKAGE)
		{
			Script->Packages->Clear();
		}
		else
		{
			Script->Products->Clear();
		}
		std::string Line;
		while (std::getline(File, Line))
		{
			if (Which == HX_FILE_CATEGORY)
			{
				CShopCategory Category;
				if (HxParseCategoryLine(&Category, Line))
				{
					Script->Categories->Insert(Category);
				}
			}
			else if (Which == HX_FILE_PACKAGE)
			{
				CShopPackage Package;
				if (HxParsePackageLine(&Package, Line))
				{
					Script->Packages->Insert(Package);
					Script->Categories->AddPackage(Package.CategorySeq, Package.PackageProductSeq);		// 0x11957560
				}
			}
			else
			{
				CShopProduct Product;
				if (HxParseProductLine(&Product, Line))
				{
					Script->Products->Insert(Product);
				}
			}
		}
		*Out = R;
	}

	// 0x11953580: CShopListManager vtable slot 1 - parse the three files of the versioned directory, stopping at the first failure.
	void HxParseFiles(FIGSShopManager* Manager, FShopDownloadResult* Out)
	{
		FShopDownloadResult R;
		CShopScript* Script = (CShopScript*)Manager->pShopScript;
		std::string Dir = Manager->Impl->VersionDir();
		HxLoadScriptFile(Script, HX_FILE_CATEGORY, Dir + "IBSCategory.txt", &R);
		if (ShopDownloadResult_IsOk(&R))
		{
			HxLoadScriptFile(Script, HX_FILE_PACKAGE, Dir + "IBSPackage.txt", &R);
			if (ShopDownloadResult_IsOk(&R))
			{
				HxLoadScriptFile(Script, HX_FILE_PRODUCT, Dir + "IBSProduct.txt", &R);
			}
		}
		*Out = R;
	}
}

/*-----------------------------------------------------------------------------
	FIGSShopManager (the exe's CShopListManager)
-----------------------------------------------------------------------------*/

// 0x11953800: base constructor (0x11952FB0), the script object (0x119591B0) and the three script file names queued for download.
FIGSShopManager::FIGSShopManager()
{
	Impl = new FHxShopImpl();
	pShopScript = new CShopScript();
	Impl->Files.push_back("IBSCategory.txt");
	Impl->Files.push_back("IBSPackage.txt");
	Impl->Files.push_back("IBSProduct.txt");
}

// Scalar deleting destructor (slot 0, 0x119537E0): the script object (through its own virtual destructor), then the base
// (0x11953020: downloader, strings, file list).
FIGSShopManager::~FIGSShopManager()
{
	delete (CShopScript*)pShopScript;
	pShopScript = NULL;
	delete Impl;
	Impl = NULL;
}

// 0x119529E0 -> 0x11952810: stores the connection settings in the manager (port 80 for HTTP / 21 for FTP, version triple, time
// limit), creates the local directory when missing and appends the path separators. QUIRK (kept): the exe's test for an
// existing trailing separator reads substr(size(), 1), which is always empty, so a backslash is appended to the local path and a
// slash to the remote path every time.
void FIGSShopManager::Init(INT bHttp, const ANSICHAR* Host, const ANSICHAR* User, const ANSICHAR* Password,
	const ANSICHAR* RemotePath, const ANSICHAR* LocalFile, FIGSShopVersion Version, INT TimeoutMs)
{
	FHxShopImpl* I = Impl;
	I->TimeoutMs = TimeoutMs;
	I->bHttp = bHttp;
	I->Port = bHttp ? 80 : 21;
	I->Local = LocalFile;
	I->Password = Password;
	I->Remote = RemotePath;
	I->Host = Host;
	I->User = User;
	I->bPassive = 0;
	I->Version = (DWORD)Version.nZone | ((DWORD)Version.nYear << 16);
	I->YearID = Version.nYearID;
	if (GetFileAttributesA(LocalFile) == INVALID_FILE_ATTRIBUTES)
	{
		CreateDirectoryA(LocalFile, NULL);
	}
	I->Local += "\\";
	I->Remote += "/";
}

// 0x119533B0: download (when bForce or the local copy is incomplete) and parse the three IBS script files.
void IGSShopManager_GetScript(FIGSShopManager* Manager, FShopDownloadResult* Out, BYTE bForce)
{
	FHxShopImpl* I = Manager->Impl;
	FShopDownloadResult R;
	FShopDownloadResult Step;

	UBOOL bParse = FALSE;
	if (!bForce && I->FilesExist())
	{
		bParse = TRUE;
	}
	else
	{
		I->DownloadWithTimeout(&Step);
		HxAssign(&R, &Step);
		if (!ShopDownloadResult_IsOk(&R))
		{
			I->DeleteFiles();
		}
		else if (I->FilesExist())
		{
			bParse = TRUE;
		}
		else
		{
			I->DeleteFiles();
			HxSetResult(&R, 1, 0, L"File Size Zero");
		}
	}
	if (bParse)
	{
		HxParseFiles(Manager, &Step);
		HxAssign(&R, &Step);
		if (!ShopDownloadResult_IsOk(&R))
		{
			I->DeleteFiles();
		}
	}
	*Out = R;
}

// 0x111C3620's inline lookup: BeginProducts(nProductSeq) (0x11951FA0), a default CShopProduct (0x119509C0), NextProduct (0x11952220),
// and the item index text of the product found. With no product, OutString stays as the caller initialised it.
void IGSShopManager_FindItemString(FIGSShopManager* Manager, INT nProductSeq, ANSICHAR* OutString)
{
	CShopScript* Script = (CShopScript*)Manager->pShopScript;
	CShopProduct Product;
	Script->Products->BeginProducts(nProductSeq);
	if (Script->Products->NextProduct(&Product))
	{
		strncpy(OutString, Product.Value, 31);
	}
}
