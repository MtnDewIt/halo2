#pragma once

#include "rasterizer_dx11_context.h"

// The descriptions of the state objects.
enum D3D11_FILTER
{
	D3D11_FILTER_MIN_MAG_MIP_LINEAR = 0x15,
	D3D11_FILTER_ANISOTROPIC = 0x55
};

enum D3D11_TEXTURE_ADDRESS_MODE { D3D11_TEXTURE_ADDRESS_CLAMP = 3 };
enum D3D11_COMPARISON_FUNC { D3D11_COMPARISON_NEVER = 1, D3D11_COMPARISON_LESS = 2, D3D11_COMPARISON_ALWAYS = 8 };
enum D3D11_BLEND { D3D11_BLEND_ZERO = 1, D3D11_BLEND_ONE = 2 };
enum D3D11_BLEND_OP { D3D11_BLEND_OP_ADD = 1 };
enum D3D11_DEPTH_WRITE_MASK { D3D11_DEPTH_WRITE_MASK_ALL = 1 };
enum D3D11_STENCIL_OP { D3D11_STENCIL_OP_KEEP = 1 };
enum D3D11_FILL_MODE { D3D11_FILL_SOLID = 3 };
enum D3D11_CULL_MODE { D3D11_CULL_BACK = 3 };
enum { D3D11_COLOR_WRITE_ENABLE_ALL = 15 };

struct D3D11_SAMPLER_DESC
{
	D3D11_FILTER Filter;
	D3D11_TEXTURE_ADDRESS_MODE AddressU;
	D3D11_TEXTURE_ADDRESS_MODE AddressV;
	D3D11_TEXTURE_ADDRESS_MODE AddressW;
	float MipLODBias;
	UINT MaxAnisotropy;
	D3D11_COMPARISON_FUNC ComparisonFunc;
	float BorderColor[4];
	float MinLOD;
	float MaxLOD;
};

struct D3D11_RENDER_TARGET_BLEND_DESC
{
	BOOL BlendEnable;
	D3D11_BLEND SrcBlend;
	D3D11_BLEND DestBlend;
	D3D11_BLEND_OP BlendOp;
	D3D11_BLEND SrcBlendAlpha;
	D3D11_BLEND DestBlendAlpha;
	D3D11_BLEND_OP BlendOpAlpha;
	byte RenderTargetWriteMask;
};

struct D3D11_BLEND_DESC
{
	BOOL AlphaToCoverageEnable;
	BOOL IndependentBlendEnable;
	D3D11_RENDER_TARGET_BLEND_DESC RenderTarget[8];
};

struct D3D11_DEPTH_STENCILOP_DESC
{
	D3D11_STENCIL_OP StencilFailOp;
	D3D11_STENCIL_OP StencilDepthFailOp;
	D3D11_STENCIL_OP StencilPassOp;
	D3D11_COMPARISON_FUNC StencilFunc;
};

struct D3D11_DEPTH_STENCIL_DESC
{
	BOOL DepthEnable;
	D3D11_DEPTH_WRITE_MASK DepthWriteMask;
	D3D11_COMPARISON_FUNC DepthFunc;
	BOOL StencilEnable;
	byte StencilReadMask;
	byte StencilWriteMask;
	D3D11_DEPTH_STENCILOP_DESC FrontFace;
	D3D11_DEPTH_STENCILOP_DESC BackFace;
};

struct D3D11_RASTERIZER_DESC
{
	D3D11_FILL_MODE FillMode;
	D3D11_CULL_MODE CullMode;
	BOOL FrontCounterClockwise;
	INT DepthBias;
	float DepthBiasClamp;
	float SlopeScaledDepthBias;
	BOOL DepthClipEnable;
	BOOL ScissorEnable;
	BOOL MultisampleEnable;
	BOOL AntialiasedLineEnable;
};

struct ID3D11BlendState : ID3D11DeviceChild
{
	virtual void GetDesc(D3D11_BLEND_DESC *) = 0;
};

struct ID3D11DepthStencilState : ID3D11DeviceChild
{
	virtual void GetDesc(D3D11_DEPTH_STENCIL_DESC *) = 0;
};

struct ID3D11RasterizerState : ID3D11DeviceChild
{
	virtual void GetDesc(D3D11_RASTERIZER_DESC *) = 0;
};

struct ID3D11SamplerState : ID3D11DeviceChild
{
	virtual void GetDesc(D3D11_SAMPLER_DESC *) = 0;
};
