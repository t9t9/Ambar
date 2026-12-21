#pragma once

#include <windows.h>
#include <wrl/client.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include "mesh.hpp"
#include <wincodec.h>
#include <filesystem>
#include <fstream>
#include <sstream>

using Microsoft::WRL::ComPtr;
using namespace DirectX;
namespace fs = std::filesystem;
std::ofstream logFile;
void check(HRESULT h, const char* what) {
    if (FAILED(h)) {
        char s[256];
        sprintf_s(s, "%s (0x%08X)", what, (u32)h);
        throw std::runtime_error(s);
    }
}
XMVECTOR xm(V a) {
    return XMVectorSet(a.x, a.y, a.z, 0);
}
struct Frame {
    XMFLOAT4X4 vp, inverse, sun;
    XMFLOAT4 eye, right, up, forward, hero, pixel, pass;
};
struct Target {
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11DepthStencilView> dsv;
    int w{}, h{};
};
struct Buffers {
    ComPtr<ID3D11Buffer> vertices, indices, lights;
    vector<Batch> batches;
    u32 count{}, lamps{};
};
struct Camera {
    V p, dir;
    float fov;
};
struct Renderer {
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGISwapChain> chain;
    ComPtr<ID3D11InputLayout> layout, lampLayout;
    ComPtr<ID3D11VertexShader> geoVS, shadowVS, fullVS, lightVS;
    ComPtr<ID3D11PixelShader> material, lighting, lights, down, up, tonemap;
    ComPtr<ID3D11SamplerState> linear, repeat, comparison;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11BlendState> add;
    ComPtr<ID3D11Buffer> cb;
    ComPtr<ID3D11ShaderResourceView> noise;
    ComPtr<ID3D11DepthStencilState> reverseDepth;
    Target card, overlay;
    bool showOverlay = false;
    std::pair<std::wstring, std::wstring> previousText;
    void hud(std::pair<std::wstring, std::wstring> text) {
        constexpr int w = 1024, h = 122;
        if (!card.texture)
            card = target(w, h, DXGI_FORMAT_R8G8B8A8_UNORM);
        else if (text == previousText)
            return;
        previousText = text;
        vector<u32> out(w * h);
        if (!text.first.empty()) {
            HDC dc = CreateCompatibleDC(nullptr);
            BITMAPINFO bi{};
            bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
            void* raw = nullptr;
            auto bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &raw, nullptr, 0);
            auto old = SelectObject(dc, bmp);
            memset(raw, 0, w * h * 4);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            auto label = [&](const std::wstring& s, int y, int sz) {
                HFONT f = CreateFontW(-sz, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0,
                                      ANTIALIASED_QUALITY, 0, L"Pretendard");
                auto before = SelectObject(dc, f);
                SIZE size{};
                GetTextExtentPoint32W(dc, s.c_str(), int(s.size()), &size);
                if (size.cx > w - 64) {
                    SelectObject(dc, before);
                    DeleteObject(f);
                    f = CreateFontW(-int(sz * (w - 80) / size.cx), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Pretendard");
                    SelectObject(dc, f);
                }
                RECT r{12, y, w - 12, y + 48};
                DrawTextW(dc, s.c_str(), -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
                SelectObject(dc, before);
                DeleteObject(f);
            };
            label(text.first, 10, 32);
            label(text.second, 60, 24);
            GdiFlush();
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    int i = y * w + x;
                    int dx = max(0, 22 - min(x, w - 1 - x)), dy = max(0, 22 - min(y, h - 1 - y));
                    if (dx * dx + dy * dy > 484)
                        continue;
                    float a = (static_cast<u32*>(raw)[i] & 255) / 255.f;
                    V c = mix(V{12, 13, 37}, y < 59 ? V{255, 222, 157} : V{182, 242, 246}, a);
                    if (y == 58 && abs(x - w / 2) < 130)
                        c = {75, 114, 131};
                    out[i] = u32(c.x) | (u32(c.y) << 8) | (u32(c.z) << 16) | (u32(227 + 28 * a) << 24);
                }
            SelectObject(dc, old);
            DeleteObject(bmp);
            DeleteDC(dc);
        }
        ctx->UpdateSubresource(card.texture.Get(), 0, nullptr, out.data(), w * 4, 0);
    }
    Buffers fixed, moving;
    Target depth, base, normal, hdr, output, shadow;
    std::array<Target, 6> blur;
    Frame frame{};
    int width{}, height{}, sw{}, sh{};
    V eye{}, camDir{}, camX{}, camY{};
    float tanY{}, tanX{}, scale = 1.35f;
    bool shadowReady = false;
    const void* src = nullptr;
    DWORD len{};
    void init(HWND hwnd, bool warp = false) {
        UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        D3D_FEATURE_LEVEL lvl = D3D_FEATURE_LEVEL_11_0;
        auto boot = [&](D3D_DRIVER_TYPE type) {
            return D3D11CreateDevice(nullptr, type, nullptr, flags, &lvl, 1, D3D11_SDK_VERSION, &dev, nullptr,
                                     &ctx);
        };
        if (warp || FAILED(boot(D3D_DRIVER_TYPE_HARDWARE))) {
            check(boot(D3D_DRIVER_TYPE_WARP), "D3D11 WARP");
            logFile << "Software device\n";
        }
        ComPtr<IDXGIDevice> dx;
        check(dev.As(&dx), "DXGI");
        ComPtr<IDXGIAdapter> adapter;
        check(dx->GetAdapter(&adapter), "Adapter");
        DXGI_ADAPTER_DESC ad{};
        adapter->GetDesc(&ad);
        char name[512]{};
        WideCharToMultiByte(CP_UTF8, 0, ad.Description, -1, name, 512, nullptr, nullptr);
        logFile << name << std::endl;
        if (hwnd) {
            ComPtr<IDXGIFactory> factory;
            check(adapter->GetParent(IID_PPV_ARGS(&factory)), "Factory");
            DXGI_SWAP_CHAIN_DESC sd{};
            sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            sd.SampleDesc.Count = 1;
            sd.BufferCount = 2;
            sd.OutputWindow = hwnd;
            sd.Windowed = true;
            sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
            sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            check(factory->CreateSwapChain(dev.Get(), &sd, &chain), "Swap chain");
            factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        }
        HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCE(101), RT_RCDATA);
        if (!r)
            throw std::runtime_error("Missing shaders");
        src = LockResource(LoadResource(nullptr, r));
        len = SizeofResource(nullptr, r);
        auto code = vs("sceneVS", geoVS);
        D3D11_INPUT_ELEMENT_DESC elements[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"NORMAL", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0}};
        check(dev->CreateInputLayout(elements, 4, code->GetBufferPointer(), code->GetBufferSize(), &layout),
              "Layout");
        code = vs("lightVS", lightVS);
        D3D11_INPUT_ELEMENT_DESC lampElements[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
            {"RADIUS", 0, DXGI_FORMAT_R32_FLOAT, 0, 12, D3D11_INPUT_PER_INSTANCE_DATA, 1},
            {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1},
            {"GLOW", 0, DXGI_FORMAT_R32_FLOAT, 0, 28, D3D11_INPUT_PER_INSTANCE_DATA, 1}};
        check(dev->CreateInputLayout(lampElements, 4, code->GetBufferPointer(), code->GetBufferSize(),
                                     &lampLayout),
              "Light layout");
        vs("shadowVS", shadowVS);
        vs("fullscreen", fullVS);
        ps("material", material);
        ps("shade", lighting);
        ps("illuminate", lights);
        ps("shrink", down);
        ps("expand", up);
        ps("finish", tonemap);
        D3D11_RASTERIZER_DESC rs{};
        rs.CullMode = D3D11_CULL_NONE;
        rs.FillMode = D3D11_FILL_SOLID;
        rs.DepthClipEnable = true;
        check(dev->CreateRasterizerState(&rs, &raster), "Raster");
        ctx->RSSetState(raster.Get());
        D3D11_BLEND_DESC bs{};
        auto& b = bs.RenderTarget[0];
        b.BlendEnable = true;
        b.SrcBlend = b.DestBlend = b.SrcBlendAlpha = b.DestBlendAlpha = D3D11_BLEND_ONE;
        b.BlendOp = b.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        b.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        check(dev->CreateBlendState(&bs, &add), "Additive blending");
        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
        check(dev->CreateSamplerState(&sd, &linear), "Linear filter");
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        check(dev->CreateSamplerState(&sd, &repeat), "Repeat filter");
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        sd.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
        check(dev->CreateSamplerState(&sd, &comparison), "Shadow filter");
        ID3D11SamplerState* samplers[] = {linear.Get(), repeat.Get(), comparison.Get()};
        ctx->PSSetSamplers(0, 3, samplers);
        D3D11_BUFFER_DESC d{};
        d.ByteWidth = sizeof(Frame);
        d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        check(dev->CreateBuffer(&d, nullptr, &cb), "Frame parameters");
        ctx->VSSetConstantBuffers(0, 1, cb.GetAddressOf());
        ctx->PSSetConstantBuffers(0, 1, cb.GetAddressOf());
        Random rand;
        vector<u32> data(256 * 256);
        for (auto& i : data)
            i = rand.next();
        D3D11_TEXTURE2D_DESC tex{};
        tex.Width = tex.Height = 256;
        tex.MipLevels = tex.ArraySize = tex.SampleDesc.Count = 1;
        tex.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        tex.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA d0{data.data(), 1024, 0};
        ComPtr<ID3D11Texture2D> tmp;
        check(dev->CreateTexture2D(&tex, &d0, &tmp), "Noise");
        check(dev->CreateShaderResourceView(tmp.Get(), nullptr, &noise), "Noise SRV");
        D3D11_DEPTH_STENCIL_DESC ds{};
        ds.DepthEnable = TRUE;
        ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        ds.DepthFunc = D3D11_COMPARISON_GREATER;
        check(dev->CreateDepthStencilState(&ds, &reverseDepth), "Reverse depth");
        shadow = target(4096, 4096, DXGI_FORMAT_R32_TYPELESS);
    }
    ComPtr<ID3DBlob> compile(const char* entry, const char* profile) {
        ComPtr<ID3DBlob> code, err;
        auto hr = D3DCompile(src, len, "ambar.hlsl", nullptr, nullptr, entry, profile,
                             D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
        if (err && FAILED(hr))
            throw std::runtime_error((const char*)err->GetBufferPointer());
        check(hr, entry);
        return code;
    }
    ComPtr<ID3DBlob> vs(const char* name, ComPtr<ID3D11VertexShader>& shader) {
        auto code = compile(name, "vs_5_0");
        check(dev->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shader),
              name);
        return code;
    }
    void ps(const char* name, ComPtr<ID3D11PixelShader>& shader) {
        auto code = compile(name, "ps_5_0");
        check(dev->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shader),
              name);
    }
    Target target(int w, int h, DXGI_FORMAT format = DXGI_FORMAT_R16G16B16A16_FLOAT) {
        Target a;
        a.w = w;
        a.h = h;
        bool isDepth = format == DXGI_FORMAT_R32_TYPELESS;
        D3D11_TEXTURE2D_DESC d{};
        d.Width = w;
        d.Height = h;
        d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1;
        d.BindFlags =
            D3D11_BIND_SHADER_RESOURCE | (isDepth ? D3D11_BIND_DEPTH_STENCIL : D3D11_BIND_RENDER_TARGET);
        d.Format = format;
        check(dev->CreateTexture2D(&d, nullptr, &a.texture), "Target texture");
        D3D11_SHADER_RESOURCE_VIEW_DESC s{};
        s.Format = isDepth ? DXGI_FORMAT_R32_FLOAT : format;
        s.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        s.Texture2D.MipLevels = 1;
        check(dev->CreateShaderResourceView(a.texture.Get(), &s, &a.srv), "Target SRV");
        if (isDepth) {
            D3D11_DEPTH_STENCIL_VIEW_DESC v{};
            v.Format = DXGI_FORMAT_D32_FLOAT;
            v.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
            check(dev->CreateDepthStencilView(a.texture.Get(), &v, &a.dsv), "Depth view");
        } else
            check(dev->CreateRenderTargetView(a.texture.Get(), nullptr, &a.rtv), "Color view");
        return a;
    }
    void resize(int w, int h, float factor) {
        if (w < 4 || h < 4)
            return;
        unbind();
        bool different = width != w || height != h;
        width = w;
        height = h;
        scale = factor;
        sw = int(w * factor + .5f);
        sh = int(h * factor + .5f);
        if (chain && different)
            check(chain->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0), "Resize");
        output = target(w, h, DXGI_FORMAT_R8G8B8A8_UNORM);
        depth = target(sw, sh, DXGI_FORMAT_R32_TYPELESS);
        base = target(sw, sh);
        normal = target(sw, sh, DXGI_FORMAT_R10G10B10A2_UNORM);
        hdr = target(sw, sh);
        for (auto& b : blur) {
            w = max(1, w / 2);
            h = max(1, h / 2);
            b = target(w, h);
        }
    }
    void buffer(ComPtr<ID3D11Buffer>& ptr, const void* mem, u32 bytes, u32 flags, bool dynamic) {
        if (!bytes)
            return;
        D3D11_BUFFER_DESC d{};
        if (ptr)
            ptr->GetDesc(&d);
        if (!dynamic || d.ByteWidth < bytes) {
            ptr.Reset();
            d.ByteWidth = dynamic ? bytes + bytes / 2 : bytes;
            d.BindFlags = flags;
            d.Usage = dynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE;
            d.CPUAccessFlags = dynamic ? D3D11_CPU_ACCESS_WRITE : 0;
            D3D11_SUBRESOURCE_DATA init{mem, 0, 0};
            check(dev->CreateBuffer(&d, dynamic ? nullptr : &init, &ptr), "Geometry buffer");
        }
        if (dynamic) {
            D3D11_MAPPED_SUBRESOURCE m{};
            check(ctx->Map(ptr.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m), "Stream geometry");
            memcpy(m.pData, mem, bytes);
            ctx->Unmap(ptr.Get(), 0);
        }
    }
    void upload(Buffers& b, const Mesh& m, bool stream) {
        buffer(b.vertices, m.v.data(), u32(m.v.size() * sizeof(Vertex)), D3D11_BIND_VERTEX_BUFFER, stream);
        buffer(b.indices, m.ix.data(), u32(m.ix.size() * 4), D3D11_BIND_INDEX_BUFFER, stream);
        buffer(b.lights, m.lights.data(), u32(m.lights.size() * sizeof(Light)), D3D11_BIND_VERTEX_BUFFER,
               stream);
        b.count = (u32)m.ix.size();
        b.lamps = (u32)m.lights.size();
        b.batches = m.batches;
    }
    void constants() { ctx->UpdateSubresource(cb.Get(), 0, nullptr, &frame, 0, 0); }
    void viewport(const Target& t) {
        D3D11_VIEWPORT v{0, 0, float(t.w), float(t.h), 0, 1};
        ctx->RSSetViewports(1, &v);
    }
    void unbind() {
        ID3D11ShaderResourceView* nulls[6]{};
        ctx->PSSetShaderResources(0, 6, nulls);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }
    void draw(const Buffers& b, bool sun = false) {
        u32 stride = sizeof(Vertex), offset = 0;
        ctx->IASetVertexBuffers(0, 1, b.vertices.GetAddressOf(), &stride, &offset);
        ctx->IASetIndexBuffer(b.indices.Get(), DXGI_FORMAT_R32_UINT, 0);
        if (b.batches.empty()) {
            ctx->DrawIndexed(b.count, 0, 0);
            return;
        }
        for (const Batch& batch : b.batches) {
            V delta = batch.center - eye;
            float r = batch.radius;
            if (!sun) {
                float depthZ = dot(delta, camDir);
                if (depthZ < -r || depthZ > batch.range + r ||
                    fabsf(dot(delta, camX)) > depthZ * tanX + r * sqrtf(1 + tanX * tanX) ||
                    fabsf(dot(delta, camY)) > depthZ * tanY + r * sqrtf(1 + tanY * tanY))
                    continue;
            }
            ctx->DrawIndexed(batch.count, batch.start, 0);
        }
    }
    void light(const Buffers& b) {
        if (!b.lamps)
            return;
        u32 stride = sizeof(Light), offset = 0;
        ctx->IASetVertexBuffers(0, 1, b.lights.GetAddressOf(), &stride, &offset);
        ctx->DrawInstanced(4, b.lamps, 0, 0);
    }
    void post(Target& dst, Target& input, ID3D11PixelShader* fx, float level, bool blend = false) {
        unbind();
        viewport(dst);
        frame.pass = {1.f / input.w, 1.f / input.h, level, .72f};
        constants();
        ctx->OMSetRenderTargets(1, dst.rtv.GetAddressOf(), nullptr);
        ctx->OMSetBlendState(blend ? add.Get() : nullptr, nullptr, ~0u);
        ctx->PSSetShaderResources(0, 1, input.srv.GetAddressOf());
        if (fx == tonemap.Get()) {
            ctx->PSSetShaderResources(5, 1, blur[0].srv.GetAddressOf());
            ctx->PSSetShaderResources(1, 1, (showOverlay ? overlay : card).srv.GetAddressOf());
        }
        ctx->PSSetShader(fx, nullptr, 0);
        ctx->Draw(3, 0);
    }
    void render(Camera c, Player a, float time, const Mesh& dynamic) {
        upload(moving, dynamic, true);
        eye = c.p;
        camDir = unit(c.dir);
        camX = flat(camDir.right());
        camY = cross(camDir, camX);
        tanY = tanf(c.fov * .5f);
        tanX = tanY * sw / sh;
        XMMATRIX vp = XMMatrixLookToLH(xm(eye), xm(camDir), xm(Y)) *
                      XMMatrixPerspectiveFovLH(c.fov, float(sw) / sh, 850.f, .105f);
        XMStoreFloat4x4(&frame.vp, vp);
        XMStoreFloat4x4(&frame.inverse, XMMatrixInverse(nullptr, vp));
        V sunDir = unit({-.48f, .73f, .51f});
        XMStoreFloat4x4(&frame.sun, XMMatrixLookToLH(xm(sunDir * 570), xm(-sunDir), xm(Y)) *
                                        XMMatrixOrthographicLH(580, 580, 1, 1150));
        frame.eye = {eye.x, eye.y, eye.z, time};
        frame.right = {camX.x, camX.y, camX.z, tanX};
        frame.up = {camY.x, camY.y, camY.z, tanY};
        frame.forward = {camDir.x, camDir.y, camDir.z, 0};
        frame.hero = {a.p.x, a.p.y, a.p.z, a.shadow};
        frame.pixel = {1.f / sw, 1.f / sh, float(sw), float(sh)};
        constants();
        unbind();
        ctx->OMSetBlendState(nullptr, nullptr, ~0u);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->IASetInputLayout(layout.Get());
        if (!shadowReady) {
            viewport(shadow);
            ctx->ClearDepthStencilView(shadow.dsv.Get(), D3D11_CLEAR_DEPTH, 1, 0);
            ctx->OMSetRenderTargets(0, nullptr, shadow.dsv.Get());
            ctx->VSSetShader(shadowVS.Get(), nullptr, 0);
            ctx->PSSetShader(nullptr, nullptr, 0);
            draw(fixed, true);
            shadowReady = true;
        }
        viewport(base);
        // The camera uses reversed floating-point Z. The sun retains conventional depth.
        ctx->OMSetDepthStencilState(reverseDepth.Get(), 0);
        ctx->ClearDepthStencilView(depth.dsv.Get(), D3D11_CLEAR_DEPTH, 0, 0);
        ID3D11RenderTargetView* out[] = {base.rtv.Get(), normal.rtv.Get()};
        ctx->OMSetRenderTargets(2, out, depth.dsv.Get());
        ctx->PSSetShaderResources(4, 1, noise.GetAddressOf());
        ctx->VSSetShader(geoVS.Get(), nullptr, 0);
        ctx->PSSetShader(material.Get(), nullptr, 0);
        draw(moving);
        draw(fixed);
        ctx->OMSetDepthStencilState(nullptr, 0);
        ctx->OMSetRenderTargets(1, hdr.rtv.GetAddressOf(), nullptr);
        ID3D11ShaderResourceView* inputs[] = {base.srv.Get(), normal.srv.Get(), depth.srv.Get(),
                                              shadow.srv.Get()};
        ctx->PSSetShaderResources(0, 4, inputs);
        ctx->IASetInputLayout(nullptr);
        ctx->VSSetShader(fullVS.Get(), nullptr, 0);
        ctx->PSSetShader(lighting.Get(), nullptr, 0);
        ctx->Draw(3, 0);
        ctx->OMSetBlendState(add.Get(), nullptr, ~0u);
        ctx->IASetInputLayout(lampLayout.Get());
        ctx->VSSetShader(lightVS.Get(), nullptr, 0);
        ctx->PSSetShader(lights.Get(), nullptr, 0);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        light(fixed);
        light(moving);
        ctx->IASetInputLayout(nullptr);
        ctx->VSSetShader(fullVS.Get(), nullptr, 0);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        for (int j = 0; j < int(blur.size()); j++)
            post(blur[j], j ? blur[j - 1] : hdr, down.Get(), float(j));
        for (int j = (int)blur.size() - 1; j > 0; j--)
            post(blur[j - 1], blur[j], up.Get(), float(j), true);
        post(output, hdr, tonemap.Get(), showOverlay ? 1.f : 0.f);
        unbind();
    }
    void present() {
        ComPtr<ID3D11Texture2D> swap;
        check(chain->GetBuffer(0, IID_PPV_ARGS(&swap)), "Back buffer");
        ctx->CopyResource(swap.Get(), output.texture.Get());
        swap.Reset();
        check(chain->Present(1, 0), "Present");
    }
    ComPtr<ID3D11Texture2D> streamFrame;
    void writeFrame(HANDLE pipe) {
        if (!streamFrame) {
            D3D11_TEXTURE2D_DESC d{};
            output.texture->GetDesc(&d);
            d.BindFlags = 0;
            d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            d.Usage = D3D11_USAGE_STAGING;
            check(dev->CreateTexture2D(&d, nullptr, &streamFrame), "Video staging");
        }
        ctx->CopyResource(streamFrame.Get(), output.texture.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        check(ctx->Map(streamFrame.Get(), 0, D3D11_MAP_READ, 0, &mapped), "Movie readback");
        auto write = [&](const BYTE* p, DWORD size) {
            DWORD done = 0;
            if (!WriteFile(pipe, p, size, &done, nullptr) || done != size)
                throw std::runtime_error("Video pipe closed");
        };
        auto data = (const BYTE*)mapped.pData;
        if (mapped.RowPitch == 4u * width)
            write(data, 4 * width * height);
        else
            for (int j = 0; j < height; j++)
                write(data + mapped.RowPitch * j, 4 * width);
        ctx->Unmap(streamFrame.Get(), 0);
    }
    void save(const fs::path& path) {
        D3D11_TEXTURE2D_DESC d{};
        output.texture->GetDesc(&d);
        d.BindFlags = 0;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        d.Usage = D3D11_USAGE_STAGING;
        ComPtr<ID3D11Texture2D> tmp;
        check(dev->CreateTexture2D(&d, nullptr, &tmp), "Readback");
        ctx->CopyResource(tmp.Get(), output.texture.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        check(ctx->Map(tmp.Get(), 0, D3D11_MAP_READ, 0, &mapped), "Capture");
        ComPtr<IWICImagingFactory> wic;
        check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)),
              "WIC");
        ComPtr<IWICStream> stream;
        check(wic->CreateStream(&stream), "Stream");
        check(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE), "Screenshot file");
        ComPtr<IWICBitmapEncoder> enc;
        check(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc), "PNG");
        check(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache), "PNG init");
        ComPtr<IWICBitmapFrameEncode> png;
        check(enc->CreateNewFrame(&png, nullptr), "PNG frame");
        check(png->Initialize(nullptr), "Frame init");
        check(png->SetSize(width, height), "PNG size");
        WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
        check(png->SetPixelFormat(&format), "PNG format");
        vector<BYTE> pixels(size_t(width) * height * 4);
        for (int y = 0; y < height; y++) {
            auto row = static_cast<const BYTE*>(mapped.pData) + mapped.RowPitch * y;
            auto dst = pixels.data() + size_t(width) * y * 4;
            for (int x = 0; x < width; x++, dst += 4, row += 4) {
                dst[0] = row[2];
                dst[1] = row[1];
                dst[2] = row[0];
                dst[3] = 255;
            }
        }
        ctx->Unmap(tmp.Get(), 0);
        check(png->WritePixels(height, width * 4, (UINT)pixels.size(), pixels.data()), "PNG pixels");
        check(png->Commit(), "Finish frame");
        check(enc->Commit(), "Finish PNG");
        logFile << "Captured " << path.filename().string() << std::endl;
    }
};
