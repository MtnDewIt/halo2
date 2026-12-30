#pragma once

#include "rasterizer_dx11_context.h"

// The parts of the view descriptions that the original engine uses, and the largest member of each union.
enum
{
	D3D11_SRV_DIMENSION_TEXTURE2D = 4,
	D3D11_RTV_DIMENSION_TEXTURE2D = 4,
	D3D11_DSV_DIMENSION_TEXTURE2D = 3
};

struct D3D11_TEX2D_SRV
{
	UINT MostDetailedMip;
	UINT MipLevels;
};

struct D3D11_TEXCUBE_ARRAY_SRV
{
	UINT MostDetailedMip;
	UINT MipLevels;
	UINT First2DArrayFace;
	UINT NumCubes;
};

struct D3D11_SHADER_RESOURCE_VIEW_DESC
{
	UINT Format;
	UINT ViewDimension;
	union
	{
		D3D11_TEX2D_SRV Texture2D;
		D3D11_TEXCUBE_ARRAY_SRV TextureCubeArray;
	};
};

struct D3D11_TEX2D_RTV
{
	UINT MipSlice;
};

struct D3D11_TEX2D_ARRAY_RTV
{
	UINT MipSlice;
	UINT FirstArraySlice;
	UINT ArraySize;
};

struct D3D11_RENDER_TARGET_VIEW_DESC
{
	UINT Format;
	UINT ViewDimension;
	union
	{
		D3D11_TEX2D_RTV Texture2D;
		D3D11_TEX2D_ARRAY_RTV Texture2DArray;
	};
};

struct D3D11_TEX2D_DSV
{
	UINT MipSlice;
};

struct D3D11_TEX2D_ARRAY_DSV
{
	UINT MipSlice;
	UINT FirstArraySlice;
	UINT ArraySize;
};

struct D3D11_DEPTH_STENCIL_VIEW_DESC
{
	UINT Format;
	UINT ViewDimension;
	UINT Flags;
	union
	{
		D3D11_TEX2D_DSV Texture2D;
		D3D11_TEX2D_ARRAY_DSV Texture2DArray;
	};
};
