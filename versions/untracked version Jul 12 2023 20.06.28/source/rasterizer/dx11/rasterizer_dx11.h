#pragma once

#include <windows.h>

#define RASTERIZER_DX11_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11.h"

// D3D11 declarations used by the original engine.
enum D3D11_USAGE
{
	D3D11_USAGE_DYNAMIC = 2
};

enum
{
	D3D11_BIND_VERTEX_BUFFER = 1,
	D3D11_CPU_ACCESS_WRITE = 0x10000
};

struct D3D11_BUFFER_DESC
{
	unsigned int ByteWidth;
	D3D11_USAGE Usage;
	unsigned int BindFlags;
	unsigned int CPUAccessFlags;
	unsigned int MiscFlags;
	unsigned int StructureByteStride;
};

struct D3D11_SUBRESOURCE_DATA;
struct ID3D11Buffer : IUnknown {};
struct ID3D11Texture1D;
struct ID3D11Texture2D;
struct ID3D11Texture3D;
struct ID3D11ShaderResourceView;
struct ID3D11UnorderedAccessView;
struct ID3D11RenderTargetView;
struct ID3D11DepthStencilView;
struct ID3D11Resource;
struct ID3D11InputLayout;
struct ID3D11ClassLinkage;
struct ID3D11VertexShader;
struct D3D11_TEXTURE1D_DESC;
struct D3D11_TEXTURE2D_DESC;
struct D3D11_TEXTURE3D_DESC;
struct D3D11_SHADER_RESOURCE_VIEW_DESC;
struct D3D11_UNORDERED_ACCESS_VIEW_DESC;
struct D3D11_RENDER_TARGET_VIEW_DESC;
struct D3D11_DEPTH_STENCIL_VIEW_DESC;
struct D3D11_INPUT_ELEMENT_DESC;

struct ID3D11GeometryShader;
struct ID3D11PixelShader;
struct ID3D11HullShader;
struct ID3D11DomainShader;
struct ID3D11ComputeShader;
struct ID3D11BlendState;
struct ID3D11DepthStencilState;
struct ID3D11RasterizerState;
struct ID3D11SamplerState;
struct ID3D11Query;
struct D3D11_SO_DECLARATION_ENTRY;
struct D3D11_BLEND_DESC;
struct D3D11_DEPTH_STENCIL_DESC;
struct D3D11_RASTERIZER_DESC;
struct D3D11_SAMPLER_DESC;

enum D3D11_QUERY
{
	D3D11_QUERY_OCCLUSION = 1
};

struct D3D11_QUERY_DESC
{
	D3D11_QUERY Query;
	unsigned int MiscFlags;
};

struct ID3D11Device : IUnknown
{
	STDMETHOD(CreateBuffer)(D3D11_BUFFER_DESC const *, D3D11_SUBRESOURCE_DATA const *, ID3D11Buffer **) = 0;
	STDMETHOD(CreateTexture1D)(D3D11_TEXTURE1D_DESC const *, D3D11_SUBRESOURCE_DATA const *, ID3D11Texture1D **) = 0;
	STDMETHOD(CreateTexture2D)(D3D11_TEXTURE2D_DESC const *, D3D11_SUBRESOURCE_DATA const *, ID3D11Texture2D **) = 0;
	STDMETHOD(CreateTexture3D)(D3D11_TEXTURE3D_DESC const *, D3D11_SUBRESOURCE_DATA const *, ID3D11Texture3D **) = 0;
	STDMETHOD(CreateShaderResourceView)(ID3D11Resource *, D3D11_SHADER_RESOURCE_VIEW_DESC const *, ID3D11ShaderResourceView **) = 0;
	STDMETHOD(CreateUnorderedAccessView)(ID3D11Resource *, D3D11_UNORDERED_ACCESS_VIEW_DESC const *, ID3D11UnorderedAccessView **) = 0;
	STDMETHOD(CreateRenderTargetView)(ID3D11Resource *, D3D11_RENDER_TARGET_VIEW_DESC const *, ID3D11RenderTargetView **) = 0;
	STDMETHOD(CreateDepthStencilView)(ID3D11Resource *, D3D11_DEPTH_STENCIL_VIEW_DESC const *, ID3D11DepthStencilView **) = 0;
	STDMETHOD(CreateInputLayout)(D3D11_INPUT_ELEMENT_DESC const *, UINT, void const *, size_t, ID3D11InputLayout **) = 0;
	STDMETHOD(CreateVertexShader)(void const *, size_t, ID3D11ClassLinkage *, ID3D11VertexShader **) = 0;
	STDMETHOD(CreateGeometryShader)(void const *, size_t, ID3D11ClassLinkage *, ID3D11GeometryShader **) = 0;
	STDMETHOD(CreateGeometryShaderWithStreamOutput)(void const *, size_t, D3D11_SO_DECLARATION_ENTRY const *, UINT, UINT const *, UINT, UINT, ID3D11ClassLinkage *, ID3D11GeometryShader **) = 0;
	STDMETHOD(CreatePixelShader)(void const *, size_t, ID3D11ClassLinkage *, ID3D11PixelShader **) = 0;
	STDMETHOD(CreateHullShader)(void const *, size_t, ID3D11ClassLinkage *, ID3D11HullShader **) = 0;
	STDMETHOD(CreateDomainShader)(void const *, size_t, ID3D11ClassLinkage *, ID3D11DomainShader **) = 0;
	STDMETHOD(CreateComputeShader)(void const *, size_t, ID3D11ClassLinkage *, ID3D11ComputeShader **) = 0;
	STDMETHOD(CreateClassLinkage)(ID3D11ClassLinkage **) = 0;
	STDMETHOD(CreateBlendState)(D3D11_BLEND_DESC const *, ID3D11BlendState **) = 0;
	STDMETHOD(CreateDepthStencilState)(D3D11_DEPTH_STENCIL_DESC const *, ID3D11DepthStencilState **) = 0;
	STDMETHOD(CreateRasterizerState)(D3D11_RASTERIZER_DESC const *, ID3D11RasterizerState **) = 0;
	STDMETHOD(CreateSamplerState)(D3D11_SAMPLER_DESC const *, ID3D11SamplerState **) = 0;
	STDMETHOD(CreateQuery)(D3D11_QUERY_DESC const *, ID3D11Query **) = 0;
};

ID3D11Device **rasterizer_get_d3d_device(void);
#define global_d3d (*rasterizer_get_d3d_device())
extern void (*rasterizer_d3d_call_begin)(char const *file, long line);
extern void (*rasterizer_d3d_call_end)(void);
void rasterizer_dx11_error(HRESULT result, char const *message, ...);
