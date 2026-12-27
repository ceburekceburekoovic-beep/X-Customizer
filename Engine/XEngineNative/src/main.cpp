#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <wrl/client.h>
#include <chrono>
#include <cstring>
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "psapi.lib")

using Microsoft::WRL::ComPtr;

constexpr wchar_t kEngineVersion[] = L"0.0.1";

struct Constants {
    float time;
    float width;
    float height;
    float padding;
};

class Renderer {
public:
    bool Initialize(HWND window) {
        window_ = window;
        RECT rc{};
        GetClientRect(window_, &rc);
        width_ = static_cast<UINT>(rc.right - rc.left);
        height_ = static_cast<UINT>(rc.bottom - rc.top);

        DXGI_SWAP_CHAIN_DESC swap{};
        swap.BufferCount = 2;
        swap.BufferDesc.Width = width_;
        swap.BufferDesc.Height = height_;
        swap.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        swap.BufferDesc.RefreshRate.Numerator = 60;
        swap.BufferDesc.RefreshRate.Denominator = 1;
        swap.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swap.OutputWindow = window_;
        swap.SampleDesc.Count = 1;
        swap.Windowed = TRUE;
        swap.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        D3D_FEATURE_LEVEL requested[] = {
            D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0
        };
        D3D_FEATURE_LEVEL obtained{};
        HRESULT hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            requested, ARRAYSIZE(requested), D3D11_SDK_VERSION,
            &swap, &swapChain_, &device_, &obtained, &context_);

        if (hr == E_INVALIDARG) {
            hr = D3D11CreateDeviceAndSwapChain(
                nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                requested + 1, ARRAYSIZE(requested) - 1, D3D11_SDK_VERSION,
                &swap, &swapChain_, &device_, &obtained, &context_);
        }
        if (FAILED(hr)) {
            hr = D3D11CreateDeviceAndSwapChain(
                nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
                requested + 1, ARRAYSIZE(requested) - 1, D3D11_SDK_VERSION,
                &swap, &swapChain_, &device_, &obtained, &context_);
            usingWarp_ = SUCCEEDED(hr);
        }
        if (FAILED(hr)) return Fail(L"Не удалось создать D3D11 device/swap chain.", hr);

        featureLevel_ = obtained;
        {
            ComPtr<IDXGIDevice> dxgiDevice;
            ComPtr<IDXGIAdapter> adapter;
            if (SUCCEEDED(device_.As(&dxgiDevice)) &&
                SUCCEEDED(dxgiDevice->GetAdapter(&adapter))) {
                adapter.As(&adapter3_);
            }
        }
        if (!CreateRenderTarget()) return false;
        if (!CreateShaders()) return false;
        if (!CreateConstants()) return false;

        start_ = std::chrono::steady_clock::now();
        diagnosticsSample_ = start_;
        lastFrameTime_ = start_;
        FILETIME creation{}, exit{}, kernel{}, user{};
        if (GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) {
            previousCpuSample_ = FileTimeValue(kernel) + FileTimeValue(user);
        }
        return true;
    }

    bool IsHealthy() const { return healthy_; }

    void Render() {
        if (!healthy_ || !context_ || !renderTarget_ || width_ == 0 || height_ == 0) return;

        const auto now = std::chrono::steady_clock::now();
        const double frameDeltaMs = std::chrono::duration<double, std::milli>(now - lastFrameTime_).count();
        lastFrameTime_ = now;
        if (frameDeltaMs > 0.0 && frameDeltaMs < 60000.0) {
            frameTimesMs_[frameTimeWrite_] = frameDeltaMs;
            frameTimeWrite_ = (frameTimeWrite_ + 1) % frameTimesMs_.size();
            frameTimeCount_ = (std::min)(frameTimeCount_ + 1, frameTimesMs_.size());
        }
        const float seconds = std::chrono::duration<float>(now - start_).count();
        Constants data{ seconds, static_cast<float>(width_), static_cast<float>(height_), 0.0f };
        context_->UpdateSubresource(constants_.Get(), 0, nullptr, &data, 0, 0);

        ID3D11RenderTargetView* target = renderTarget_.Get();
        context_->OMSetRenderTargets(1, &target, nullptr);
        D3D11_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_), 0.0f, 1.0f };
        context_->RSSetViewports(1, &viewport);
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context_->VSSetShader(vertexShader_.Get(), nullptr, 0);
        context_->PSSetShader(pixelShader_.Get(), nullptr, 0);
        ID3D11Buffer* cb = constants_.Get();
        context_->PSSetConstantBuffers(0, 1, &cb);
        context_->Draw(3, 0);
        const HRESULT presentResult = swapChain_->Present(1, 0);
        if (FAILED(presentResult)) {
            healthy_ = false;
            Fail(L"Ошибка вывода кадра (Present). Устройство могло быть отключено или сброшено.", presentResult);
            return;
        }
        UpdateDiagnostics();
    }

    void Resize(UINT width, UINT height) {
        if (!swapChain_ || width == 0 || height == 0) return;
        width_ = width;
        height_ = height;
        context_->OMSetRenderTargets(0, nullptr, nullptr);
        renderTarget_.Reset();
        const HRESULT resizeResult = swapChain_->ResizeBuffers(0, width_, height_, DXGI_FORMAT_UNKNOWN, 0);
        if (FAILED(resizeResult)) {
            healthy_ = false;
            Fail(L"Не удалось изменить размер буфера рендеринга.", resizeResult);
            return;
        }
        if (!CreateRenderTarget()) healthy_ = false;
    }

    std::wstring AdapterName() const {
        ComPtr<IDXGIDevice> dxgiDevice;
        ComPtr<IDXGIAdapter> adapter;
        DXGI_ADAPTER_DESC desc{};
        if (FAILED(device_.As(&dxgiDevice)) ||
            FAILED(dxgiDevice->GetAdapter(&adapter)) ||
            FAILED(adapter->GetDesc(&desc))) return L"не определён";
        return desc.Description;
    }

    std::wstring Status() const {
        std::wstringstream out;
        out << L"X-Engine Alpha " << kEngineVersion << L" | Direct3D 11 | " << AdapterName()
            << L" | Feature Level " << FeatureLevelName(featureLevel_)
            << (usingWarp_ ? L" | WARP fallback" : L" | Hardware");
        return out.str();
    }

private:
    static ULONGLONG FileTimeValue(const FILETIME& value) {
        ULARGE_INTEGER number{};
        number.LowPart = value.dwLowDateTime;
        number.HighPart = value.dwHighDateTime;
        return number.QuadPart;
    }

    void UpdateDiagnostics() {
        ++framesSinceSample_;
        const auto now = std::chrono::steady_clock::now();
        const double elapsed = std::chrono::duration<double>(now - diagnosticsSample_).count();
        if (elapsed < 1.0) return;

        fps_ = static_cast<double>(framesSinceSample_) / elapsed;
        frameMs_ = framesSinceSample_ ? (elapsed * 1000.0 / framesSinceSample_) : 0.0;
        CalculateFramePercentiles();
        framesSinceSample_ = 0;
        diagnosticsSample_ = now;

        FILETIME creation{}, exit{}, kernel{}, user{};
        if (GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) {
            const ULONGLONG processTime = FileTimeValue(kernel) + FileTimeValue(user);
            if (previousCpuSample_ != 0 && elapsed > 0.0) {
                const ULONGLONG delta = processTime - previousCpuSample_;
                const double cpuSeconds = static_cast<double>(delta) / 10000000.0;
                const DWORD processors = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
                cpuPercent_ = processors
                    ? (cpuSeconds / (elapsed * processors)) * 100.0
                    : 0.0;
            }
            previousCpuSample_ = processTime;
        }

        PROCESS_MEMORY_COUNTERS_EX memory{};
        memory.cb = sizeof(memory);
        if (GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory))) {
            ramMb_ = static_cast<double>(memory.WorkingSetSize) / (1024.0 * 1024.0);
        }

        if (adapter3_) {
            DXGI_QUERY_VIDEO_MEMORY_INFO info{};
            if (SUCCEEDED(adapter3_->QueryVideoMemoryInfo(
                0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info))) {
                vramUsedMb_ = static_cast<double>(info.CurrentUsage) / (1024.0 * 1024.0);
                vramBudgetMb_ = static_cast<double>(info.Budget) / (1024.0 * 1024.0);
                hasVramInfo_ = true;
            }
        }

        std::wstringstream title;
        title << L"X-Engine Alpha " << kEngineVersion << L" | " << AdapterName()
              << L" | " << std::fixed << std::setprecision(1)
              << fps_ << L" FPS | " << frameMs_ << L" ms"
              << L" | p95 " << p95FrameMs_ << L" ms | 1% low " << onePercentLow_ << L" FPS"
              << L" | CPU(proc) " << cpuPercent_ << L"%"
              << L" | RAM " << std::setprecision(0) << ramMb_ << L" MB";
        if (hasVramInfo_) {
            title << L" | VRAM " << std::setprecision(0)
                  << vramUsedMb_ << L"/" << vramBudgetMb_ << L" MB";
        }
        title << (usingWarp_ ? L" | WARP" : L" | D3D11");
        SetWindowTextW(window_, title.str().c_str());
    }
    void CalculateFramePercentiles() {
        if (frameTimeCount_ == 0) {
            p95FrameMs_ = 0.0;
            onePercentLow_ = 0.0;
            return;
        }
        std::vector<double> sorted;
        sorted.reserve(frameTimeCount_);
        for (size_t i = 0; i < frameTimeCount_; ++i) sorted.push_back(frameTimesMs_[i]);
        std::sort(sorted.begin(), sorted.end());
        const size_t p95Index = (std::min)(sorted.size() - 1,
            static_cast<size_t>(std::ceil(static_cast<double>(sorted.size()) * 0.95)) - 1);
        p95FrameMs_ = sorted[p95Index];

        const size_t slowCount = (std::max)(static_cast<size_t>(1),
            static_cast<size_t>(std::ceil(static_cast<double>(sorted.size()) * 0.01)));
        double slowFrameTotal = 0.0;
        for (size_t i = sorted.size() - slowCount; i < sorted.size(); ++i) slowFrameTotal += sorted[i];
        const double slowFrameAverage = slowFrameTotal / static_cast<double>(slowCount);
        onePercentLow_ = slowFrameAverage > 0.0 ? 1000.0 / slowFrameAverage : 0.0;
    }

    bool Fail(const wchar_t* message, HRESULT hr) {
        wchar_t buffer[256]{};
        swprintf_s(buffer, L"%s\nHRESULT: 0x%08X", message, static_cast<unsigned>(hr));
        MessageBoxW(window_, buffer, L"X-Engine Lab", MB_ICONERROR);
        return false;
    }

    bool CreateRenderTarget() {
        ComPtr<ID3D11Texture2D> backBuffer;
        HRESULT hr = swapChain_->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
        if (FAILED(hr)) return Fail(L"Не удалось получить back buffer.", hr);
        hr = device_->CreateRenderTargetView(backBuffer.Get(), nullptr, &renderTarget_);
        return SUCCEEDED(hr) || Fail(L"Не удалось создать Render Target View.", hr);
    }

    bool CreateShaders() {
        static const char* shader = R"(
cbuffer Frame : register(b0) { float time; float width; float height; float padding; };
struct VSOut { float4 position : SV_POSITION; float2 uv : TEXCOORD0; };
VSOut VSMain(uint id : SV_VertexID) {
    VSOut o;
    float2 p = float2((id << 1) & 2, id & 2);
    o.position = float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.uv = p;
    return o;
}
float hash11(float p) { return frac(sin(p * 127.1) * 43758.5453); }
float4 PSMain(VSOut input) : SV_TARGET {
    float2 uv = input.uv;
    float2 centered = (uv - 0.5) * float2(width / max(height, 1.0), 1.0);
    float3 top = float3(0.018, 0.025, 0.075);
    float3 bottom = float3(0.035, 0.10, 0.19);
    float3 color = lerp(top, bottom, uv.y);
    float glow = exp(-dot(centered - float2(0.20, 0.12), centered - float2(0.20, 0.12)) * 5.0);
    color += float3(0.035, 0.12, 0.24) * glow;
    [unroll] for (int i = 0; i < 42; ++i) {
        float fi = (float)i;
        float x = hash11(fi + 1.0);
        float y0 = hash11(fi + 91.0);
        float speed = 0.025 + hash11(fi + 181.0) * 0.075;
        float y = frac(y0 + time * speed);
        float sway = sin(time * (0.35 + hash11(fi + 271.0)) + fi) * 0.012;
        float2 delta = (uv - float2(frac(x + sway), y)) * float2(width / max(height, 1.0), 1.0);
        float radius = 0.0015 + hash11(fi + 361.0) * 0.0025;
        float particle = 1.0 - smoothstep(radius, radius * 2.8, length(delta));
        color += float3(0.20, 0.55, 1.0) * particle * (0.35 + 0.65 * sin(time * 2.0 + fi));
    }
    return float4(saturate(color), 1.0);
}
)";

        ComPtr<ID3DBlob> vs, ps, errors;
        HRESULT hr = D3DCompile(shader, strlen(shader), "XEngineLab.hlsl", nullptr, nullptr,
            "VSMain", "vs_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &vs, &errors);
        if (FAILED(hr)) return ShaderFail(L"Vertex shader", errors.Get(), hr);
        errors.Reset();
        hr = D3DCompile(shader, strlen(shader), "XEngineLab.hlsl", nullptr, nullptr,
            "PSMain", "ps_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &ps, &errors);
        if (FAILED(hr)) return ShaderFail(L"Pixel shader", errors.Get(), hr);

        hr = device_->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &vertexShader_);
        if (FAILED(hr)) return Fail(L"Не удалось создать vertex shader.", hr);
        hr = device_->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &pixelShader_);
        return SUCCEEDED(hr) || Fail(L"Не удалось создать pixel shader.", hr);
    }

    bool ShaderFail(const wchar_t* stage, ID3DBlob* errors, HRESULT hr) {
        std::wstring message = stage;
        message += L" compilation failed.\n";
        if (errors && errors->GetBufferPointer()) {
            const char* text = static_cast<const char*>(errors->GetBufferPointer());
            const int count = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
            if (count > 1) {
                std::wstring wide(static_cast<size_t>(count), L'\0');
                MultiByteToWideChar(CP_UTF8, 0, text, -1, wide.data(), count);
                message += wide;
            }
        }
        message += L"\nHRESULT: ";
        wchar_t code[16]{};
        swprintf_s(code, L"0x%08X", static_cast<unsigned>(hr));
        message += code;
        MessageBoxW(window_, message.c_str(), L"X-Engine Lab", MB_ICONERROR);
        return false;
    }

    bool CreateConstants() {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(Constants);
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        HRESULT hr = device_->CreateBuffer(&desc, nullptr, &constants_);
        return SUCCEEDED(hr) || Fail(L"Не удалось создать constant buffer.", hr);
    }

    static const wchar_t* FeatureLevelName(D3D_FEATURE_LEVEL level) {
        switch (level) {
        case D3D_FEATURE_LEVEL_11_1: return L"11.1";
        case D3D_FEATURE_LEVEL_11_0: return L"11.0";
        case D3D_FEATURE_LEVEL_10_1: return L"10.1";
        case D3D_FEATURE_LEVEL_10_0: return L"10.0";
        default: return L"unknown";
        }
    }

    HWND window_{};
    UINT width_{}, height_{};
    bool usingWarp_{ false };
    D3D_FEATURE_LEVEL featureLevel_{};
    std::chrono::steady_clock::time_point start_{};
    std::chrono::steady_clock::time_point diagnosticsSample_{};
    std::chrono::steady_clock::time_point lastFrameTime_{};
    std::array<double, 240> frameTimesMs_{};
    size_t frameTimeWrite_{};
    size_t frameTimeCount_{};
    unsigned framesSinceSample_{};
    double fps_{}, frameMs_{}, p95FrameMs_{}, onePercentLow_{};
    double cpuPercent_{}, ramMb_{}, vramUsedMb_{}, vramBudgetMb_{};
    bool healthy_{ true };
    ULONGLONG previousCpuSample_{};
    bool hasVramInfo_{};
    ComPtr<IDXGIAdapter3> adapter3_;
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain> swapChain_;
    ComPtr<ID3D11RenderTargetView> renderTarget_;
    ComPtr<ID3D11VertexShader> vertexShader_;
    ComPtr<ID3D11PixelShader> pixelShader_;
    ComPtr<ID3D11Buffer> constants_;
};

Renderer renderer;

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) renderer.Resize(LOWORD(lParam), HIWORD(lParam));
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    const wchar_t* className = L"XEngineLabWindow";
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = className;
    if (!RegisterClassExW(&wc)) return 1;

    HWND window = CreateWindowExW(0, className, L"X-Engine Lab",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1100, 700,
        nullptr, nullptr, instance, nullptr);
    if (!window) return 2;

    if (!renderer.Initialize(window)) return 3;
    SetWindowTextW(window, renderer.Status().c_str());
    ShowWindow(window, show);
    UpdateWindow(window);

    MSG msg{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { running = false; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (running) {
            renderer.Render();
            if (!renderer.IsHealthy()) running = false;
        }
    }
    return static_cast<int>(msg.wParam);
}
