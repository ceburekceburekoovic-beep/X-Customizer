#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <wincodec.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"d3dcompiler.lib")
#pragma comment(lib,"windowscodecs.lib")
#pragma comment(lib,"ole32.lib")
using Microsoft::WRL::ComPtr;

struct Constants { float resolution[2]; float time; float pad0; float mouse[2]; float snow; float pad1; };
static_assert(sizeof(Constants)==32, "Constant buffer layout must match HLSL");

class PhotoForest {
    HWND wnd{};
    UINT width=1600,height=900;
    bool running=true, snowOn=true;
    std::wstring appDir;
    float mouseX=-10,mouseY=-10,elapsed=0;
    std::chrono::steady_clock::time_point previous;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain> swap;
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11PixelShader> pixelShader;
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11ShaderResourceView> imageView;
    ComPtr<ID3D11SamplerState> sampler;

    std::wstring executableDirectory() {
        wchar_t path[32768]{};
        DWORD n=GetModuleFileNameW(nullptr,path,32768);
        if (!n || n>=32768) return L".";
        std::wstring p(path,n);
        size_t slash=p.find_last_of(L"\\/");
        return slash==std::wstring::npos ? L"." : p.substr(0,slash);
    }

    bool loadPhoto() {
        std::wstring file=appDir+L"\\WinterForest.jpg";
        DWORD attr=GetFileAttributesW(file.c_str());
        if (attr==INVALID_FILE_ATTRIBUTES || (attr&FILE_ATTRIBUTE_DIRECTORY)) return false;
        ComPtr<IWICImagingFactory> factory;
        HRESULT hr=CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory));
        if (FAILED(hr)) return false;
        ComPtr<IWICBitmapDecoder> decoder;
        hr=factory->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder);
        if (FAILED(hr)) return false;
        ComPtr<IWICBitmapFrameDecode> frame;
        hr=decoder->GetFrame(0,&frame); if (FAILED(hr)) return false;
        UINT iw=0,ih=0; frame->GetSize(&iw,&ih);
        if (!iw||!ih||iw>8192||ih>8192) return false;
        ComPtr<IWICFormatConverter> converter;
        hr=factory->CreateFormatConverter(&converter); if (FAILED(hr)) return false;
        hr=converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom);
        if (FAILED(hr)) return false;
        std::vector<BYTE> pixels((size_t)iw*ih*4);
        hr=converter->CopyPixels(nullptr,iw*4,(UINT)pixels.size(),pixels.data()); if (FAILED(hr)) return false;
        D3D11_TEXTURE2D_DESC td{}; td.Width=iw; td.Height=ih; td.MipLevels=1; td.ArraySize=1;
        td.Format=DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count=1; td.Usage=D3D11_USAGE_IMMUTABLE; td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA init{}; init.pSysMem=pixels.data(); init.SysMemPitch=iw*4;
        ComPtr<ID3D11Texture2D> texture;
        hr=device->CreateTexture2D(&td,&init,&texture); if (FAILED(hr)) return false;
        return SUCCEEDED(device->CreateShaderResourceView(texture.Get(),nullptr,&imageView));
    }

    HRESULT initD3D() {
        DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount=2; sd.BufferDesc.Width=width; sd.BufferDesc.Height=height;
        sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow=wnd; sd.SampleDesc.Count=1; sd.Windowed=TRUE; sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
        D3D_FEATURE_LEVEL level{};
        D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0};
        HRESULT hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,levels,3,D3D11_SDK_VERSION,&sd,&swap,&device,&level,&context);
        if (FAILED(hr)) {
            swap.Reset(); device.Reset(); context.Reset();
            hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,levels,3,D3D11_SDK_VERSION,&sd,&swap,&device,&level,&context);
        }
        if (FAILED(hr)) return hr;
        ComPtr<ID3D11Texture2D> back; hr=swap->GetBuffer(0,IID_PPV_ARGS(&back)); if (FAILED(hr)) return hr;
        hr=device->CreateRenderTargetView(back.Get(),nullptr,&target); if (FAILED(hr)) return hr;

        const char* shader=R"(
        cbuffer C : register(b0) { float2 resolution; float time; float pad0; float2 mouse; float snow; float pad1; };
        Texture2D photo : register(t0);
        SamplerState linearSampler : register(s0);
        struct O { float4 position:SV_POSITION; float2 uv:TEXCOORD0; };
        O VS(uint id:SV_VertexID) {
            O o;
            float2 p=float2(id==1?3.0:-1.0,id==2?-3.0:1.0);
            o.position=float4(p,0,1);
            o.uv=float2((p.x+1.0)*0.5,(1.0-p.y)*0.5);
            return o;
        }
        float hash21(float2 p) { p=frac(p*float2(123.34,456.21)); p+=dot(p,p+45.32); return frac(p.x*p.y); }
        float4 PS(O i):SV_TARGET {
            float2 uv=i.uv;
            float screenAspect=resolution.x/max(1.0,resolution.y);
            float imageAspect=1.0;
            uint tw,th; photo.GetDimensions(tw,th); imageAspect=(float)tw/(float)th;
            if(screenAspect>imageAspect) uv.y=(uv.y-0.5)*(screenAspect/imageAspect)+0.5;
            else uv.x=(uv.x-0.5)*(imageAspect/screenAspect)+0.5;

            float2 d=0;
            float2 c0=float2(0.19,0.31), c1=float2(0.23,0.58), c2=float2(0.82,0.34), c3=float2(0.78,0.12);
            float w0=exp(-dot((uv-c0)*float2(2.2,2.0),(uv-c0)*float2(2.2,2.0))*2.0);
            float w1=exp(-dot((uv-c1)*float2(2.4,2.1),(uv-c1)*float2(2.4,2.1))*2.0);
            float w2=exp(-dot((uv-c2)*float2(2.3,2.0),(uv-c2)*float2(2.3,2.0))*2.0);
            float w3=exp(-dot((uv-c3)*float2(2.5,2.0),(uv-c3)*float2(2.5,2.0))*2.0);
            d += float2(sin(time*0.85)*0.003,cos(time*0.67)*0.0015)*w0;
            d += float2(sin(time*0.73+1.7)*0.0025,cos(time*0.91+1.7)*0.0013)*w1;
            d += float2(sin(time*0.92+2.2)*0.003,cos(time*0.78+2.2)*0.0015)*w2;
            d += float2(sin(time*0.65+3.1)*0.002,cos(time*0.83+3.1)*0.0012)*w3;
            float m0=exp(-dot((mouse-c0)*float2(5.0,4.0),(mouse-c0)*float2(5.0,4.0))*2.0);
            float m1=exp(-dot((mouse-c1)*float2(5.0,4.0),(mouse-c1)*float2(5.0,4.0))*2.0);
            float m2=exp(-dot((mouse-c2)*float2(5.0,4.0),(mouse-c2)*float2(5.0,4.0))*2.0);
            float m3=exp(-dot((mouse-c3)*float2(5.0,4.0),(mouse-c3)*float2(5.0,4.0))*2.0);
            d += float2(-0.018,0.006)*m0*w0 + float2(-0.018,0.004)*m1*w1;
            d += float2(0.018,0.005)*m2*w2 + float2(0.016,0.004)*m3*w3;
            float4 color=photo.Sample(linearSampler,uv-d);
            if(snow>0.5) {
                float2 grid=uv*float2(34.0,20.0);
                float2 cell=floor(grid), local=frac(grid);
                float r=hash21(cell);
                float2 flake=float2(hash21(cell+13.7),frac(r*1.71+time*0.105));
                float dist=length((local-flake)*float2(1.0,1.45));
                float dotSnow=1.0-smoothstep(0.035,0.075,dist);
                color.rgb=lerp(color.rgb,float3(0.94,0.98,1.0),dotSnow*0.82);
            }
            return color;
        })";
        ComPtr<ID3DBlob> vsb,psb,err;
        hr=D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"VS","vs_4_0",0,0,&vsb,&err); if(FAILED(hr)) return hr;
        hr=D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"PS","ps_4_0",0,0,&psb,&err); if(FAILED(hr)) return hr;
        hr=device->CreateVertexShader(vsb->GetBufferPointer(),vsb->GetBufferSize(),nullptr,&vertexShader); if(FAILED(hr)) return hr;
        hr=device->CreatePixelShader(psb->GetBufferPointer(),psb->GetBufferSize(),nullptr,&pixelShader); if(FAILED(hr)) return hr;
        D3D11_BUFFER_DESC cb{}; cb.ByteWidth=sizeof(Constants); cb.Usage=D3D11_USAGE_DEFAULT; cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        hr=device->CreateBuffer(&cb,nullptr,&constants); if(FAILED(hr)) return hr;
        D3D11_SAMPLER_DESC ss{}; ss.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR; ss.AddressU=ss.AddressV=ss.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        ss.MaxLOD=D3D11_FLOAT32_MAX; hr=device->CreateSamplerState(&ss,&sampler); if(FAILED(hr)) return hr;
        if(!loadPhoto()) return E_FAIL;
        return S_OK;
    }

    void draw() {
        auto now=std::chrono::steady_clock::now();
        float dt=std::chrono::duration<float>(now-previous).count(); previous=now;
        elapsed+=std::min(dt,0.05f);
        Constants c{}; c.resolution[0]=(float)width; c.resolution[1]=(float)height; c.time=elapsed;
        c.mouse[0]=mouseX; c.mouse[1]=mouseY; c.snow=snowOn?1.0f:0.0f;
        context->UpdateSubresource(constants.Get(),0,nullptr,&c,0,0);
        float clear[4]={0,0,0,1}; context->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);
        D3D11_VIEWPORT vp{0,0,(float)width,(float)height,0,1}; context->RSSetViewports(1,&vp);
        context->ClearRenderTargetView(target.Get(),clear);
        context->VSSetShader(vertexShader.Get(),nullptr,0); context->PSSetShader(pixelShader.Get(),nullptr,0);
        ID3D11Buffer* cb=constants.Get(); context->PSSetConstantBuffers(0,1,&cb);
        ID3D11ShaderResourceView* srv=imageView.Get(); context->PSSetShaderResources(0,1,&srv);
        ID3D11SamplerState* smp=sampler.Get(); context->PSSetSamplers(0,1,&smp);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->Draw(3,0);
        swap->Present(1,0);
    }

    void resize(UINT w,UINT h) {
        if(!w||!h) return;
        width=w;height=h; if(!swap) return; context->OMSetRenderTargets(0,nullptr,nullptr); target.Reset();
        if(SUCCEEDED(swap->ResizeBuffers(0,width,height,DXGI_FORMAT_UNKNOWN,0))) {
            ComPtr<ID3D11Texture2D> back;
            if(SUCCEEDED(swap->GetBuffer(0,IID_PPV_ARGS(&back)))) device->CreateRenderTargetView(back.Get(),nullptr,&target);
        }
    }

    static LRESULT CALLBACK windowProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
        PhotoForest* self=(PhotoForest*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(msg==WM_NCCREATE) { self=(PhotoForest*)((CREATESTRUCTW*)lp)->lpCreateParams; SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)self); self->wnd=h; }
        if(!self) return DefWindowProcW(h,msg,wp,lp);
        switch(msg) {
        case WM_SIZE: self->resize(LOWORD(lp),HIWORD(lp)); return 0;
        case WM_MOUSEMOVE: { TRACKMOUSEEVENT tme{sizeof(TRACKMOUSEEVENT),TME_LEAVE,h,0}; TrackMouseEvent(&tme); self->mouseX=(float)GET_X_LPARAM(lp)/std::max(1u,self->width); self->mouseY=(float)GET_Y_LPARAM(lp)/std::max(1u,self->height); return 0; }
        case WM_MOUSELEAVE: self->mouseX=-10; self->mouseY=-10; return 0;
        case WM_KEYDOWN: if(wp==VK_ESCAPE) DestroyWindow(h); if(wp==VK_F1) self->snowOn=!self->snowOn; return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        }
        return DefWindowProcW(h,msg,wp,lp);
    }

public:
    int run(HINSTANCE instance) {
        appDir=executableDirectory();
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        WNDCLASSW wc{}; wc.lpfnWndProc=windowProc; wc.hInstance=instance; wc.lpszClassName=L"XEnginePhotoWinterForest";
        wc.hCursor=LoadCursor(nullptr,IDC_ARROW); RegisterClassW(&wc);
        wnd=CreateWindowW(wc.lpszClassName,L"X-Engine Photo Winter Forest",WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT,CW_USEDEFAULT,(int)width,(int)height,nullptr,nullptr,instance,this);
        if(!wnd) return 1;
        HRESULT hr=initD3D();
        if(FAILED(hr)) { MessageBoxW(wnd,L"Не удалось запустить графику или прочитать WinterForest.jpg. Проверь, что фотография лежит рядом с EXE. Подробности: XEngine.log (если файл создан).",L"X-Engine",MB_ICONERROR); DestroyWindow(wnd); return 2; }
        ShowWindow(wnd,SW_MAXIMIZE);
        UpdateWindow(wnd);
        previous=std::chrono::steady_clock::now();
        MSG msg{};
        while(running) {
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) { if(msg.message==WM_QUIT) running=false; TranslateMessage(&msg); DispatchMessageW(&msg); }
            if(running) draw();
        }
        CoUninitialize(); return 0;
    }
};
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE, PWSTR,int) { PhotoForest app; return app.run(instance); }
