#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "psapi.lib")

using Microsoft::WRL::ComPtr;
using namespace DirectX;

constexpr wchar_t kVersion[] = L"0.0.7";
constexpr UINT kInstanceCount = 12000;
constexpr UINT kParticleCount = 14000;
constexpr UINT kLatitudeSegments = 8;
constexpr UINT kLongitudeSegments = 12;
constexpr UINT kFrameHistory = 240;

struct Vertex { XMFLOAT3 position; XMFLOAT3 normal; };
struct Instance { XMFLOAT4 positionScale; XMFLOAT4 colorPhase; };
struct ParticleVertex { XMFLOAT2 corner; XMFLOAT2 uv; };
struct ParticleInstance { XMFLOAT4 positionSize; XMFLOAT4 colorPhase; };
struct FrameConstants { XMFLOAT4X4 viewProjection; float time; float pad[3]; };

class BenchRenderer {
public:
    bool Initialize(HWND hwnd) {
        hwnd_ = hwnd;
        RECT rc{}; GetClientRect(hwnd_, &rc);
        width_ = (std::max)(1L, rc.right - rc.left);
        height_ = (std::max)(1L, rc.bottom - rc.top);

        DXGI_SWAP_CHAIN_DESC sc{};
        sc.BufferCount = 2;
        sc.BufferDesc.Width = width_;
        sc.BufferDesc.Height = height_;
        sc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sc.OutputWindow = hwnd_;
        sc.SampleDesc.Count = 1;
        sc.Windowed = TRUE;
        sc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
        D3D_FEATURE_LEVEL obtained{};
        HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            levels, ARRAYSIZE(levels), D3D11_SDK_VERSION, &sc, &swap_, &device_, &obtained, &context_);
        if (FAILED(hr)) {
            hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
                levels, ARRAYSIZE(levels), D3D11_SDK_VERSION, &sc, &swap_, &device_, &obtained, &context_);
            warp_ = SUCCEEDED(hr);
        }
        if (FAILED(hr)) return Error(L"Не удалось создать D3D11 device.", hr);
        featureLevel_ = obtained;

        ComPtr<IDXGIDevice> dxgi;
        ComPtr<IDXGIAdapter> adapter;
        if (SUCCEEDED(device_.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter))) adapter.As(&adapter3_);

        if (!CreateTargets() || !CreateGeometry() || !CreateShaders() || !CreateBloom() || !CreateParticleSystem() || !CreateStates() || !CreateGpuQueries()) return false;
        start_ = clock::now();
        lastFrame_ = start_;
        sample_ = start_;
        FILETIME a{}, b{}, c{}, d{};
        if (GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d)) previousCpu_ = FileTime(c) + FileTime(d);
        return true;
    }

    bool Healthy() const { return healthy_; }
    void ToggleBloom() { bloomEnabled_ = !bloomEnabled_; }
    void ToggleCinematicFx() { cinematicFxEnabled_ = !cinematicFxEnabled_; }
    void ToggleParticles() { particlesEnabled_ = !particlesEnabled_; }
    void CopyStats() { CopyStatsToClipboard(); }

    void Resize(UINT w, UINT h) {
        if (!swap_ || !w || !h) return;
        width_ = w; height_ = h;
        context_->OMSetRenderTargets(0, nullptr, nullptr);
        rtv_.Reset(); backBuffer_.Reset(); sceneRtv_.Reset(); sceneSrv_.Reset(); sceneTexture_.Reset();
        bloomRtvA_.Reset(); bloomSrvA_.Reset(); bloomTexA_.Reset(); bloomRtvB_.Reset(); bloomSrvB_.Reset(); bloomTexB_.Reset();
        dsv_.Reset(); depth_.Reset();
        HRESULT hr = swap_->ResizeBuffers(0, width_, height_, DXGI_FORMAT_UNKNOWN, 0);
        if (FAILED(hr)) { healthy_ = false; Error(L"ResizeBuffers завершился ошибкой.", hr); return; }
        if (!CreateTargets()) healthy_ = false;
    }

    void Render() {
        if (!healthy_ || !context_ || !rtv_ || !width_ || !height_) return;
        const auto now = clock::now();
        const double dt = std::chrono::duration<double, std::milli>(now - lastFrame_).count();
        lastFrame_ = now;
        if (dt > 0.0 && dt < 60000.0) {
            history_[historyWrite_] = dt;
            historyWrite_ = (historyWrite_ + 1) % history_.size();
            historyCount_ = (std::min)(historyCount_ + 1, history_.size());
        }

        const float t = std::chrono::duration<float>(now - start_).count();
        XMMATRIX view = XMMatrixLookAtLH(XMVectorSet(0.0f, 34.0f, -44.0f, 1.0f),
            XMVectorSet(0.0f, 0.0f, 105.0f, 1.0f), XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
        XMMATRIX projection = XMMatrixPerspectiveFovLH(XMConvertToRadians(62.0f),
            static_cast<float>(width_) / static_cast<float>(height_), 0.1f, 650.0f);
        XMMATRIX vp = XMMatrixTranspose(view * projection);
        FrameConstants fc{};
        XMStoreFloat4x4(&fc.viewProjection, vp);
        fc.time = t;
        fc.pad[0] = cinematicFxEnabled_ ? 1.0f : 0.0f;
        context_->UpdateSubresource(frameBuffer_.Get(), 0, nullptr, &fc, 0, 0);
        BeginGpuTimer();

        const float clear[4] = { 0.012f, 0.020f, 0.045f, 1.0f };
        context_->ClearRenderTargetView(sceneRtv_.Get(), clear);
        context_->ClearDepthStencilView(dsv_.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
        ID3D11RenderTargetView* target = sceneRtv_.Get();
        context_->OMSetRenderTargets(1, &target, dsv_.Get());
        D3D11_VIEWPORT vpPort{ 0, 0, static_cast<float>(width_), static_cast<float>(height_), 0, 1 };
        context_->RSSetViewports(1, &vpPort);
        context_->RSSetState(raster_.Get());
        context_->OMSetDepthStencilState(depthState_.Get(), 0);

        ID3D11Buffer* buffers[] = { vertexBuffer_.Get(), instanceBuffer_.Get() };
        UINT strides[] = { sizeof(Vertex), sizeof(Instance) };
        UINT offsets[] = { 0, 0 };
        context_->IASetVertexBuffers(0, 2, buffers, strides, offsets);
        context_->IASetInputLayout(inputLayout_.Get());
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context_->VSSetShader(vs_.Get(), nullptr, 0);
        context_->PSSetShader(ps_.Get(), nullptr, 0);
        ID3D11Buffer* cb = frameBuffer_.Get();
        context_->VSSetConstantBuffers(0, 1, &cb);
        context_->PSSetConstantBuffers(0, 1, &cb);
        context_->DrawInstanced(vertexCount_, kInstanceCount, 0, 0);
        if (particlesEnabled_) DrawParticles();
        RunBloom();
        EndGpuTimer();

        // VSync deliberately disabled: this is an uncapped performance experiment.
        HRESULT hr = swap_->Present(0, 0);
        if (FAILED(hr)) { healthy_ = false; Error(L"Present завершился ошибкой.", hr); return; }
        PollGpuTimer();
        UpdateStats();
    }

    std::wstring InitialTitle() const {
        DXGI_ADAPTER_DESC desc{};
        std::wstring gpu = L"GPU не определён";
        ComPtr<IDXGIDevice> dxgi; ComPtr<IDXGIAdapter> adapter;
        if (SUCCEEDED(device_.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&desc)))
            gpu = desc.Description;
        std::wstringstream s;
        s << L"X-Engine Alpha " << kVersion << L" | Dynamic Lighting + FX Stress Test | " << gpu
          << L" | " << kInstanceCount << L" objects + " << kParticleCount << L" particles | " << (warp_ ? L"WARP" : L"D3D11");
        return s.str();
    }

private:
    using clock = std::chrono::steady_clock;
    static ULONGLONG FileTime(const FILETIME& f) {
        ULARGE_INTEGER x{}; x.LowPart = f.dwLowDateTime; x.HighPart = f.dwHighDateTime; return x.QuadPart;
    }

    bool CreateTargets() {
        ComPtr<ID3D11Texture2D> back;
        HRESULT hr = swap_->GetBuffer(0, IID_PPV_ARGS(&back));
        if (FAILED(hr)) return Error(L"Не удалось получить back buffer.", hr);
        backBuffer_ = back;
        hr = device_->CreateRenderTargetView(back.Get(), nullptr, &rtv_);
        if (FAILED(hr)) return Error(L"Не удалось создать RTV.", hr);
        D3D11_TEXTURE2D_DESC sd{};
        sd.Width=width_; sd.Height=height_; sd.MipLevels=1; sd.ArraySize=1; sd.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd.SampleDesc.Count=1; sd.Usage=D3D11_USAGE_DEFAULT; sd.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        hr=device_->CreateTexture2D(&sd,nullptr,&sceneTexture_); if(FAILED(hr)) return Error(L"Scene texture failed.",hr);
        hr=device_->CreateRenderTargetView(sceneTexture_.Get(),nullptr,&sceneRtv_); if(FAILED(hr)) return Error(L"Scene RTV failed.",hr);
        hr=device_->CreateShaderResourceView(sceneTexture_.Get(),nullptr,&sceneSrv_); if(FAILED(hr)) return Error(L"Scene SRV failed.",hr);
        if(!CreateBloomTargets()) return false;
        D3D11_TEXTURE2D_DESC dd{};
        dd.Width = width_; dd.Height = height_; dd.MipLevels = 1; dd.ArraySize = 1;
        dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; dd.SampleDesc.Count = 1;
        dd.Usage = D3D11_USAGE_DEFAULT; dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        hr = device_->CreateTexture2D(&dd, nullptr, &depth_);
        if (FAILED(hr)) return Error(L"Не удалось создать depth texture.", hr);
        hr = device_->CreateDepthStencilView(depth_.Get(), nullptr, &dsv_);
        return SUCCEEDED(hr) || Error(L"Не удалось создать DSV.", hr);
    }

    bool CreateGeometry() {
        // Shared UV-sphere mesh: much more vertex work per instance than the 12-triangle cube in 0.0.2.
        std::vector<Vertex> vertices;
        vertices.reserve(kLatitudeSegments * kLongitudeSegments * 6);
        auto point = [](float latitude, float longitude) {
            const float ring = std::sin(latitude);
            return XMFLOAT3(ring * std::cos(longitude), std::cos(latitude), ring * std::sin(longitude));
        };
        for (UINT y = 0; y < kLatitudeSegments; ++y) {
            const float v0 = XM_PI * static_cast<float>(y) / kLatitudeSegments;
            const float v1 = XM_PI * static_cast<float>(y + 1) / kLatitudeSegments;
            for (UINT x = 0; x < kLongitudeSegments; ++x) {
                const float u0 = XM_2PI * static_cast<float>(x) / kLongitudeSegments;
                const float u1 = XM_2PI * static_cast<float>(x + 1) / kLongitudeSegments;
                const XMFLOAT3 p00 = point(v0, u0), p01 = point(v0, u1);
                const XMFLOAT3 p10 = point(v1, u0), p11 = point(v1, u1);
                // Triangle winding is outward; normals are the unit-sphere positions.
                vertices.push_back({p00, p00}); vertices.push_back({p01, p01}); vertices.push_back({p10, p10});
                vertices.push_back({p10, p10}); vertices.push_back({p01, p01}); vertices.push_back({p11, p11});
            }
        }
        vertexCount_ = static_cast<UINT>(vertices.size());
        D3D11_BUFFER_DESC vd{}; vd.ByteWidth = static_cast<UINT>(vertices.size()*sizeof(Vertex));
        vd.Usage = D3D11_USAGE_IMMUTABLE; vd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA vi{ vertices.data(), 0, 0 };
        HRESULT hr = device_->CreateBuffer(&vd, &vi, &vertexBuffer_);
        if (FAILED(hr)) return Error(L"Не удалось создать vertex buffer.", hr);

        std::vector<Instance> instances; instances.reserve(kInstanceCount);
        for (UINT i=0; i<kInstanceCount; ++i) {
            const UINT col = i % 120, row = i / 120;
            const float x = (static_cast<float>(col)-59.5f)*1.65f;
            const float z = 5.0f + static_cast<float>(row)*2.15f;
            const float y = 0.8f + 0.65f*std::sin(static_cast<float>(i)*0.37f);
            const float scale = 0.52f + 0.20f*(0.5f+0.5f*std::sin(static_cast<float>(i)*0.19f));
            const float hue = static_cast<float>(i%11)/10.0f;
            XMFLOAT4 color(0.12f+0.18f*hue, 0.28f+0.38f*(1.0f-hue), 0.48f+0.45f*hue, 0);
            instances.push_back({XMFLOAT4(x,y,z,scale), XMFLOAT4(color.x,color.y,color.z,static_cast<float>(i)*0.17f)});
        }
        D3D11_BUFFER_DESC id{}; id.ByteWidth = static_cast<UINT>(instances.size()*sizeof(Instance));
        id.Usage = D3D11_USAGE_IMMUTABLE; id.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA ii{ instances.data(), 0, 0 };
        hr = device_->CreateBuffer(&id, &ii, &instanceBuffer_);
        return SUCCEEDED(hr) || Error(L"Не удалось создать instance buffer.", hr);
    }

    bool CreateShaders() {
        static const char* source = R"(
cbuffer Frame : register(b0) { row_major float4x4 viewProjection; float time; float3 pad; };
struct VSIn {
    float3 position : POSITION; float3 normal : NORMAL;
    float4 positionScale : INSTANCEPOS; float4 colorPhase : COLOR;
};
struct VSOut {
    float4 position : SV_POSITION;
    float3 world : TEXCOORD0;
    float3 normal : NORMAL;
    float3 color : COLOR;
    float fog : TEXCOORD1;
};
VSOut VSMain(VSIn v) {
    VSOut o;
    float a = time * 0.28 + v.colorPhase.w;
    float s = sin(a), c = cos(a);
    float3 local = v.position * v.positionScale.w;
    float3 rotated = float3(local.x*c-local.z*s, local.y, local.x*s+local.z*c);
    float3 world = v.positionScale.xyz + rotated;
    world.y += sin(time*1.35 + v.colorPhase.w + world.x*0.035) * 0.20;
    o.position = mul(viewProjection, float4(world,1));
    o.world = world;
    o.normal = normalize(float3(v.normal.x*c-v.normal.z*s, v.normal.y, v.normal.x*s+v.normal.z*c));
    o.color = v.colorPhase.rgb;
    o.fog = saturate((world.z-30.0)/220.0);
    return o;
}
float3 pointLight(float3 world, float3 normal, float3 viewDir, float3 lightPos, float3 lightColor, float radius) {
    float3 delta = lightPos - world;
    float distanceToLight = length(delta);
    float3 L = delta / max(distanceToLight, 0.001);
    float attenuation = saturate(1.0 - distanceToLight / radius);
    attenuation *= attenuation;
    float diffuse = saturate(dot(normal, L));
    float3 H = normalize(L + viewDir);
    float specular = pow(saturate(dot(normal, H)), 28.0) * 0.65;
    return lightColor * (diffuse * 0.85 + specular) * attenuation;
}
float4 PSMain(VSOut i) : SV_TARGET {
    float3 N = normalize(i.normal);
    float3 V = normalize(float3(0.0, 38.0, -55.0) - i.world);
    float3 ambient = i.color * float3(0.19, 0.23, 0.31);
    float3 lighting = ambient;
    float t = time;
    float3 lightA = float3(-28.0 + sin(t*0.72)*24.0, 16.0 + cos(t*0.9)*5.0, 34.0 + cos(t*0.48)*20.0);
    float3 lightB = float3(30.0 + cos(t*0.55)*22.0, 13.0 + sin(t*0.8)*6.0, 108.0 + sin(t*0.4)*24.0);
    float3 lightC = float3(sin(t*0.33)*18.0, 26.0 + cos(t*0.65)*7.0, 185.0);
    float3 lightD = float3(cos(t*0.28)*38.0, 8.0 + sin(t*0.7)*3.0, 68.0);
    lighting += pointLight(i.world,N,V,lightA,float3(0.22,0.52,1.0),110.0);
    lighting += pointLight(i.world,N,V,lightB,float3(0.10,1.0,0.56),105.0);
    lighting += pointLight(i.world,N,V,lightC,float3(1.0,0.24,0.10),130.0);
    lighting += pointLight(i.world,N,V,lightD,float3(0.72,0.22,1.0),92.0);
    float ndv = saturate(dot(N,V));
    float fresnel = pow(1.0 - ndv, 3.2);
    float pulse = 0.78 + 0.22*sin(t*2.0 + i.world.x*0.07 + i.world.z*0.04);
    float3 emission = fresnel * float3(0.16,0.38,0.92) * pulse;
    float3 color = i.color * lighting + emission;
    float micro = 0.965 + 0.035*sin(i.world.x*7.0 + i.world.y*11.0 + i.world.z*4.0);
    color *= micro;
    float rim = pow(1.0 - ndv, 7.0);
    color += rim * float3(0.08,0.22,0.48);
    color = lerp(color, float3(0.008,0.018,0.052), i.fog);
    // Soft highlight compression; emissive rim approximates glow without a blur pass.
    color = color / (1.0 + color);
    color = pow(saturate(color), 1.0/2.2);
    return float4(color,1);
}
)";
        ComPtr<ID3DBlob> vs, ps, errors;
        HRESULT hr = D3DCompile(source, strlen(source), "XEngine03.hlsl", nullptr, nullptr,
            "VSMain", "vs_4_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vs, &errors);
        if (FAILED(hr)) return ShaderError(L"Vertex shader", errors.Get(), hr);
        errors.Reset();
        hr = D3DCompile(source, strlen(source), "XEngine02.hlsl", nullptr, nullptr,
            "PSMain", "ps_4_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &ps, &errors);
        if (FAILED(hr)) return ShaderError(L"Pixel shader", errors.Get(), hr);
        hr = device_->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&vs_);
        if (FAILED(hr)) return Error(L"Не удалось создать vertex shader.",hr);
        hr = device_->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&ps_);
        if (FAILED(hr)) return Error(L"Не удалось создать pixel shader.",hr);
        D3D11_INPUT_ELEMENT_DESC layout[] = {
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"INSTANCEPOS",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,0,D3D11_INPUT_PER_INSTANCE_DATA,1},
            {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,16,D3D11_INPUT_PER_INSTANCE_DATA,1}
        };
        hr = device_->CreateInputLayout(layout,ARRAYSIZE(layout),vs->GetBufferPointer(),vs->GetBufferSize(),&inputLayout_);
        if (FAILED(hr)) return Error(L"Не удалось создать input layout.",hr);
        D3D11_BUFFER_DESC cb{}; cb.ByteWidth=sizeof(FrameConstants); cb.Usage=D3D11_USAGE_DEFAULT; cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        hr=device_->CreateBuffer(&cb,nullptr,&frameBuffer_);
        return SUCCEEDED(hr) || Error(L"Не удалось создать constant buffer.",hr);
    }

    bool CreateParticleSystem() {
        const ParticleVertex quad[] = {
            {{-1.0f,-1.0f},{0.0f,1.0f}}, {{-1.0f,1.0f},{0.0f,0.0f}}, {{1.0f,-1.0f},{1.0f,1.0f}},
            {{1.0f,-1.0f},{1.0f,1.0f}}, {{-1.0f,1.0f},{0.0f,0.0f}}, {{1.0f,1.0f},{1.0f,0.0f}}
        };
        D3D11_BUFFER_DESC vd{}; vd.ByteWidth=sizeof(quad); vd.Usage=D3D11_USAGE_IMMUTABLE; vd.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA vi{quad,0,0};
        HRESULT hr=device_->CreateBuffer(&vd,&vi,&particleVertexBuffer_);
        if(FAILED(hr)) return Error(L"Particle vertex buffer failed.",hr);

        std::vector<ParticleInstance> particles; particles.reserve(kParticleCount);
        for(UINT i=0;i<kParticleCount;++i) {
            const float fi=static_cast<float>(i);
            const float x=std::sin(fi*12.9898f)*82.0f;
            const float y=3.0f+std::sin(fi*4.1414f)*15.0f;
            const float z=18.0f+std::fmod(fi*1.61803f,220.0f);
            const float size=0.18f+0.48f*(0.5f+0.5f*std::sin(fi*0.731f));
            const float hue=0.5f+0.5f*std::sin(fi*0.173f);
            XMFLOAT4 color(0.20f+0.20f*hue,0.55f+0.35f*(1.0f-hue),0.85f,0.34f);
            particles.push_back({XMFLOAT4(x,y,z,size),XMFLOAT4(color.x,color.y,color.z,fi*0.618f)});
        }
        D3D11_BUFFER_DESC id{}; id.ByteWidth=static_cast<UINT>(particles.size()*sizeof(ParticleInstance));
        id.Usage=D3D11_USAGE_IMMUTABLE; id.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA ii{particles.data(),0,0};
        hr=device_->CreateBuffer(&id,&ii,&particleInstanceBuffer_);
        if(FAILED(hr)) return Error(L"Particle instance buffer failed.",hr);

        static const char* src=R"PARTICLE(
cbuffer Frame:register(b0){row_major float4x4 viewProjection;float time;float3 pad;};
struct VIn { float2 corner:CORNER; float2 uv:TEXCOORD0; float4 positionSize:INSTANCEPOS; float4 colorPhase:COLOR; };
struct VOut { float4 position:SV_POSITION; float2 uv:TEXCOORD0; float4 color:COLOR; };
VOut VSMain(VIn v) {
    VOut o;
    float phase=v.colorPhase.w;
    float3 center=v.positionSize.xyz;
    center.y+=sin(time*0.72+phase)*0.85;
    center.x+=sin(time*0.31+phase*0.7)*0.32;
    float2 billboard=v.corner*v.positionSize.w;
    o.position=mul(viewProjection,float4(center+float3(billboard,0.0),1.0));
    o.uv=v.uv;
    o.color=float4(v.colorPhase.rgb,0.34);
    return o;
}
float4 PSMain(VOut i):SV_TARGET {
    float2 p=i.uv*2.0-1.0;
    float r=dot(p,p);
    float alpha=(1.0-smoothstep(0.08,1.0,r))*i.color.a;
    alpha*=alpha;
    return float4(i.color.rgb,alpha);
}
)PARTICLE";
        ComPtr<ID3DBlob> vs,ps,err;
        hr=D3DCompile(src,strlen(src),"XEngineParticles.hlsl",nullptr,nullptr,"VSMain","vs_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&vs,&err);
        if(FAILED(hr)) return ShaderError(L"Particle VS",err.Get(),hr);
        err.Reset();
        hr=D3DCompile(src,strlen(src),"XEngineParticles.hlsl",nullptr,nullptr,"PSMain","ps_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&ps,&err);
        if(FAILED(hr)) return ShaderError(L"Particle PS",err.Get(),hr);
        hr=device_->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&particleVs_);
        if(FAILED(hr)) return Error(L"Particle VS create failed.",hr);
        hr=device_->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&particlePs_);
        if(FAILED(hr)) return Error(L"Particle PS create failed.",hr);
        D3D11_INPUT_ELEMENT_DESC layout[]={
            {"CORNER",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"INSTANCEPOS",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,0,D3D11_INPUT_PER_INSTANCE_DATA,1},
            {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,16,D3D11_INPUT_PER_INSTANCE_DATA,1}
        };
        hr=device_->CreateInputLayout(layout,ARRAYSIZE(layout),vs->GetBufferPointer(),vs->GetBufferSize(),&particleInputLayout_);
        return SUCCEEDED(hr)||Error(L"Particle input layout failed.",hr);
    }

    void DrawParticles() {
        ID3D11RenderTargetView* target=sceneRtv_.Get();
        context_->OMSetRenderTargets(1,&target,dsv_.Get());
        context_->OMSetDepthStencilState(particleDepthState_.Get(),0);
        context_->OMSetBlendState(particleBlendState_.Get(),nullptr,0xffffffff);
        ID3D11Buffer* buffers[]={particleVertexBuffer_.Get(),particleInstanceBuffer_.Get()};
        UINT strides[]={sizeof(ParticleVertex),sizeof(ParticleInstance)};
        UINT offsets[]={0,0};
        context_->IASetVertexBuffers(0,2,buffers,strides,offsets);
        context_->IASetInputLayout(particleInputLayout_.Get());
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context_->VSSetShader(particleVs_.Get(),nullptr,0);
        context_->PSSetShader(particlePs_.Get(),nullptr,0);
        ID3D11Buffer* cb=frameBuffer_.Get();
        context_->VSSetConstantBuffers(0,1,&cb);
        context_->DrawInstanced(6,kParticleCount,0,0);
        context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
        context_->OMSetDepthStencilState(depthState_.Get(),0);
    }

    bool CreateBloom() {
        static const char* src = R"SHADER(
Texture2D A:register(t0); Texture2D B:register(t1); SamplerState S:register(s0);
cbuffer Frame:register(b0){row_major float4x4 viewProjection;float time;float3 fxFlags;};
struct O { float4 p:SV_POSITION; float2 uv:TEXCOORD0; };
O VS(uint id:SV_VertexID){ O o; float2 p=float2((id<<1)&2,id&2); o.uv=float2(p.x,1-p.y); o.p=float4(p*float2(2,-2)+float2(-1,1),0,1); return o; }
float4 Extract(O i):SV_TARGET { float3 c=A.Sample(S,i.uv).rgb; float l=max(c.r,max(c.g,c.b)); return float4(c*saturate((l-0.72)*2.2),1); }
float4 BlurX(O i):SV_TARGET { float2 d=float2(0.0025,0); float3 c=A.Sample(S,i.uv).rgb*0.40; c+=(A.Sample(S,i.uv+d).rgb+A.Sample(S,i.uv-d).rgb)*0.24; c+=(A.Sample(S,i.uv+d*2).rgb+A.Sample(S,i.uv-d*2).rgb)*0.06; return float4(c,1); }
float4 BlurY(O i):SV_TARGET { float2 d=float2(0,0.004); float3 c=A.Sample(S,i.uv).rgb*0.40; c+=(A.Sample(S,i.uv+d).rgb+A.Sample(S,i.uv-d).rgb)*0.24; c+=(A.Sample(S,i.uv+d*2).rgb+A.Sample(S,i.uv-d*2).rgb)*0.06; return float4(c,1); }
float hash21(float2 p){p=frac(p*float2(123.34,456.21));p+=dot(p,p+45.32);return frac(p.x*p.y);}
float4 Composite(O i):SV_TARGET {
 float2 uv=i.uv; float2 centered=uv-0.5; float edge=dot(centered,centered);
 float aberration=fxFlags.x*0.0018*smoothstep(0.08,0.42,edge);
 float3 base;
 base.r=A.Sample(S,uv+float2(aberration,0)).r;
 base.g=A.Sample(S,uv).g;
 base.b=A.Sample(S,uv-float2(aberration,0)).b;
 float3 glow=B.Sample(S,uv).rgb;
 float3 color=base+glow*0.72;
 if(fxFlags.x>0.5){
   float vignette=1.0-smoothstep(0.12,0.48,edge)*0.34;
   color*=vignette;
   float luma=dot(color,float3(0.2126,0.7152,0.0722));
   color*=lerp(float3(0.94,0.98,1.04),float3(1.035,1.005,0.97),saturate(luma*1.35));
   float grain=(hash21(floor(uv*float2(1280,720))+floor(time*24.0))-0.5)*0.018;
   color+=grain;
 }
 return float4(saturate(color),1);
}
)SHADER";
        ComPtr<ID3DBlob> vs, ps, err;
        HRESULT hr=D3DCompile(src,strlen(src),"XEngineBloom.hlsl",nullptr,nullptr,"VS","vs_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&vs,&err);
        if(FAILED(hr)) return ShaderError(L"Bloom VS",err.Get(),hr);
        hr=device_->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&bloomVs_); if(FAILED(hr)) return Error(L"Bloom VS create failed.",hr);
        auto compile=[&](const char* entry,ComPtr<ID3D11PixelShader>& out)->bool { ComPtr<ID3DBlob> b,e; HRESULT h=D3DCompile(src,strlen(src),"XEngineBloom.hlsl",nullptr,nullptr,entry,"ps_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&b,&e); if(FAILED(h)) return ShaderError(L"Bloom PS",e.Get(),h); h=device_->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&out); return SUCCEEDED(h)||Error(L"Bloom PS create failed.",h); };
        if(!compile("Extract",bloomExtract_)||!compile("BlurX",bloomBlurX_)||!compile("BlurY",bloomBlurY_)||!compile("Composite",bloomComposite_)) return false;
        D3D11_SAMPLER_DESC sd{}; sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR; sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP; sd.MaxLOD=D3D11_FLOAT32_MAX;
        hr=device_->CreateSamplerState(&sd,&bloomSampler_); return SUCCEEDED(hr)||Error(L"Bloom sampler failed.",hr);
    }

    bool CreateBloomTargets() {
        D3D11_TEXTURE2D_DESC d{}; d.Width=(std::max)(1u,width_/2); d.Height=(std::max)(1u,height_/2); d.MipLevels=1; d.ArraySize=1; d.Format=DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count=1; d.Usage=D3D11_USAGE_DEFAULT; d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        HRESULT h=device_->CreateTexture2D(&d,nullptr,&bloomTexA_); if(FAILED(h)) return Error(L"Bloom texture A failed.",h);
        h=device_->CreateRenderTargetView(bloomTexA_.Get(),nullptr,&bloomRtvA_); if(FAILED(h)) return Error(L"Bloom RTV A failed.",h);
        h=device_->CreateShaderResourceView(bloomTexA_.Get(),nullptr,&bloomSrvA_); if(FAILED(h)) return Error(L"Bloom SRV A failed.",h);
        h=device_->CreateTexture2D(&d,nullptr,&bloomTexB_); if(FAILED(h)) return Error(L"Bloom texture B failed.",h);
        h=device_->CreateRenderTargetView(bloomTexB_.Get(),nullptr,&bloomRtvB_); if(FAILED(h)) return Error(L"Bloom RTV B failed.",h);
        h=device_->CreateShaderResourceView(bloomTexB_.Get(),nullptr,&bloomSrvB_); return SUCCEEDED(h)||Error(L"Bloom SRV B failed.",h);
    }

    void BloomPass(ID3D11PixelShader* ps,ID3D11ShaderResourceView* a,ID3D11ShaderResourceView* b,ID3D11RenderTargetView* target,bool full=false) {
        ID3D11RenderTargetView* rt=target; context_->OMSetRenderTargets(1,&rt,nullptr);
        D3D11_VIEWPORT v{0,0,static_cast<float>(full?width_:(std::max)(1u,width_/2)),static_cast<float>(full?height_:(std::max)(1u,height_/2)),0,1}; context_->RSSetViewports(1,&v);
        context_->OMSetDepthStencilState(nullptr,0); context_->IASetInputLayout(nullptr); context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); context_->VSSetShader(bloomVs_.Get(),nullptr,0); context_->PSSetShader(ps,nullptr,0);
        ID3D11ShaderResourceView* srvs[2]={a,b}; context_->PSSetShaderResources(0,b?2:1,srvs); ID3D11SamplerState* sm=bloomSampler_.Get(); context_->PSSetSamplers(0,1,&sm); context_->Draw(3,0);
        ID3D11ShaderResourceView* nulls[2]={nullptr,nullptr}; context_->PSSetShaderResources(0,2,nulls);
    }

    void RunBloom() {
        if (!bloomEnabled_) {
            context_->OMSetRenderTargets(0,nullptr,nullptr);
            context_->CopyResource(backBuffer_.Get(),sceneTexture_.Get());
            return;
        }
        BloomPass(bloomExtract_.Get(),sceneSrv_.Get(),nullptr,bloomRtvA_.Get());
        BloomPass(bloomBlurX_.Get(),bloomSrvA_.Get(),nullptr,bloomRtvB_.Get());
        BloomPass(bloomBlurY_.Get(),bloomSrvB_.Get(),nullptr,bloomRtvA_.Get());
        BloomPass(bloomComposite_.Get(),sceneSrv_.Get(),bloomSrvA_.Get(),rtv_.Get(),true);
    }
    bool CreateGpuQueries() {
        D3D11_QUERY_DESC q{};
        q.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
        for (auto& set : gpuQueries_) {
            HRESULT hr = device_->CreateQuery(&q, &set.disjoint);
            if (FAILED(hr)) return Error(L"Не удалось создать GPU disjoint query.", hr);
            q.Query = D3D11_QUERY_TIMESTAMP;
            hr = device_->CreateQuery(&q, &set.start);
            if (FAILED(hr)) return Error(L"Не удалось создать GPU start timestamp.", hr);
            hr = device_->CreateQuery(&q, &set.end);
            if (FAILED(hr)) return Error(L"Не удалось создать GPU end timestamp.", hr);
            q.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
        }
        return true;
    }

    void BeginGpuTimer() {
        auto& q = gpuQueries_[gpuWrite_];
        context_->Begin(q.disjoint.Get());
        context_->End(q.start.Get());
    }

    void EndGpuTimer() {
        auto& q = gpuQueries_[gpuWrite_];
        context_->End(q.end.Get());
        context_->End(q.disjoint.Get());
        gpuWrite_ = (gpuWrite_ + 1) % static_cast<UINT>(gpuQueries_.size());
    }

    void PollGpuTimer() {
        const UINT read = (gpuWrite_ + 1) % static_cast<UINT>(gpuQueries_.size());
        auto& q = gpuQueries_[read];
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint{};
        UINT64 begin = 0, end = 0;
        if (context_->GetData(q.disjoint.Get(), &disjoint, sizeof(disjoint), 0) != S_OK || disjoint.Disjoint || !disjoint.Frequency) return;
        if (context_->GetData(q.start.Get(), &begin, sizeof(begin), 0) != S_OK) return;
        if (context_->GetData(q.end.Get(), &end, sizeof(end), 0) != S_OK || end < begin) return;
        gpuMs_ = (static_cast<double>(end - begin) * 1000.0) / static_cast<double>(disjoint.Frequency);
    }

    bool CreateStates() {
        D3D11_BLEND_DESC blend{};
        blend.RenderTarget[0].BlendEnable=TRUE;
        blend.RenderTarget[0].SrcBlend=D3D11_BLEND_SRC_ALPHA;
        blend.RenderTarget[0].DestBlend=D3D11_BLEND_ONE;
        blend.RenderTarget[0].BlendOp=D3D11_BLEND_OP_ADD;
        blend.RenderTarget[0].SrcBlendAlpha=D3D11_BLEND_ONE;
        blend.RenderTarget[0].DestBlendAlpha=D3D11_BLEND_ONE;
        blend.RenderTarget[0].BlendOpAlpha=D3D11_BLEND_OP_ADD;
        blend.RenderTarget[0].RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        HRESULT hr=device_->CreateBlendState(&blend,&particleBlendState_);
        if(FAILED(hr)) return Error(L"Particle blend state failed.",hr);
        D3D11_DEPTH_STENCIL_DESC pds{};
        pds.DepthEnable=TRUE; pds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO; pds.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
        hr=device_->CreateDepthStencilState(&pds,&particleDepthState_);
        if(FAILED(hr)) return Error(L"Particle depth state failed.",hr);
        D3D11_DEPTH_STENCIL_DESC ds{}; ds.DepthEnable=TRUE; ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL; ds.DepthFunc=D3D11_COMPARISON_LESS;
        hr=device_->CreateDepthStencilState(&ds,&depthState_);
        if(FAILED(hr)) return Error(L"Не удалось создать depth state.",hr);
        D3D11_RASTERIZER_DESC rs{}; rs.FillMode=D3D11_FILL_SOLID; rs.CullMode=D3D11_CULL_BACK; rs.DepthClipEnable=TRUE;
        hr=device_->CreateRasterizerState(&rs,&raster_);
        return SUCCEEDED(hr) || Error(L"Не удалось создать rasterizer state.",hr);
    }

    void UpdateStats() {
        ++frames_;
        const auto now=clock::now();
        const double elapsed=std::chrono::duration<double>(now-sample_).count();
        if(elapsed<1.0) return;
        fps_=frames_/elapsed; avgMs_=1000.0/fps_; frames_=0; sample_=now;
        if(historyCount_) {
            std::vector<double> sorted(history_.begin(),history_.begin()+historyCount_);
            std::sort(sorted.begin(),sorted.end());
            p95_=sorted[static_cast<size_t>(std::ceil(sorted.size()*0.95))-1];
            size_t slow=(std::max)(static_cast<size_t>(1),static_cast<size_t>(std::ceil(sorted.size()*0.01)));
            double sum=0; for(size_t i=sorted.size()-slow;i<sorted.size();++i) sum+=sorted[i];
            low1_=1000.0/(sum/slow);
        }
        FILETIME a{},b{},c{},d{};
        if(GetProcessTimes(GetCurrentProcess(),&a,&b,&c,&d)) {
            ULONGLONG total=FileTime(c)+FileTime(d);
            if(previousCpu_ && elapsed>0) {
                DWORD n=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
                cpu_=n?((static_cast<double>(total-previousCpu_)/1e7)/(elapsed*n))*100.0:0;
            }
            previousCpu_=total;
        }
        PROCESS_MEMORY_COUNTERS_EX mem{}; mem.cb=sizeof(mem);
        if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof(mem)))
            ram_=static_cast<double>(mem.WorkingSetSize)/(1024.0*1024.0);
        if(adapter3_) {
            DXGI_QUERY_VIDEO_MEMORY_INFO info{};
            if(SUCCEEDED(adapter3_->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))) {
                vram_=static_cast<double>(info.CurrentUsage)/(1024.0*1024.0);
                budget_=static_cast<double>(info.Budget)/(1024.0*1024.0);
            }
        }
        std::wstringstream s;
        s<<L"X-Engine Alpha "<<kVersion<<L" | "<<std::fixed<<std::setprecision(1)<<fps_
         <<L" FPS | "<<avgMs_<<L" ms | p95 "<<p95_<<L" ms | 1% low "<<low1_
         <<L" | Bloom "<<(bloomEnabled_?L"ON":L"OFF")<<L" | FX "<<(cinematicFxEnabled_?L"ON":L"OFF")<<L" | GPU "<<gpuMs_<<L" ms | CPU "<<cpu_<<L"% | RAM "<<std::setprecision(0)<<ram_
         <<L" MB | VRAM "<<vram_<<L"/"<<budget_<<L" MB | "<<kInstanceCount<<L" instances | "<<kParticleCount<<L" particles";
        SetWindowTextW(hwnd_,s.str().c_str());
    }

    void CopyStatsToClipboard() {
        DXGI_ADAPTER_DESC desc{};
        std::wstring gpu=L"Unknown";
        ComPtr<IDXGIDevice> dxgi; ComPtr<IDXGIAdapter> adapter;
        if(SUCCEEDED(device_.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&desc))) gpu=desc.Description;
        std::wstringstream out;
        out<<L"X-Engine Alpha "<<kVersion<<L" benchmark\r\n"
           <<L"GPU: "<<gpu<<L"\r\n"
           <<std::fixed<<std::setprecision(2)
           <<L"FPS: "<<fps_<<L"\r\nFrame time avg: "<<avgMs_<<L" ms\r\n"
           <<L"p95: "<<p95_<<L" ms\r\n1% low: "<<low1_<<L" FPS\r\n"
           <<L"GPU time: "<<gpuMs_<<L" ms\r\nCPU (process): "<<cpu_<<L"%\r\n"
           <<L"RAM (process): "<<ram_<<L" MB\r\nVRAM usage/budget: "<<vram_<<L"/"<<budget_<<L" MB\r\n"
           <<L"Instances: "<<kInstanceCount<<L"\r\nBloom: "<<(bloomEnabled_?L"ON":L"OFF")
           <<L"\r\nCinematic FX: "<<(cinematicFxEnabled_?L"ON":L"OFF")
           <<L"\r\nParticles: "<<(particlesEnabled_?L"ON":L"OFF")<<L" ("<<kParticleCount<<L")\r\n";
        const std::wstring value=out.str();
        if(!OpenClipboard(hwnd_)) return;
        EmptyClipboard();
        const SIZE_T bytes=(value.size()+1)*sizeof(wchar_t);
        HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,bytes);
        if(memory){
            void* ptr=GlobalLock(memory);
            if(ptr){memcpy(ptr,value.c_str(),bytes);GlobalUnlock(memory);if(!SetClipboardData(CF_UNICODETEXT,memory))GlobalFree(memory);}
            else GlobalFree(memory);
        }
        CloseClipboard();
    }

    bool ShaderError(const wchar_t* stage,ID3DBlob* errors,HRESULT hr) {
        std::wstring msg=stage; msg+=L" compilation failed.\n";
        if(errors && errors->GetBufferPointer()) {
            const char* p=static_cast<const char*>(errors->GetBufferPointer());
            int n=MultiByteToWideChar(CP_UTF8,0,p,-1,nullptr,0);
            if(n>1){std::wstring w(n,L'\0');MultiByteToWideChar(CP_UTF8,0,p,-1,w.data(),n);msg+=w;}
        }
        return Error(msg.c_str(),hr);
    }
    bool Error(const wchar_t* msg,HRESULT hr) {
        wchar_t code[64]{}; swprintf_s(code,L"\nHRESULT: 0x%08X",static_cast<unsigned>(hr));
        std::wstring full=msg; full+=code;
        MessageBoxW(hwnd_,full.c_str(),L"X-Engine 0.0.7",MB_ICONERROR); return false;
    }

    HWND hwnd_{}; UINT width_{},height_{},vertexCount_{};
    bool healthy_{true},warp_{},bloomEnabled_{true},cinematicFxEnabled_{true},particlesEnabled_{true};
    D3D_FEATURE_LEVEL featureLevel_{};
    ComPtr<ID3D11Device> device_; ComPtr<ID3D11DeviceContext> context_; ComPtr<IDXGISwapChain> swap_;
    ComPtr<IDXGIAdapter3> adapter3_;
    ComPtr<ID3D11RenderTargetView> rtv_,sceneRtv_,bloomRtvA_,bloomRtvB_; ComPtr<ID3D11Texture2D> backBuffer_,depth_,sceneTexture_,bloomTexA_,bloomTexB_; ComPtr<ID3D11ShaderResourceView> sceneSrv_,bloomSrvA_,bloomSrvB_; ComPtr<ID3D11DepthStencilView> dsv_;
    ComPtr<ID3D11VertexShader> bloomVs_; ComPtr<ID3D11PixelShader> bloomExtract_,bloomBlurX_,bloomBlurY_,bloomComposite_; ComPtr<ID3D11SamplerState> bloomSampler_;
    ComPtr<ID3D11Buffer> vertexBuffer_,instanceBuffer_,frameBuffer_,particleVertexBuffer_,particleInstanceBuffer_;
    ComPtr<ID3D11VertexShader> vs_; ComPtr<ID3D11PixelShader> ps_; ComPtr<ID3D11InputLayout> inputLayout_;
    ComPtr<ID3D11DepthStencilState> depthState_,particleDepthState_; ComPtr<ID3D11BlendState> particleBlendState_; ComPtr<ID3D11RasterizerState> raster_;
    ComPtr<ID3D11VertexShader> particleVs_; ComPtr<ID3D11PixelShader> particlePs_; ComPtr<ID3D11InputLayout> particleInputLayout_;
    clock::time_point start_{},lastFrame_{},sample_{};
    std::array<double,kFrameHistory> history_{}; size_t historyWrite_{},historyCount_{}; unsigned frames_{};
    ULONGLONG previousCpu_{};
    double fps_{},avgMs_{},p95_{},low1_{},gpuMs_{},cpu_{},ram_{},vram_{},budget_{};
    struct GpuQuerySet { ComPtr<ID3D11Query> disjoint, start, end; };
    std::array<GpuQuerySet,4> gpuQueries_{};
    UINT gpuWrite_{};
};

BenchRenderer renderer;
LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l) {
    if(m==WM_SIZE){if(w!=SIZE_MINIMIZED) renderer.Resize(LOWORD(l),HIWORD(l));return 0;}
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_KEYDOWN && w==VK_F1){renderer.ToggleBloom();return 0;}
    if(m==WM_KEYDOWN && w==VK_F2){renderer.CopyStats();return 0;}
    if(m==WM_KEYDOWN && w==VK_F3){renderer.ToggleCinematicFx();return 0;}
    if(m==WM_KEYDOWN && w==VK_F4){renderer.ToggleParticles();return 0;}
    if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show) {
    const wchar_t* cls=L"XEngineBench07";
    WNDCLASSEXW wc{sizeof(wc)}; wc.lpfnWndProc=WndProc; wc.hInstance=inst; wc.hCursor=LoadCursorW(nullptr,IDC_ARROW); wc.lpszClassName=cls;
    if(!RegisterClassExW(&wc)) return 1;
    HWND h=CreateWindowExW(0,cls,L"X-Engine Alpha 0.0.7",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1280,800,nullptr,nullptr,inst,nullptr);
    if(!h)return 2;
    if(!renderer.Initialize(h))return 3;
    ShowWindow(h,show); UpdateWindow(h);
    MSG msg{}; bool running=true;
    while(running){
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){running=false;break;}TranslateMessage(&msg);DispatchMessageW(&msg);}
        if(running){renderer.Render();if(!renderer.Healthy())running=false;}
    }
    return static_cast<int>(msg.wParam);
}
