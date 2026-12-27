#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <d3dcompiler.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <vector>
#include <array>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstring>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d3dcompiler.lib")
#pragma comment(lib,"dxgi.lib")
using Microsoft::WRL::ComPtr;

struct V { float x,y,z; float r,g,b,a; };
struct Branch { float x,y,len,angle,width,phase,snow,impact,velocity; int depth; };
struct Flake { float x,y,vx,vy,size,life; };
static float clampf(float x,float a,float b){return std::max(a,std::min(b,x));}
static float hash(int n){ unsigned x=(unsigned)n; x^=x>>16; x*=0x7feb352d; x^=x>>15; x*=0x846ca68b; x^=x>>16; return (x&65535)/65535.0f; }

class LivingForest {
 HWND wnd{}; UINT w=1280,h=800; bool alive=true; bool snowEnabled=true;
 ComPtr<ID3D11Device> dev; ComPtr<ID3D11DeviceContext> ctx; ComPtr<IDXGISwapChain> swap;
 ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11VertexShader> vs; ComPtr<ID3D11PixelShader> ps;
 ComPtr<ID3D11InputLayout> layout; ComPtr<ID3D11Buffer> vb; ComPtr<ID3D11BlendState> blend;
 std::vector<V> verts; std::vector<Branch> branches; std::vector<Flake> flakes;
 std::chrono::steady_clock::time_point last; float time=0; float mx=-5,my=-5; bool mouseInside=false;
 void vertex(float x,float y,float z,float r,float g,float b,float a=1){verts.push_back({x,y,z,r,g,b,a});}
 void tri(V a,V b,V c){verts.push_back(a);verts.push_back(b);verts.push_back(c);}
 V make(float x,float y,float z,float r,float g,float b,float a=1){return {x,y,z,r,g,b,a};}
 void quad(float x0,float y0,float x1,float y1,float z,float r,float g,float b,float a=1){
   V A=make(x0,y0,z,r,g,b,a),B=make(x1,y0,z,r,g,b,a),C=make(x1,y1,z,r,g,b,a),D=make(x0,y1,z,r,g,b,a);
   tri(A,B,C);tri(A,C,D);
 }
 void thickSegment(float ax,float ay,float bx,float by,float width,float z,float r,float g,float b){
   float dx=bx-ax,dy=by-ay,l=sqrtf(dx*dx+dy*dy); if(l<0.0001f)return;
   float nx=-dy/l*width,ny=dx/l*width;
   V a=make(ax+nx,ay+ny,z,r,g,b),c=make(bx+nx,by+ny,z,r,g,b),d=make(bx-nx,by-ny,z,r,g,b),e=make(ax-nx,ay-ny,z,r,g,b);
   tri(a,c,d);tri(a,d,e);
 }
 void makeTree(float cx,float base,float scale,int seed,float z,float shade){
   // Layered silhouette trees: trunk and broad, irregular boughs. Alpha 0.1 compile-fix rebuild.
   float trunkTop=base+scale*1.72f;
   thickSegment(cx,base,cx+scale*.015f,trunkTop,scale*.025f,z,0.20f*shade,0.27f*shade,0.24f*shade);
   for(int i=0;i<8;i++){
     float t=(i+1)/9.0f, y=base+scale*(.20f+t*1.43f);
     float half=scale*(.10f+(1-t)*.48f);
     float asym=(hash(seed*31+i)-.5f)*scale*.13f;
     float sway=sin(time*.55f+seed*.71f+t*3.0f)*scale*.018f;
     float left=cx-half+asym+sway,right=cx+half+asym+sway;
     float tipY=y+scale*(.18f+(1-t)*.18f);
     V a=make(cx,y,z,.055f*shade,.18f*shade,.14f*shade);
     V b=make(left,tipY,z,.08f*shade,.24f*shade,.19f*shade);
     V c=make(right,tipY,z,.10f*shade,.29f*shade,.22f*shade);
     tri(a,b,c);
     // irregular lower branch fringe
     for(int s=-1;s<=1;s+=2){
       float ex=cx+s*half*.83f, ey=y+scale*.06f;
       thickSegment(cx,y,ex,ey,scale*.012f,z-.001f,.12f*shade,.25f*shade,.20f*shade);
     }
   }
 }
 void initScene(){
   branches.clear();
   // foreground branch clusters; every branch has an independently simulated hinge.
   for(int i=0;i<9;i++){
     float x=-.94f+i*.235f;
     float y=-.12f+(i%3)*.10f;
     branches.push_back({x,y,.36f+(i%4)*.045f,(i%2?-.22f:.18f),.012f,.7f*i,.15f,0,0,0});
   }
   for(int i=0;i<90;i++) flakes.push_back({hash(i*7)*2-1,hash(i*17)*2-1,(hash(i*23)-.5f)*.05f,-.08f-hash(i*29)*.12f,.002f+hash(i*37)*.003f,1});
 }
 HRESULT initD3D(){
   DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount=2; sd.BufferDesc.Width=w;sd.BufferDesc.Height=h;sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
   sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.OutputWindow=wnd;sd.SampleDesc.Count=1;sd.Windowed=TRUE;sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
   D3D_FEATURE_LEVEL fl{}; HRESULT hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&sd,&swap,&dev,&fl,&ctx);
   if(FAILED(hr))return hr;
   ComPtr<ID3D11Texture2D> back; hr=swap->GetBuffer(0,IID_PPV_ARGS(&back));if(FAILED(hr))return hr;
   hr=dev->CreateRenderTargetView(back.Get(),nullptr,&rtv);if(FAILED(hr))return hr;
   const char* shader=R"(
   struct I{float3 p:POSITION;float4 c:COLOR;};
   struct O{float4 p:SV_POSITION;float4 c:COLOR;};
   O VS(I i){O o;o.p=float4(i.p,1);o.c=i.c;return o;}
   float4 PS(O i):SV_TARGET{return i.c;}
   )";
   ComPtr<ID3DBlob> vblob,pblob,err;
   hr=D3DCompile(shader,strlen(shader),"",nullptr,nullptr,"VS","vs_4_0",0,0,&vblob,&err);if(FAILED(hr))return hr;
   hr=D3DCompile(shader,strlen(shader),"",nullptr,nullptr,"PS","ps_4_0",0,0,&pblob,&err);if(FAILED(hr))return hr;
   hr=dev->CreateVertexShader(vblob->GetBufferPointer(),vblob->GetBufferSize(),nullptr,&vs);if(FAILED(hr))return hr;
   hr=dev->CreatePixelShader(pblob->GetBufferPointer(),pblob->GetBufferSize(),nullptr,&ps);if(FAILED(hr))return hr;
   D3D11_INPUT_ELEMENT_DESC il[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0}};
   hr=dev->CreateInputLayout(il,2,vblob->GetBufferPointer(),vblob->GetBufferSize(),&layout);if(FAILED(hr))return hr;
   D3D11_BUFFER_DESC bd{};bd.ByteWidth=sizeof(V)*200000;bd.Usage=D3D11_USAGE_DYNAMIC;bd.BindFlags=D3D11_BIND_VERTEX_BUFFER;bd.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
   hr=dev->CreateBuffer(&bd,nullptr,&vb);if(FAILED(hr))return hr;
   D3D11_BLEND_DESC bs{};bs.RenderTarget[0].BlendEnable=TRUE;bs.RenderTarget[0].SrcBlend=D3D11_BLEND_SRC_ALPHA;bs.RenderTarget[0].DestBlend=D3D11_BLEND_INV_SRC_ALPHA;bs.RenderTarget[0].BlendOp=D3D11_BLEND_OP_ADD;bs.RenderTarget[0].SrcBlendAlpha=D3D11_BLEND_ONE;bs.RenderTarget[0].DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;bs.RenderTarget[0].BlendOpAlpha=D3D11_BLEND_OP_ADD;bs.RenderTarget[0].RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
   return dev->CreateBlendState(&bs,&blend);
 }
 void buildFrame(float dt){
   verts.clear(); time+=dt;
   // Sky gradient and cold horizon glow.
   for(int i=0;i<24;i++){float y=-1+i*(2.0f/24);float t=i/23.0f;quad(-1,y,1,y+2.0f/24,.95f,.055f+.23f*t,.13f+.34f*t,.25f+.45f*t);}
   // Distant mountain ridges and fog bands.
   for(int i=0;i<6;i++){
     float y=-.08f+i*.075f;
     for(int j=0;j<20;j++){float x=-1+j*.1f;float peak=y+.08f+hash(i*101+j)*.11f;V a=make(x,y,.8f,.42f,.56f,.67f,.18f),b=make(x+.1f,y,.8f,.42f,.56f,.67f,.18f),c=make(x+.05f,peak,.8f,.52f,.65f,.73f,.23f);tri(a,b,c);}
   }
   // Distant forest silhouettes, then mid-ground forest.
   for(int i=0;i<32;i++)makeTree(-1.05f+i*.068f,-.25f,.28f,i, .65f,.62f);
   for(int i=0;i<18;i++)makeTree(-1.0f+i*.118f,-.48f,.48f,i+70,.35f,.83f);
   // Snow floor.
   quad(-1,-1,1,-.60f,.2f,.72f,.81f,.86f);
   // Foreground branches: mouse proximity creates force, spring response, and snow shedding.
   float px=mx,py=my;
   for(size_t i=0;i<branches.size();i++){
     auto &b=branches[i];
     float dx=px-b.x,dy=py-b.y,dist=sqrtf(dx*dx+dy*dy);
     float force=(mouseInside?clampf(1.0f-dist/.30f,0,1):0);
     float target=(force>0?((dx>=0)?-.62f:.62f)*force:0)+sin(time*.72f+b.phase)*.045f;
     b.velocity+=(target-b.impact)*dt*7.0f;
     b.velocity*=powf(.18f,dt);
     b.impact+=b.velocity*dt;
     float angle=b.angle+b.impact;
     if(force>.18f && b.snow>.02f){float amount=std::min(b.snow,force*dt*.9f);b.snow-=amount;for(int k=0;k<3;k++)flakes.push_back({b.x+cosf(angle)*b.len*(.5f+k*.12f),b.y+sinf(angle)*b.len*(.5f+k*.12f),dx*.10f+(hash((int)(time*1000)+k+i)-.5f)*.18f,-.12f-hash((int)(time*900)+k)*.22f,.006f+hash(k+int(time*200))*.005f,1});}
     else b.snow=std::min(.34f,b.snow+dt*.009f);
     float ex=b.x+cosf(angle)*b.len,ey=b.y+sinf(angle)*b.len;
     thickSegment(b.x,b.y,ex,ey,b.width,.02f,.20f,.25f,.24f);
     // fine twiglets
     for(int k=0;k<4;k++){float t=.25f+k*.18f;float tx=b.x+(ex-b.x)*t,ty=b.y+(ey-b.y)*t;float side=(k%2?1:-1);float tx2=tx+side*.075f*cosf(angle+side*.6f),ty2=ty+.075f*sinf(angle+side*.6f);thickSegment(tx,ty,tx2,ty2,b.width*.45f,.015f,.18f,.28f,.24f);}
     // Snow cap follows the deformed branch.
     for(int k=0;k<5;k++){float t=.12f+k*.17f;float sx=b.x+(ex-b.x)*t,sy=b.y+(ey-b.y)*t+.012f;float cap=b.snow*(.55f+.45f*hash((int)i*9+k));quad(sx-.018f,sy,sx+.018f,sy+cap*.16f,.005f,.86f,.93f,.98f);}
   }
   // Falling snow particles.
   if(snowEnabled)for(auto &f:flakes){f.x+=f.vx*dt+sin(time*1.3f+f.y*9)*dt*.025f;f.y+=f.vy*dt;f.life-=dt*.025f;if(f.y<-.98f||f.life<=0){f.x=hash((int)(time*3000+(float)(&f-flakes.data())))*2-1;f.y=1.05f;f.life=1;}quad(f.x-f.size,f.y-f.size,f.x+f.size,f.y+f.size,-.02f,.88f,.95f,1,.85f);}
   // Foreground snow drift / soft atmospheric haze.
   for(int i=0;i<5;i++){float y=-.65f+i*.025f;quad(-1,y,1,y+.018f,-.1f,.88f,.93f,.96f,.12f);}
 }
 void draw(){
   float clear[]={.08f,.16f,.25f,1};ctx->OMSetRenderTargets(1,rtv.GetAddressOf(),nullptr);ctx->ClearRenderTargetView(rtv.Get(),clear);
   D3D11_VIEWPORT vp{0,0,(float)w,(float)h,0,1};ctx->RSSetViewports(1,&vp);
   buildFrame(std::min(.05f,std::chrono::duration<float>(std::chrono::steady_clock::now()-last).count()));
   if(verts.size()>200000)return;
   D3D11_MAPPED_SUBRESOURCE m{};if(SUCCEEDED(ctx->Map(vb.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&m))){memcpy(m.pData,verts.data(),verts.size()*sizeof(V));ctx->Unmap(vb.Get(),0);}
   UINT stride=sizeof(V),offset=0;ID3D11Buffer* b=vb.Get();ctx->IASetInputLayout(layout.Get());ctx->IASetVertexBuffers(0,1,&b,&stride,&offset);ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
   ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);float bf[4]={0,0,0,0};ctx->OMSetBlendState(blend.Get(),bf,0xffffffff);ctx->Draw((UINT)verts.size(),0);
   swap->Present(1,0);last=std::chrono::steady_clock::now();
 }
 void resize(UINT nw,UINT nh){if(!nw||!nh||!swap)return;w=nw;h=nh;ctx->OMSetRenderTargets(0,nullptr,nullptr);rtv.Reset();swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0);ComPtr<ID3D11Texture2D> back;if(SUCCEEDED(swap->GetBuffer(0,IID_PPV_ARGS(&back))))dev->CreateRenderTargetView(back.Get(),nullptr,&rtv);}
 static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM wp,LPARAM lp){LivingForest* self=(LivingForest*)GetWindowLongPtrW(h,GWLP_USERDATA);if(m==WM_NCCREATE){self=(LivingForest*)((CREATESTRUCTW*)lp)->lpCreateParams;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)self);self->wnd=h;}if(!self)return DefWindowProcW(h,m,wp,lp);
   switch(m){case WM_SIZE:self->resize(LOWORD(lp),HIWORD(lp));return 0;case WM_MOUSEMOVE:{TRACKMOUSEEVENT tme{sizeof(TRACKMOUSEEVENT),TME_LEAVE,h,0};TrackMouseEvent(&tme);self->mx=(float)GET_X_LPARAM(lp)/self->w*2-1;self->my=1-(float)GET_Y_LPARAM(lp)/self->h*2;self->mouseInside=true;return 0;}case WM_MOUSELEAVE:self->mouseInside=false;return 0;case WM_KEYDOWN:if(wp==VK_ESCAPE)DestroyWindow(h);if(wp==VK_F1)self->snowEnabled=!self->snowEnabled;return 0;case WM_DESTROY:PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,wp,lp);
 }
public:
 int run(HINSTANCE inst){
   WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=L"XEngineLivingWinterForest";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);
   RECT r{0,0,(LONG)w,(LONG)h};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
   wnd=CreateWindowW(wc.lpszClassName,L"X-Engine Living Winter Forest Alpha 0.1",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,this);
   if(!wnd)return 1;ShowWindow(wnd,SW_SHOW);HRESULT hr=initD3D();if(FAILED(hr)){MessageBoxW(wnd,L"Direct3D 11 initialization failed.",L"X-Engine",MB_ICONERROR);return 2;}
   initScene();last=std::chrono::steady_clock::now();MSG msg{};
   while(alive){while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){alive=false;break;}TranslateMessage(&msg);DispatchMessageW(&msg);}if(alive)draw();}
   return 0;
 }
};
int WINAPI wWinMain(HINSTANCE h,HINSTANCE, PWSTR,int){LivingForest app;return app.run(h);}
