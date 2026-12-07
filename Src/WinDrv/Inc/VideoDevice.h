/*=============================================================================
This code taken with minimal modifications from PCCompat2007.6.29.4.
=============================================================================*/

#pragma once
//#include "../../../External/PCCompat8.30.1/inc/PCCompat.h"
#include "BaseDevice.h"
// PCCOMPAT CHANGE -  FIX D3D9 INCLUDE
//#include <d3d9.h>
#include "../../../External/DirectX10/Include/d3d9.h"

const DWORD MEGABYTE = 1048576;

class VideoDevice :
	public BaseDevice
{
public:
	VideoDevice(void);
	virtual ~VideoDevice(void);
	DWORD GetPixelShaderVersion();
	DWORD GetVertexShaderVersion();
	DWORD GetVRAMQuantity();
	DWORD GetDedicatedVRAM();
	DWORD GetAdapterCount();
	bool SupportsHardwareTnL();
	bool GetnVidiaSLI();
	bool GetATICrossfire();
	void DetectVendorID();
	void DetectDeviceID();
	void DetectDriverVersion();
	void DetectDeviceName();
	void DetectVideoMemory();
	void DetectDualCards();

	void DoDeviceDetection(LPDIRECT3D9 pD3DObject);
	void DoDeviceDetection();
	static LPCWSTR GetElementName()
	{
		return L"VideoDevice";
	}

	//--- this is not a part of original PCCompat tool code
	float					GetAspectRatio();
	TArray<D3DDISPLAYMODE>&	GetListOfDisplayModesWithTheSameAspectRatio();
	//------

private:

	DWORD m_dwPixelShaderVersion;
	DWORD m_dwVertexShaderVersion;
	bool m_bHardwareTnL;
	DWORD m_dwVRAMQuantity;
	DWORD m_dwDedicatedVRAM;
	DWORD m_dwAdapterCount;
	bool m_fNvidiaSLI;
	bool m_fATICrossfire;
	LPDIRECT3D9 m_pD3DObject;
	D3DADAPTER_IDENTIFIER9 m_D3DAdapterInfo;
	D3DCAPS9 m_Caps;

	//--- this is not a part of original PCCompat tool code
	float					AspectRatio;
	TArray<D3DDISPLAYMODE>	DisplayModesWithTheSameAspectRatio;
	void	DetectAspectRatioAndCompatibleModes();
	//-----------------
	
	void DetectHardwareTnL();
	void DetectPixelShaderVersion();
	void DetectVertexShaderVersion();
	HRESULT RetrieveCaps();
	HRESULT RetrieveAdapterInfo();
	void DoDxDetection();
};
