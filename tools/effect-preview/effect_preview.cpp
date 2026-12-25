// effect_preview.cpp - a small standalone window that loads the effect JSON files (srv_effect_json / registry)
// and draws the specs with D3D11, so a spec can be tuned without starting the game. Not a game component: no
// server, no proxy, no DLL. SPDX-License-Identifier: GPL-3.0-or-later
//
// Usage: double-click (reads <exe folder>\effects\*.json)
//   left drag: orbit   W/S: zoom   1..9: pick spec   space: pause   U: unit proxy   Esc: quit
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <dxgi.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "srv_effect_spec.h"
#include "srv_effect_registry.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

namespace {

using srveffects::AuraLayerSpec;
using srveffects::EffectRegistry;
using srveffects::EffectSpec;
using srveffects::EffectType;

const char* kShader = R"(
cbuffer C : register(b0)
{
    row_major float4x4 viewProj;
    float4 color;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
struct VSIn { float3 pos : POSITION; float2 uv : TEXCOORD0; };
struct VSOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
VSOut VS(VSIn i)
{
    VSOut o;
    o.pos = mul(float4(i.pos, 1.0), viewProj);
    o.uv = i.uv;
    return o;
}
float4 PS(VSOut i) : SV_Target
{
    float4 t = tex.Sample(samp, i.uv);
    return float4(color.rgb * t.rgb, color.a * t.a);
}
)";

struct Vertex
{
	float x, y, z;
	float u, v;
};

struct Quad
{
	Vertex v[4];
};

struct D3D
{
	HWND hwnd = nullptr;
	ID3D11Device* dev = nullptr;
	ID3D11DeviceContext* ctx = nullptr;
	IDXGISwapChain* swap = nullptr;
	ID3D11RenderTargetView* rtv = nullptr;
	ID3D11VertexShader* vs = nullptr;
	ID3D11PixelShader* ps = nullptr;
	ID3D11InputLayout* layout = nullptr;
	ID3D11Buffer* vb = nullptr;
	ID3D11Buffer* cb = nullptr;
	ID3D11BlendState* blend = nullptr;
	ID3D11RasterizerState* raster = nullptr;
	ID3D11SamplerState* samp = nullptr;
	ID3D11ShaderResourceView* ringTex = nullptr;
};

void Release(D3D& d)
{
	if (d.ringTex) d.ringTex->Release();
	if (d.samp) d.samp->Release();
	if (d.raster) d.raster->Release();
	if (d.blend) d.blend->Release();
	if (d.cb) d.cb->Release();
	if (d.vb) d.vb->Release();
	if (d.layout) d.layout->Release();
	if (d.ps) d.ps->Release();
	if (d.vs) d.vs->Release();
	if (d.rtv) d.rtv->Release();
	if (d.swap) d.swap->Release();
	if (d.ctx) d.ctx->Release();
	if (d.dev) d.dev->Release();
}

bool CompileShader(ID3D11Device* dev, const char* entry, const char* target, bool vertex, void** out)
{
	ID3DBlob* code = nullptr;
	ID3DBlob* err = nullptr;
	if (FAILED(D3DCompile(kShader, strlen(kShader), "effect_preview", nullptr, nullptr, entry, target, 0, 0, &code, &err)))
	{
		if (err)
		{
			MessageBoxA(nullptr, (const char*)err->GetBufferPointer(), "shader", MB_ICONERROR);
			err->Release();
		}
		return false;
	}
	if (vertex)
		dev->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, (ID3D11VertexShader**)out);
	else
		dev->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, (ID3D11PixelShader**)out);
	code->Release();
	return true;
}

bool InitDevice(D3D& d, HWND hwnd, UINT w, UINT h)
{
	d.hwnd = hwnd;
	DXGI_SWAP_CHAIN_DESC sc = {};
	sc.BufferCount = 2;
	sc.BufferDesc.Width = w;
	sc.BufferDesc.Height = h;
	sc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sc.OutputWindow = hwnd;
	sc.SampleDesc.Count = 1;
	sc.Windowed = TRUE;
	sc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
		D3D11_SDK_VERSION, &sc, &d.swap, &d.dev, nullptr, &d.ctx);
	if (FAILED(hr))
		return false;
	ID3D11Texture2D* back = nullptr;
	d.swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back);
	d.dev->CreateRenderTargetView(back, nullptr, &d.rtv);
	back->Release();

	if (!CompileShader(d.dev, "VS", "vs_5_0", true, (void**)&d.vs))
		return false;
	if (!CompileShader(d.dev, "PS", "ps_5_0", false, (void**)&d.ps))
		return false;

	ID3DBlob* vsCode = nullptr;
	D3DCompile(kShader, strlen(kShader), "effect_preview", nullptr, nullptr, "VS", "vs_5_0", 0, 0, &vsCode, nullptr);
	if (!vsCode)
		return false;
	D3D11_INPUT_ELEMENT_DESC ie[] = {
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
	};
	d.dev->CreateInputLayout(ie, 2, vsCode->GetBufferPointer(), vsCode->GetBufferSize(), &d.layout);
	vsCode->Release();

	D3D11_BUFFER_DESC bd = {};
	bd.Usage = D3D11_USAGE_DYNAMIC;
	bd.ByteWidth = sizeof(Quad) * 8;
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	d.dev->CreateBuffer(&bd, nullptr, &d.vb);

	bd = {};
	bd.Usage = D3D11_USAGE_DEFAULT;
	bd.ByteWidth = 16 * sizeof(float) + 4 * sizeof(float);
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	d.dev->CreateBuffer(&bd, nullptr, &d.cb);

	D3D11_BLEND_DESC bl = {};
	bl.RenderTarget[0].BlendEnable = TRUE;
	bl.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	bl.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
	bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
	bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	d.dev->CreateBlendState(&bl, &d.blend);

	D3D11_RASTERIZER_DESC rs = {};
	rs.FillMode = D3D11_FILL_SOLID;
	rs.CullMode = D3D11_CULL_NONE;
	d.dev->CreateRasterizerState(&rs, &d.raster);

	D3D11_SAMPLER_DESC sd = {};
	sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
	sd.MaxLOD = D3D11_FLOAT32_MAX;
	d.dev->CreateSamplerState(&sd, &d.samp);

	// a 256x256 ring with soft alpha edges: the stand-in for the DDS until the DDS loader lands
	const int N = 256;
	std::vector<unsigned char> px(N * N * 4);
	for (int y = 0; y < N; ++y)
		for (int x = 0; x < N; ++x)
		{
			const float dx = (x + 0.5f) / N * 2.0f - 1.0f;
			const float dy = (y + 0.5f) / N * 2.0f - 1.0f;
			const float r = sqrtf(dx * dx + dy * dy);
			float a = 1.0f - fmaxf(0.0f, (r - 0.92f) / 0.05f);
			a *= 1.0f - fmaxf(0.0f, (0.84f - r) / 0.05f);
			if (r > 1.0f) a = 0.0f;
			if (a < 0.0f) a = 0.0f;
			unsigned char* p = &px[(y * N + x) * 4];
			p[0] = 255; p[1] = 255; p[2] = 255; p[3] = (unsigned char)(255.0f * a);
		}
	D3D11_TEXTURE2D_DESC td = {};
	td.Width = N; td.Height = N; td.MipLevels = 1; td.ArraySize = 1;
	td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	td.SampleDesc.Count = 1;
	td.Usage = D3D11_USAGE_IMMUTABLE;
	td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	D3D11_SUBRESOURCE_DATA srd = {px.data(), N * 4, 0};
	ID3D11Texture2D* tex = nullptr;
	d.dev->CreateTexture2D(&td, &srd, &tex);
	d.dev->CreateShaderResourceView(tex, nullptr, &d.ringTex);
	if (tex)
		tex->Release();
	return true;
}

void BuildRing(Quad& q, float radius, float y)
{
	const float h = radius;
	Vertex v[4] = {
		{-h, y, -h, 0.0f, 0.0f},
		{ h, y, -h, 1.0f, 0.0f},
		{ h, y,  h, 1.0f, 1.0f},
		{-h, y,  h, 0.0f, 1.0f},
	};
	memcpy(q.v, v, sizeof v);
}

void BuildBillboard(Quad& q, float halfW, float halfH, float y)
{
	Vertex v[4] = {
		{-halfW, y - halfH, 0, 0, 0},
		{ halfW, y - halfH, 0, 1, 0},
		{ halfW, y + halfH, 0, 1, 1},
		{-halfW, y + halfH, 0, 0, 1},
	};
	memcpy(q.v, v, sizeof v);
}

void DrawOne(D3D& d, const Quad& q, const float vp[16], const float c[4])
{
	D3D11_MAPPED_SUBRESOURCE ms = {};
	d.ctx->Map(d.vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
	memcpy(ms.pData, &q, sizeof q);
	d.ctx->Unmap(d.vb, 0);

	struct
	{
		float m[16];
		float c[4];
	} cb;
	memcpy(cb.m, vp, sizeof cb.m);
	memcpy(cb.c, c, sizeof cb.c);
	d.ctx->UpdateSubresource(d.cb, 0, nullptr, &cb, 0, 0);

	UINT stride = sizeof(Vertex), offset = 0;
	d.ctx->IASetVertexBuffers(0, 1, &d.vb, &stride, &offset);
	d.ctx->IASetInputLayout(d.layout);
	d.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	d.ctx->VSSetShader(d.vs, nullptr, 0);
	d.ctx->PSSetShader(d.ps, nullptr, 0);
	d.ctx->VSSetConstantBuffers(0, 1, &d.cb);
	d.ctx->PSSetConstantBuffers(0, 1, &d.cb);
	d.ctx->PSSetShaderResources(0, 1, &d.ringTex);
	d.ctx->PSSetSamplers(0, 1, &d.samp);
	d.ctx->RSSetState(d.raster);
	d.ctx->OMSetBlendState(d.blend, nullptr, 0xffffffff);
	d.ctx->Draw(4, 0);
}

void RingState(const EffectSpec& s, double nowSec, float& radius, float& height, float& alpha)
{
	const auto& rs = s.ring;
	radius = rs.radius;
	height = rs.height;
	alpha = rs.rgba[3];
	if (rs.cycle.empty())
		return;
	const float loop = rs.loopMs > 0.0f ? rs.loopMs / 1000.0f : 3.0f;
	const float phase = (float)fmod(nowSec, loop) / loop;
	const auto& cyc = rs.cycle;
	float kH = cyc.front().height, kS = cyc.front().scale, kA = cyc.front().alpha;
	if (phase >= cyc.front().t && phase <= cyc.back().t)
	{
		for (size_t i = 0; i + 1 < cyc.size(); ++i)
			if (phase >= cyc[i].t && phase <= cyc[i + 1].t)
			{
				const float u = (phase - cyc[i].t) / (cyc[i + 1].t - cyc[i].t);
				kH = cyc[i].height + (cyc[i + 1].height - cyc[i].height) * u;
				kS = cyc[i].scale + (cyc[i + 1].scale - cyc[i].scale) * u;
				kA = cyc[i].alpha + (cyc[i + 1].alpha - cyc[i].alpha) * u;
				break;
			}
	}
	else
	{
		kH = cyc.back().height;
		kS = cyc.back().scale;
		kA = cyc.back().alpha;
	}
	const float modelHeight = rs.height > 0.0f ? rs.height * 2.0f : 24.0f;
	height = kH * modelHeight;
	radius = rs.radius * kS;
	alpha = rs.rgba[3] * kA;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	if (msg == WM_DESTROY)
	{
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProc(hwnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
	char exe[MAX_PATH] = {};
	GetModuleFileNameA(nullptr, exe, MAX_PATH);
	std::string exeDir = exe;
	const size_t slash = exeDir.find_last_of("\\/");
	if (slash != std::string::npos)
		exeDir.assign(exeDir, 0, slash + 1);
	const std::string dir = exeDir + "effects";

	EffectRegistry reg;
	std::string err;
	reg.loadDirectory(dir, err);
	if (reg.size() == 0)
	{
		reg.add(srveffects::DefaultHaloSpec());
		EffectSpec ring = srveffects::DefaultHaloSpec();
		ring.id = 2;
		ring.type = EffectType::kRingWave;
		ring.typeName = "SP_RING";
		ring.ring.loopMs = 3000.0f;
		ring.ring.cycle.push_back({0.0f, 0.0f, 0.6f, 0.0f});
		ring.ring.cycle.push_back({0.25f, 0.45f, 1.6f, 1.0f});
		ring.ring.cycle.push_back({0.7f, 1.0f, 0.5f, 0.6f});
		ring.ring.cycle.push_back({1.0f, 1.2f, 0.2f, 0.0f});
		reg.add(ring);
		EffectSpec aura = srveffects::DefaultHaloSpec();
		aura.id = 3;
		aura.type = EffectType::kGroundAura;
		aura.typeName = "SP_AURA";
		for (int i = 0; i < 7; ++i)
		{
			AuraLayerSpec l;
			l.radius = 10.0f + 4.0f * i;
			l.height = 0.5f * (i + 1) / 7.0f;
			const float h = (float)i / 7.0f;
			l.rgba[0] = 0.5f + 0.5f * h;
			l.rgba[1] = 0.3f;
			l.rgba[2] = 1.0f - 0.5f * h;
			l.rgba[3] = 0.5f;
			aura.layers.push_back(l);
		}
		reg.add(aura);
	}

	WNDCLASSA wc = {};
	wc.lpfnWndProc = WndProc;
	wc.hInstance = GetModuleHandleA(nullptr);
	wc.lpszClassName = "EffectPreview";
	wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
	RegisterClassA(&wc);
	HWND hwnd = CreateWindowA("EffectPreview", "effect preview", WS_OVERLAPPEDWINDOW, 80, 80, 1100, 700,
		nullptr, nullptr, wc.hInstance, nullptr);
	if (!hwnd)
		return 1;
	ShowWindow(hwnd, SW_SHOW);

	D3D d;
	if (!InitDevice(d, hwnd, 1100, 700))
	{
		MessageBoxA(hwnd, "D3D11 init failed", "effect preview", MB_ICONERROR);
		return 1;
	}

	float yaw = 0.0f, pitch = 0.5f, dist = 150.0f;
	bool paused = false, unitProxy = true, orbiting = false, uDown = false, spaceDown = false;
	int specIndex = 0;
	double clock = 0.0;
	POINT lastMouse = {0, 0};
	MSG msg;
	bool run = true;
	DWORD last = GetTickCount();
	while (run)
	{
		while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			if (msg.message == WM_QUIT)
			{
				run = false;
				break;
			}
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
		}
		const DWORD now = GetTickCount();
		const float dt = (now - last) / 1000.0f;
		last = now;
		if (!paused)
			clock += dt;

		if (GetAsyncKeyState(VK_LBUTTON) & 0x8000)
		{
			POINT p;
			GetCursorPos(&p);
			if (orbiting)
			{
				yaw += (p.x - lastMouse.x) * 0.01f;
				pitch += (p.y - lastMouse.y) * 0.01f;
				if (pitch < -0.2f) pitch = -0.2f;
				if (pitch > 1.45f) pitch = 1.45f;
			}
			orbiting = true;
			lastMouse = p;
		}
		else
			orbiting = false;
		if (GetAsyncKeyState(VK_ESCAPE) & 0x8000)
			run = false;
		if (GetAsyncKeyState(VK_SPACE) & 0x8000)
		{
			if (!spaceDown)
				paused = !paused;
			spaceDown = true;
		}
		else
			spaceDown = false;
		if (GetAsyncKeyState('U') & 0x8000)
		{
			if (!uDown)
				unitProxy = !unitProxy;
			uDown = true;
		}
		else
			uDown = false;
		if (GetAsyncKeyState('W') & 0x8000)
			dist -= 60.0f * dt;
		if (GetAsyncKeyState('S') & 0x8000)
			dist += 60.0f * dt;
		for (int i = 0; i < 9; ++i)
			if (GetAsyncKeyState('1' + i) & 0x8000)
				specIndex = i < (int)reg.size() ? i : specIndex;
		if (dist < 20.0f) dist = 20.0f;
		if (dist > 600.0f) dist = 600.0f;

		const EffectSpec& spec = reg.all()[specIndex];

		const DirectX::XMMATRIX view = DirectX::XMMatrixLookAtLH(
			DirectX::XMVectorSet(sinf(yaw) * cosf(pitch) * dist, sinf(pitch) * dist,
			                     cosf(yaw) * cosf(pitch) * dist, 1.0f),
			DirectX::XMVectorSet(0.0f, 10.0f, 0.0f, 1.0f),
			DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
		const DirectX::XMMATRIX proj = DirectX::XMMatrixPerspectiveFovLH(1.0f, 1100.0f / 700.0f, 0.5f, 2000.0f);
		const DirectX::XMMATRIX vpm = DirectX::XMMatrixMultiply(view, proj);
		float vp[16];
		DirectX::XMStoreFloat4x4((DirectX::XMFLOAT4X4*)vp, vpm);

		const float clear[4] = {0.06f, 0.07f, 0.09f, 1.0f};
		d.ctx->OMSetRenderTargets(1, &d.rtv, nullptr);
		d.ctx->ClearRenderTargetView(d.rtv, clear);
		D3D11_VIEWPORT v = {0, 0, 1100.0f, 700.0f, 0.0f, 1.0f};
		d.ctx->RSSetViewports(1, &v);

		if (unitProxy)
		{
			const float c[4] = {0.6f, 0.6f, 0.65f, 0.5f};
			Quad q;
			BuildBillboard(q, 1.6f, 6.0f, 6.0f);
			DrawOne(d, q, vp, c);
		}

		if (spec.type == EffectType::kGroundAura)
		{
			for (size_t i = 0; i < spec.layers.size(); ++i)
			{
				const AuraLayerSpec& l = spec.layers[i];
				const float radius = l.radius > 0.0f ? l.radius : spec.ring.radius;
				const float y = l.height * (spec.ring.height > 0.0f ? spec.ring.height * 2.0f : 24.0f);
				Quad q;
				BuildRing(q, radius, y);
				DrawOne(d, q, vp, l.rgba);
			}
		}
		else
		{
			float radius = 0, height = 0, alpha = 0;
			RingState(spec, clock, radius, height, alpha);
			Quad q;
			BuildRing(q, radius, height);
			const float c[4] = {spec.ring.rgba[0], spec.ring.rgba[1], spec.ring.rgba[2], alpha};
			DrawOne(d, q, vp, c);
		}

		d.swap->Present(1, 0);

		char title[256];
		snprintf(title, sizeof title, "effect preview - [%d] %s%s%s %s", spec.id, spec.typeName.c_str(),
			err.empty() ? "" : " (built-in)", paused ? " (paused)" : "", err.empty() ? "" : err.c_str());
		SetWindowTextA(hwnd, title);
		Sleep(16);
	}

	Release(d);
	return 0;
}
