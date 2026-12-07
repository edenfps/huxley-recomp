/*=============================================================================
CompatibilityEvaluator.cpp:
Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.

PORT3240: reduced to retail's GetCompatibilityLevelWindows (0x1195AAD0). The Gears SetCompatibilityLevelWindows (applying a level
to GSystemSettings and the ini files) and the PCCompat/VINCE survey upload do not exist in the Huxley exe and were removed; this
file was also missing from WinDrv.vcproj (it is added to the Compatibility filter now).
=============================================================================*/

#include "WinDrv.h"
#include "HardwareID.h"
#include "VideoDevice.h"

#pragma warning(disable : 4191)

extern TCHAR GCompatIni[1024];		// HuxleyMMOCompat.ini ([AppCompat*] tables), retail 0x123A4418

/**
 * PORT3240 (retail sub_1195AA30 + sub_1195A700 @ 0x1195AA30): the one-time CPU benchmark whose time in milliseconds is stored as
 * [AppCompat] MeasuredCPUScore. Retail spins the clock for 4 x 50 ms to wake the CPU up, then times an NVTT texture compression
 * of 256x256 random float4 texels (sub_117B3370, third party code that is not part of this engine tree). The random texel fill
 * (LCG 196314165 / 907633515, mantissa-only floats) is ported exactly; the compression is replaced by a DXT1-style endpoint search
 * of comparable cost. NOT 1:1: the number differs from retail's, but the CPUScoreN thresholds in Compat.ini are only a bucketing.
 * Only runs when MeasuredCPUScore is not stored yet in the Engine ini.
 */
static FLOAT MeasureCPUScore()
{
	// 0x1195AA30: warm up, 4 x 50 ms
	for (INT Warm = 0; Warm < 4; Warm++)
	{
		const DOUBLE WarmStart = appSeconds();
		while (appSeconds() - WarmStart < 0.05)
		{
		}
		appSleep(0);
	}

	// 0x1195A700
	const DOUBLE Start = appSeconds();
	const INT NumTexels = 256 * 256;
	TArray<FLOAT> Texels;
	Texels.Add(NumTexels * 4);
	INT Seed = 256;
	for (INT TexelIndex = 0; TexelIndex < NumTexels; TexelIndex++)
	{
		for (INT Channel = 0; Channel < 4; Channel++)
		{
			Seed = 196314165 * Seed + 907633515;
			const DWORD Bits = (Seed & 0x7FFFFF) | 0x3F800000;
			const FLOAT Value = *(const FLOAT*)&Bits;
			Texels(TexelIndex * 4 + Channel) = Value - (FLOAT)(INT)Value;
		}
	}
	// stand-in for the DXT compression: per 4x4 block find the extreme texels along the luminance and quantise to 4 palette entries
	FLOAT Sink = 0.f;
	for (INT BlockY = 0; BlockY < 256; BlockY += 4)
	{
		for (INT BlockX = 0; BlockX < 256; BlockX += 4)
		{
			FLOAT MinLum = 1e9f, MaxLum = -1e9f;
			for (INT Y = 0; Y < 4; Y++)
			{
				for (INT X = 0; X < 4; X++)
				{
					const FLOAT* T = &Texels(((BlockY + Y) * 256 + BlockX + X) * 4);
					const FLOAT Lum = T[0] * 0.3f + T[1] * 0.59f + T[2] * 0.11f;
					MinLum = Min(MinLum, Lum);
					MaxLum = Max(MaxLum, Lum);
				}
			}
			const FLOAT Range = Max(MaxLum - MinLum, 0.0001f);
			for (INT Pass = 0; Pass < 8; Pass++)
			{
				for (INT Y = 0; Y < 4; Y++)
				{
					for (INT X = 0; X < 4; X++)
					{
						const FLOAT* T = &Texels(((BlockY + Y) * 256 + BlockX + X) * 4);
						const FLOAT Lum = T[0] * 0.3f + T[1] * 0.59f + T[2] * 0.11f;
						const FLOAT Index = appFloor((Lum - MinLum) / Range * 3.f + 0.5f);
						const FLOAT Error = Lum - (MinLum + Index * Range / 3.f);
						Sink += Error * Error;
					}
				}
			}
		}
	}
	if (Sink < 0.f)
	{
		debugf(TEXT("%f"), Sink);	// keeps the loop alive
	}
	return (FLOAT)((appSeconds() - Start) * 1000.0);
}

/** std::upper_bound over Num entries, ascending ranges: first range whose value is greater than Value (retail inlined binary search) */
template<class T>
static INT AppCompatUpperBoundAscending(const T* Ranges, INT Num, T Value)
{
	const T* First = Ranges;
	INT Count = Num;
	while (Count > 0)
	{
		const INT Half = Count / 2;
		if (Value < First[Half])
		{
			Count = Half;
		}
		else
		{
			First += Half + 1;
			Count -= Half + 1;
		}
	}
	return (INT)(First - Ranges);
}

/**
 * PORT3240: retail GetCompatibilityLevelWindows (0x1195AAD0), reached from appGetCompatibilityLevel (0x1097B470). Surveys the OS,
 * memory, CPU and GPU, logs the survey (category Init) and derives the per category levels from the [AppCompat*] tables of
 * HuxleyMMOCompat.ini instead of the hard coded Gears ranges. The Gears aspect ratio line and the display mode survey are gone.
 *
 * FCompatibilityLevelInfo (0x28 bytes): Composite = min over the six categories, CPU = min(CPU speed, CPU memory),
 * GPU = min(GPU memory, GPU device); the shader level only feeds the composite.
 */
void GetCompatibilityLevelWindows( FCompatibilityLevelInfo* Info )
{
	appMemzero(Info, sizeof(FCompatibilityLevelInfo));

	// 0x1195AB41: memory, rounded up to a multiple of 32 MB
	MEMORYSTATUS M;
	GlobalMemoryStatus(&M);
	const UINT AdjustedCPUMemory = (M.dwTotalPhys / 1024 / 1024 + 31) & ~31u;

	// 0x1195AB69: OS
	OSVERSIONINFOEX OsVersionInfo;
	ZeroMemory( &OsVersionInfo, sizeof( OsVersionInfo ) );
	OsVersionInfo.dwOSVersionInfoSize = sizeof( OsVersionInfo );
	GetVersionEx( (LPOSVERSIONINFO)&OsVersionInfo );

	const UBOOL bWin2K = OsVersionInfo.dwMajorVersion >= 5;
	const UBOOL bWinXP = bWin2K && OsVersionInfo.dwMinorVersion != 0;			// retail: minor != 0 (not >= 1)
	const UBOOL bWinServer2K3 = bWin2K && OsVersionInfo.dwMinorVersion >= 2;
	const UBOOL bVista = OsVersionInfo.dwMajorVersion >= 6;
	const UBOOL bRemoteDesktop = GetSystemMetrics(SM_REMOTESESSION) != 0;

	// 0x1195ABE8: CPU detection
	HardwareID cpuInfo;
	cpuInfo.DoDeviceDetection();

	// 0x1195AC11: stored benchmark result
	FLOAT MeasuredCPUScore = -1.0f;
	UBOOL bMeasuredNow = FALSE;
	if (!GConfig->GetFloat(TEXT("AppCompat"), TEXT("MeasuredCPUScore"), MeasuredCPUScore, GEngineIni))
	{
		MeasuredCPUScore = MeasureCPUScore();
		GConfig->SetFloat(TEXT("AppCompat"), TEXT("MeasuredCPUScore"), MeasuredCPUScore, GEngineIni);
		GConfig->Flush(FALSE, GEngineIni);
		bMeasuredNow = TRUE;
	}

	// 0x1195AC80: GPU detection
	VideoDevice vidInfo;
	vidInfo.DoDeviceDetection();

	debugf(NAME_Init, TEXT("OS stats:"));
	debugf(NAME_Init, TEXT("\t%s %s"),
		bVista ? TEXT("Windows Vista") : bWinServer2K3 ? TEXT("Windows Server 2003") : bWinXP ? TEXT("Windows XP") : bWin2K ? TEXT("Windows 2000") : TEXT("Unknown Windows"),
		OsVersionInfo.szCSDVersion);
	debugf(NAME_Init, TEXT("\tRemoteDesktop=%d"), bRemoteDesktop);

	debugf(NAME_Init, TEXT("Memory stats:"));
	debugf(NAME_Init, TEXT("\tPhysical: %dMB"), M.dwTotalPhys/1024/1024 );
	debugf(NAME_Init, TEXT("\tVirtual: %dMB"), M.dwTotalVirtual/1024/1024 );
	debugf(NAME_Init, TEXT("\tPageFile: %dMB"), M.dwTotalPageFile/1024/1024 );

	debugf(NAME_Init, TEXT("CPU stats:"));
	debugf(NAME_Init, TEXT("\tMeasuredPerformanceTime: %.3f (%s)"), MeasuredCPUScore, bMeasuredNow ? TEXT("measured now") : TEXT("stored result"));
	debugf(NAME_Init, TEXT("\tHyperthreaded: %d"), (UBOOL)cpuInfo.IsHyperThreaded());
	debugf(NAME_Init, TEXT("\tNumProcessorsPerCPU: %d"), cpuInfo.GetNumProcessorsPerCPU());
	debugf(NAME_Init, TEXT("\tNumLogicalProcessors: %d"), cpuInfo.GetNumLogicalProcessors());
	debugf(NAME_Init, TEXT("\tNumPhysicalProcessors: %d"), cpuInfo.GetNumPhysicalProcessors());
	debugf(NAME_Init, TEXT("\tMaxSpeed: %d"), cpuInfo.GetMaxSpeed());
	debugf(NAME_Init, TEXT("\tCurrentSpeed: %d"), cpuInfo.GetCurrentSpeed());
	debugf(NAME_Init, TEXT("\tCoresPerProcessor: %d"), cpuInfo.GetCoresPerProcessor());
	debugf(NAME_Init, TEXT("\tIsOnBattery: %d"), (UBOOL)cpuInfo.IsOnBattery());
	debugf(NAME_Init, TEXT("\tBatteryLevel: %d"), cpuInfo.BatteryLevel());
	debugf(NAME_Init, TEXT("\tManufacturer: %s"), cpuInfo.GetManufacturer());
	debugf(NAME_Init, TEXT("\tCPUName: %s"), cpuInfo.GetCPUName());
	debugf(NAME_Init, TEXT("\tL1CacheSize: %d"), cpuInfo.GetL1CacheSize());
	debugf(NAME_Init, TEXT("\tL2CacheSize: %d"), cpuInfo.GetL2CacheSize());
	debugf(NAME_Init, TEXT("\tArchitecture: %s"), cpuInfo.GetArchitecture());

	debugf(NAME_Init, TEXT("GPU stats:"));
	debugf(NAME_Init, TEXT("\tVendorID: %08X"), vidInfo.GetVendorID());
	debugf(NAME_Init, TEXT("\tDeviceID: %08X"), vidInfo.GetDeviceID());
	debugf(NAME_Init, TEXT("\tDriverVersion: %u.%u.%u.%u"),
		vidInfo.GetDriverVersion().MajorVersion,
		vidInfo.GetDriverVersion().MinorVersion,
		vidInfo.GetDriverVersion().RevisionVersion,
		vidInfo.GetDriverVersion().BuildVersion);
	debugf(NAME_Init, TEXT("\tDeviceName: %s"), vidInfo.GetDeviceName());
	debugf(NAME_Init, TEXT("\tDriverName: %s"), vidInfo.GetDriverName());
	debugf(NAME_Init, TEXT("\tPixelShaderVersion: %u"), vidInfo.GetPixelShaderVersion());
	debugf(NAME_Init, TEXT("\tVertexShaderVersion: %u"), vidInfo.GetVertexShaderVersion());
	debugf(NAME_Init, TEXT("\tVRAMQuantity: %u"), vidInfo.GetVRAMQuantity());
	debugf(NAME_Init, TEXT("\tDedicatedVRAM: %u"), vidInfo.GetDedicatedVRAM());
	debugf(NAME_Init, TEXT("\tAdapterCount: %u"), vidInfo.GetAdapterCount());
	debugf(NAME_Init, TEXT("\tSupportsHardwareTnL: %d"), (UBOOL)vidInfo.SupportsHardwareTnL());

	// 0x1195B6BC: CPU multipliers (multi core machines: CPUMultiCoreMult, single core hyper threaded: CPUHyperThreadMult)
	FLOAT MultiCoreMult = 1.0f;
	FLOAT HyperThreadMult = 1.0f;
	if ((INT)cpuInfo.GetNumPhysicalProcessors() <= 1)
	{
		if (cpuInfo.IsHyperThreaded())
		{
			GConfig->GetFloat(TEXT("AppCompat"), TEXT("CPUHyperThreadMult"), HyperThreadMult, GCompatIni);
			if (HyperThreadMult <= 1.0f)
			{
				HyperThreadMult = 1.0f;
			}
		}
	}
	else
	{
		GConfig->GetFloat(TEXT("AppCompat"), TEXT("CPUMultiCoreMult"), MultiCoreMult, GCompatIni);
		if (MultiCoreMult <= 1.0f)
		{
			MultiCoreMult = 1.0f;
		}
	}

	// 0x1195B7C4: CPU speed level. With a CPUScore table and a benchmark result the (descending) score thresholds decide,
	// otherwise the CPUSpeedN table (GHz * 1024) against MaxSpeed * multipliers. Unset entries keep their defaults (1.0, 0, 0, 0, 0).
	FLOAT Probe = 0.f;
	if (GConfig->GetFloat(TEXT("AppCompat"), TEXT("CPUScore1"), Probe, GCompatIni) && MeasuredCPUScore > 0.0f)
	{
		FLOAT Scores[5] = { 1000.0f, 0.f, 0.f, 0.f, 0.f };
		for (INT Index = 0; Index < 5; Index++)
		{
			GConfig->GetFloat(TEXT("AppCompat"), *FString::Printf(TEXT("CPUScore%d"), Index + 1), Scores[Index], GCompatIni);
		}
		const FLOAT AdjustedScore = (FLOAT)((FLOAT)(1.0 / MultiCoreMult) / HyperThreadMult) * MeasuredCPUScore;
		// 0x1195A5B0: first entry the score is greater than (descending thresholds)
		const FLOAT* First = Scores;
		INT Count = 5;
		while (Count > 0)
		{
			const INT Half = Count / 2;
			if (AdjustedScore > First[Half])
			{
				Count = Half;
			}
			else
			{
				First += Half + 1;
				Count -= Half + 1;
			}
		}
		Info->CPUSpeedLevel = (INT)(First - Scores);
	}
	else
	{
		FLOAT Speeds[5] = { 1.0f, 0.f, 0.f, 0.f, 0.f };
		for (INT Index = 0; Index < 5; Index++)
		{
			GConfig->GetFloat(TEXT("AppCompat"), *FString::Printf(TEXT("CPUSpeed%d"), Index + 1), Speeds[Index], GCompatIni);
			Speeds[Index] *= 1024.0f;
		}
		const FLOAT Value = (FLOAT)((FLOAT)(FLOAT)cpuInfo.GetMaxSpeed() * HyperThreadMult) * MultiCoreMult;
		Info->CPUSpeedLevel = AppCompatUpperBoundAscending<FLOAT>(Speeds, 5, Value);
	}

	// 0x1195B9F6: CPU memory level (CPUMemoryN, GB * 1024 MB)
	{
		FLOAT Memory[5] = { 1.0f, 0.f, 0.f, 0.f, 0.f };
		for (INT Index = 0; Index < 5; Index++)
		{
			GConfig->GetFloat(TEXT("AppCompat"), *FString::Printf(TEXT("CPUMemory%d"), Index + 1), Memory[Index], GCompatIni);
			Memory[Index] *= 1024.0f;
		}
		Info->CPUMemoryLevel = AppCompatUpperBoundAscending<FLOAT>(Memory, 5, (FLOAT)AdjustedCPUMemory);
	}

	// 0x1195BB07: GPU memory level (GPUMemoryN, MB)
	{
		INT Memory[5] = { 128, 0, 0, 0, 0 };
		for (INT Index = 0; Index < 5; Index++)
		{
			GConfig->GetInt(TEXT("AppCompat"), *FString::Printf(TEXT("GPUMemory%d"), Index + 1), Memory[Index], GCompatIni);
		}
		Info->GPUMemoryLevel = AppCompatUpperBoundAscending<INT>(Memory, 5, (INT)vidInfo.GetVRAMQuantity());
	}

	// 0x1195BBF5: GPU shader level (GPUShaderN, pixel shader version)
	{
		INT Shaders[5] = { 2, 0, 0, 0, 0 };
		for (INT Index = 0; Index < 5; Index++)
		{
			GConfig->GetInt(TEXT("AppCompat"), *FString::Printf(TEXT("GPUShader%d"), Index + 1), Shaders[Index], GCompatIni);
		}
		Info->GPUShaderLevel = AppCompatUpperBoundAscending<INT>(Shaders, 5, (INT)vidInfo.GetPixelShaderVersion());
	}

	// 0x1195BCF0: GPU device level from [AppCompatGPU-0x<vendor>]: "0x<device>=<level>,<name>"; VendorMobileTag marks mobile parts
	{
		UBOOL bLevelFromIni = FALSE;
		UBOOL bMobile = FALSE;
		const FString Section = FString::Printf(TEXT("AppCompatGPU-0x%04X"), vidInfo.GetVendorID());
		FString VendorName;
		if (GConfig->GetString(*Section, TEXT("VendorName"), VendorName, GCompatIni))
		{
			const FString DeviceKey = FString::Printf(TEXT("0x%04X"), vidInfo.GetDeviceID());
			const FString MobileTag = GConfig->GetStr(*Section, TEXT("VendorMobileTag"), GCompatIni);
			const FString Entry = GConfig->GetStr(*Section, *DeviceKey, GCompatIni);
			if (Entry.Len() > 2)
			{
				const INT IniLevel = appAtoi(*Entry.Left(1));
				const FString IniName = Entry.Right(Entry.Len() - 2);
				debugf(NAME_Init, TEXT("\tGPU DeviceID found in ini: (%d) %s"), IniLevel, *IniName);
				if (IniLevel <= 5)
				{
					bLevelFromIni = TRUE;
					Info->GPUDeviceLevel = IniLevel;
				}
			}
			else
			{
				debugf(NAME_Init, TEXT("\tGPU DeviceID not found in ini."));
			}
			if (MobileTag.Len() > 0)
			{
				bMobile = appStristr(vidInfo.GetDeviceName(), *MobileTag) != NULL;
			}
		}

		if (!bLevelFromIni)
		{
			// 0x1195C0BC: no ini level, guess from the dedicated video memory and the pixel shader version
			const UINT Dedicated = vidInfo.GetDedicatedVRAM();
			if (Dedicated >= 512 && vidInfo.GetPixelShaderVersion() >= 3 && !bMobile)
			{
				Info->GPUDeviceLevel = 4;
			}
			else if (Dedicated < 256)
			{
				Info->GPUDeviceLevel = 2 - (Dedicated < 128 ? 1 : 0);
			}
			else
			{
				Info->GPUDeviceLevel = 3;
			}
		}
	}

	// 0x1195C1CC: OS level, 5 for XP and later
	Info->OSLevel = (bVista || bWinXP) ? 5 : 0;

	// 0x1195C1DD: composite = min of the six categories
	INT Composite = Info->CPUSpeedLevel;
	Composite = Min(Composite, Info->CPUMemoryLevel);
	Composite = Min(Composite, Info->GPUMemoryLevel);
	Composite = Min(Composite, Info->GPUShaderLevel);
	Composite = Min(Composite, Info->GPUDeviceLevel);
	Composite = Min(Composite, Info->OSLevel);
	Info->CompositeLevel = Composite;
	Info->GPULevel = Min(Info->GPUMemoryLevel, Info->GPUDeviceLevel);
	Info->CPULevel = Min(Info->CPUSpeedLevel, Info->CPUMemoryLevel);
	Info->bMultiCore = (INT)cpuInfo.GetNumPhysicalProcessors() > 1;
}
