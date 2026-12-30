#pragma once

#include "rasterizer_dx11_context.h"

#ifndef S_OK
#define S_OK ((HRESULT)0)
#endif
#ifndef E_FAIL
#define E_FAIL ((HRESULT)0x80004005)
#endif

// The few parts of the texture interfaces that the original engine uses.
enum
{
	DXGI_FORMAT_R8_UNORM = 61,
	DXGI_FORMAT_A8_UNORM = 65,
	DXGI_FORMAT_BC1_UNORM = 71,
	DXGI_FORMAT_B8G8R8A8_UNORM = 87,
	DXGI_FORMAT_B8G8R8X8_UNORM = 88
};

struct DXGI_SAMPLE_DESC
{
	UINT Count;
	UINT Quality;
};

struct D3D11_TEXTURE2D_DESC
{
	UINT Width;
	UINT Height;
	UINT MipLevels;
	UINT ArraySize;
	UINT Format;
	DXGI_SAMPLE_DESC SampleDesc;
	UINT Usage;
	UINT BindFlags;
	UINT CPUAccessFlags;
	UINT MiscFlags;
};

struct D3D11_TEXTURE3D_DESC
{
	UINT Width;
	UINT Height;
	UINT Depth;
	UINT MipLevels;
	UINT Format;
	UINT Usage;
	UINT BindFlags;
	UINT CPUAccessFlags;
	UINT MiscFlags;
};

struct D3D11_BOX
{
	UINT left;
	UINT top;
	UINT front;
	UINT right;
	UINT bottom;
	UINT back;
};

struct ID3D11Texture2D : ID3D11Resource
{
	virtual void GetDesc(D3D11_TEXTURE2D_DESC *) = 0;
};

struct ID3D11Texture3D : ID3D11Resource
{
	virtual void GetDesc(D3D11_TEXTURE3D_DESC *) = 0;
};
