#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include <vector>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <iomanip>
#include <algorithm>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"d3dcompiler.lib")
#pragma comment(lib,"psapi.lib")
using Microsoft::WRL::ComPtr;
using namespace DirectX;

constexpr UINT SnowCount=18000;
constexpr UINT HalfSnowCount=SnowCount/2;
struct Vertex { XMFLOAT3 p,n; XMFLOAT4 c; };
struct Snow { XMFLOAT4 pSize, phase; };
struct Frame { XMFLOAT4X4 vp; XMFLOAT4X4 view; XMFLOAT4 cameraPos; float time; float pad[3]; };
static float hashf(unsigned x){ x^=x>>16; x*=0x7feb352d; x^=x>>15; x*=0x846ca68b; x^=x>>16; return (x&0xffffff)/16777215.0f; }
static float smooth01(float t){ return t*t*(3.0f-2.0f*t); }
static float valueNoise(float x,float z){
 int ix=(int)floorf(x), iz=(int)floorf(z);
 float fx=smooth01(x-ix), fz=smooth01(z-iz);
 auto h=[](int a,int b){ unsigned u=(unsigned)a*73856093u^(unsigned)b*19349663u; return hashf(u); };
 float a=h(ix,iz),b=h(ix+1,iz),c=h(ix,iz+1),d=h(ix+1,iz+1);
 return (a+(b-a)*fx)*(1-fz)+(c+(d-c)*fx)*fz;
}
static float groundHeight(float x,float z){
 float broad=(valueNoise(x*0.055f,z*0.055f)-0.5f)*0.82f;
 float fine=(valueNoise(x*0.21f+17.0f,z*0.21f-9.0f)-0.5f)*0.18f;
 return -0.34f+broad+fine;
}

class ForestApp {
 using clock=std::chrono::steady_clock;
 HWND hwnd{}; UINT width=1280,height=800; bool running=true, snowOn=true; UINT activeSnowCount=SnowCount; bool suiteRunning=false; int suiteMode=2,suiteSecond=0; double suiteFpsSum=0; std::vector<std::wstring> suiteLines; std::wstring lastSuiteReport; float elapsed=0;
 ComPtr<ID3D11Device> dev; ComPtr<ID3D11DeviceContext> ctx; ComPtr<IDXGISwapChain> swap;
 ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11Texture2D> depth; ComPtr<ID3D11DepthStencilView> dsv;
 ComPtr<ID3D11Buffer> vb, cb, snowVB, snowIB; ComPtr<ID3D11VertexShader> vs,snowVS; ComPtr<ID3D11PixelShader> ps,snowPS;
 ComPtr<ID3D11InputLayout> layout,snowLayout; ComPtr<ID3D11BlendState> blend; ComPtr<ID3D11DepthStencilState> snowDepth;
 ComPtr<ID3D11RasterizerState> raster; ComPtr<ID3D11Query> qStart,qEnd,qDisjoint;
 std::vector<Vertex> vertices; UINT vertexCount=0; double fps=0,avg=0,p95=0,gpuMs=0; std::array<double,180> times{}; size_t ti=0,tc=0; unsigned frames=0; clock::time_point start,last,sample;
 float cpu=0,ram=0,vram=0,budget=0; ULONGLONG prevCpu=0;
 bool fail(const wchar_t* s,HRESULT h=E_FAIL){ wchar_t b[256]; swprintf_s(b,L"%s\nHRESULT: 0x%08X",s,(unsigned)h); MessageBoxW(hwnd,b,L"X-Engine Forest Gen 2.1 0.1.1",MB_ICONERROR); return false; }
 void tri(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT4 color){
   XMVECTOR A=XMLoadFloat3(&a),B=XMLoadFloat3(&b),C=XMLoadFloat3(&c);
   XMFLOAT3 n; XMStoreFloat3(&n,XMVector3Normalize(XMVector3Cross(B-A,C-A)));
   vertices.push_back({a,n,color}); vertices.push_back({b,n,color}); vertices.push_back({c,n,color});
 }
 void quad(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,XMFLOAT4 color){ tri(a,b,c,color); tri(a,c,d,color); }
 void box(float x,float y,float z,float sx,float sy,float sz,XMFLOAT4 c){
   float x0=x-sx/2,x1=x+sx/2,y0=y-sy/2,y1=y+sy/2,z0=z-sz/2,z1=z+sz/2;
   quad({x0,y0,z0},{x0,y1,z0},{x1,y1,z0},{x1,y0,z0},c);
   quad({x1,y0,z1},{x1,y1,z1},{x0,y1,z1},{x0,y0,z1},c);
   quad({x0,y0,z1},{x0,y1,z1},{x0,y1,z0},{x0,y0,z0},c);
   quad({x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1},c);
   quad({x0,y1,z0},{x0,y1,z1},{x1,y1,z1},{x1,y1,z0},c);
   quad({x0,y0,z1},{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},c);
 }
 void cylinder(float x,float z,float y0,float y1,float r0,float r1,int seg,XMFLOAT4 c){
   for(int i=0;i<seg;i++){ float a=XM_2PI*i/seg,b=XM_2PI*(i+1)/seg;
     XMFLOAT3 p0{x+cosf(a)*r0,y0,z+sinf(a)*r0},p1{x+cosf(b)*r0,y0,z+sinf(b)*r0};
     XMFLOAT3 q0{x+cosf(a)*r1,y1,z+sinf(a)*r1},q1{x+cosf(b)*r1,y1,z+sinf(b)*r1};
     quad(p0,q0,q1,p1,c);
   }
 }

 void tubeBetween(XMFLOAT3 a,XMFLOAT3 b,float r0,float r1,int seg,XMFLOAT4 color){
   XMVECTOR A=XMLoadFloat3(&a),B=XMLoadFloat3(&b),axis=XMVector3Normalize(B-A);
   XMVECTOR ref=fabsf(XMVectorGetY(axis))<0.88f?XMVectorSet(0,1,0,0):XMVectorSet(1,0,0,0);
   XMVECTOR u=XMVector3Normalize(XMVector3Cross(axis,ref)),v=XMVector3Normalize(XMVector3Cross(axis,u));
   XMFLOAT3 U,V;XMStoreFloat3(&U,u);XMStoreFloat3(&V,v);
   for(int i=0;i<seg;i++){
     float t0=XM_2PI*i/seg,t1=XM_2PI*(i+1)/seg;
     XMFLOAT3 p0{a.x+(U.x*cosf(t0)+V.x*sinf(t0))*r0,a.y+(U.y*cosf(t0)+V.y*sinf(t0))*r0,a.z+(U.z*cosf(t0)+V.z*sinf(t0))*r0};
     XMFLOAT3 p1{a.x+(U.x*cosf(t1)+V.x*sinf(t1))*r0,a.y+(U.y*cosf(t1)+V.y*sinf(t1))*r0,a.z+(U.z*cosf(t1)+V.z*sinf(t1))*r0};
     XMFLOAT3 q0{b.x+(U.x*cosf(t0)+V.x*sinf(t0))*r1,b.y+(U.y*cosf(t0)+V.y*sinf(t0))*r1,b.z+(U.z*cosf(t0)+V.z*sinf(t0))*r1};
     XMFLOAT3 q1{b.x+(U.x*cosf(t1)+V.x*sinf(t1))*r1,b.y+(U.y*cosf(t1)+V.y*sinf(t1))*r1,b.z+(U.z*cosf(t1)+V.z*sinf(t1))*r1};
     quad(p0,q0,q1,p1,color);
   }
 }

 void smoothTube(XMFLOAT3 a,XMFLOAT3 b,float r0,float r1,int seg,XMFLOAT4 color){
   XMVECTOR A=XMLoadFloat3(&a),B=XMLoadFloat3(&b),axis=XMVector3Normalize(B-A);
   XMVECTOR ref=fabsf(XMVectorGetY(axis))<0.88f?XMVectorSet(0,1,0,0):XMVectorSet(1,0,0,0);
   XMVECTOR U=XMVector3Normalize(XMVector3Cross(axis,ref)),V=XMVector3Normalize(XMVector3Cross(axis,U));
   XMFLOAT3 u,v;XMStoreFloat3(&u,U);XMStoreFloat3(&v,V);
   auto emit=[&](XMFLOAT3 p,XMFLOAT3 n){vertices.push_back({p,n,color});};
   for(int i=0;i<seg;i++){
     float t0=XM_2PI*i/seg,t1=XM_2PI*(i+1)/seg;
     XMFLOAT3 n0{u.x*cosf(t0)+v.x*sinf(t0),u.y*cosf(t0)+v.y*sinf(t0),u.z*cosf(t0)+v.z*sinf(t0)};
     XMFLOAT3 n1{u.x*cosf(t1)+v.x*sinf(t1),u.y*cosf(t1)+v.y*sinf(t1),u.z*cosf(t1)+v.z*sinf(t1)};
     XMFLOAT3 p0{a.x+n0.x*r0,a.y+n0.y*r0,a.z+n0.z*r0},p1{a.x+n1.x*r0,a.y+n1.y*r0,a.z+n1.z*r0};
     XMFLOAT3 q0{b.x+n0.x*r1,b.y+n0.y*r1,b.z+n0.z*r1},q1{b.x+n1.x*r1,b.y+n1.y*r1,b.z+n1.z*r1};
     emit(p0,n0);emit(q0,n0);emit(q1,n1);emit(p0,n0);emit(q1,n1);emit(p1,n1);
   }
 }
 void needleSprig(XMFLOAT3 origin,XMFLOAT3 axis,float scale,unsigned seed,XMFLOAT4 color){
   XMVECTOR A=XMVector3Normalize(XMLoadFloat3(&axis));
   XMVECTOR ref=fabsf(XMVectorGetY(A))<0.82f?XMVectorSet(0,1,0,0):XMVectorSet(1,0,0,0);
   XMVECTOR S=XMVector3Normalize(XMVector3Cross(A,ref));
   XMVECTOR U=XMVector3Normalize(XMVector3Cross(S,A));
   XMFLOAT3 side,up;XMStoreFloat3(&side,S);XMStoreFloat3(&up,U);
   for(int i=0;i<5;i++){
     float t=0.16f+i*0.145f;
     float len=scale*(0.30f+0.12f*hashf(seed+i*13));
     for(int sign=-1;sign<=1;sign+=2){
       float spread=(0.50f+0.16f*hashf(seed+i*29+sign))*len;
       XMFLOAT3 base{origin.x+axis.x*t,origin.y+axis.y*t,origin.z+axis.z*t};
       XMFLOAT3 tip{base.x+side.x*spread*sign+up.x*len*0.20f,base.y+side.y*spread*sign+up.y*len*0.20f,base.z+side.z*spread*sign+up.z*len*0.20f};
       XMFLOAT3 bladeWidth{up.x*len*0.055f,up.y*len*0.055f,up.z*len*0.055f};
       XMFLOAT3 left{base.x+bladeWidth.x,base.y+bladeWidth.y,base.z+bladeWidth.z},right{base.x-bladeWidth.x,base.y-bladeWidth.y,base.z-bladeWidth.z};
       XMFLOAT4 varied=color;float shade=0.84f+0.28f*hashf(seed+i*7+sign*3);
       varied.x*=shade;varied.y*=shade;varied.z*=shade;
       tri(base,tip,left,varied);tri(base,right,tip,varied);
     }
   }
 }
 void coniferBough(XMFLOAT3 origin,XMFLOAT3 axis,float scale,unsigned seed,XMFLOAT4 foliage){
   // A primary bough is not a bare stick: it carries layered secondary sprays
   // distributed around its full length, with crossed needle fans for volume.
   XMVECTOR A=XMVector3Normalize(XMLoadFloat3(&axis));
   XMVECTOR ref=fabsf(XMVectorGetY(A))<0.82f?XMVectorSet(0,1,0,0):XMVectorSet(1,0,0,0);
   XMVECTOR S=XMVector3Normalize(XMVector3Cross(A,ref));
   XMVECTOR U=XMVector3Normalize(XMVector3Cross(S,A));
   XMFLOAT3 side,up;XMStoreFloat3(&side,S);XMStoreFloat3(&up,U);
   for(int level=0;level<5;level++){
     float t=0.20f+level*0.145f;
     XMFLOAT3 anchor{origin.x+axis.x*t,origin.y+axis.y*t,origin.z+axis.z*t};
     float taper=(1.0f-t*0.48f)*scale;
     for(int radial=0;radial<4;radial++){
       float angle=XM_2PI*(radial+0.5f*(level&1))/4.0f+0.17f*hashf(seed+level*71+radial*19);
       float ca=cosf(angle),sa=sinf(angle);
       XMFLOAT3 radialDir{side.x*ca+up.x*sa,side.y*ca+up.y*sa,side.z*ca+up.z*sa};
       float len=(0.42f+0.12f*hashf(seed+level*37+radial*13))*taper;
       XMFLOAT3 twigTip{
         anchor.x+axis.x*len*0.24f+radialDir.x*len,
         anchor.y+axis.y*len*0.24f+radialDir.y*len,
         anchor.z+axis.z*len*0.24f+radialDir.z*len
       };
       XMFLOAT3 twigAxis{twigTip.x-anchor.x,twigTip.y-anchor.y,twigTip.z-anchor.z};
       XMFLOAT4 shade=foliage;
       float variation=0.78f+0.34f*hashf(seed+level*113+radial*31);
       shade.x*=variation;shade.y*=variation;shade.z*=variation;
       smoothTube(anchor,twigTip,0.027f*scale,0.004f*scale,5,shade);
       needleSprig(anchor,twigAxis,0.78f*taper,seed+level*991+radial*127,shade);
       XMFLOAT3 end{anchor.x+twigAxis.x*0.72f,anchor.y+twigAxis.y*0.72f,anchor.z+twigAxis.z*0.72f};
       needleSprig(end,twigAxis,0.54f*taper,seed+level*577+radial*83,shade);
     }
   }
 }
 void ellipsoid(XMFLOAT3 c,XMFLOAT3 r,int slices,int stacks,XMFLOAT4 color){
   for(int y=0;y<stacks;y++){
     float v0=-XM_PIDIV2+XM_PI*y/stacks,v1=-XM_PIDIV2+XM_PI*(y+1)/stacks;
     for(int x=0;x<slices;x++){
       float u0=XM_2PI*x/slices,u1=XM_2PI*(x+1)/slices;
       auto point=[&](float u,float v){return XMFLOAT3{c.x+r.x*cosf(v)*cosf(u),c.y+r.y*sinf(v),c.z+r.z*cosf(v)*sinf(u)};};
       XMFLOAT3 a=point(u0,v0),b=point(u0,v1),d=point(u1,v0),e=point(u1,v1);
       tri(a,b,d,color);tri(d,b,e,color);
     }
   }
 }

 void pine(float x,float z,float scale,unsigned seed){
   const size_t treeVertexStart=vertices.size();
   XMFLOAT4 bark{0.12f,0.055f,0.032f,1}, barkLight{0.22f,0.11f,0.06f,1};
   XMFLOAT4 deep{0.008f,0.052f,0.038f,1},green{0.012f,0.12f,0.078f,1},green2{0.025f,0.19f,0.115f,1},green3{0.055f,0.25f,0.15f,1};
   XMFLOAT4 snow{0.83f,0.91f,0.97f,1},snowShade{0.60f,0.74f,0.85f,1};
   const float h=(9.0f+hashf(seed+81)*2.5f)*scale;
   const float trunkR=0.30f*scale;
   smoothTube({x,0,z},{x+0.04f*scale,h*0.96f,z-0.03f*scale},trunkR,trunkR*0.12f,18,bark);
   for(int k=0;k<8;k++){
     float a=XM_2PI*k/8.0f;
     smoothTube({x+cosf(a)*0.82f*scale,0.08f*scale,z+sinf(a)*0.82f*scale},
                {x+cosf(a)*0.14f*scale,0.86f*scale,z+sinf(a)*0.14f*scale},
                0.14f*scale,0.055f*scale,7,barkLight);
   }
   const bool distant=(z>72.0f||fabsf(x)>17.0f);
   const int tiers=scale<0.62f?5:(distant?6:10);
   for(int tier=0;tier<tiers;tier++){
     float t=float(tier)/(tiers-1);
     float y=h*(0.17f+t*0.73f);
     float reach=(3.05f*(1.0f-t*0.83f))*scale;
     int branches=scale<0.62f?8:(distant?8:(14+(tier%2)*4));
     for(int j=0;j<branches;j++){
       float angle=XM_2PI*(j+0.5f*(tier%2))/branches+0.18f*hashf(seed+tier*101+j*17);
       float jitter=0.80f+0.38f*hashf(seed*7+tier*53+j*29);
       float len=reach*jitter;
       float droop=(0.20f+0.40f*t)*scale;
       XMFLOAT3 root{x+cosf(angle)*trunkR*0.45f,y,z+sinf(angle)*trunkR*0.45f};
       XMFLOAT3 tip{x+cosf(angle)*len,y-droop,z+sinf(angle)*len};
       XMFLOAT3 mid{x+cosf(angle)*len*0.55f,y-droop*0.32f,z+sinf(angle)*len*0.55f};
       XMFLOAT4 foliage=(j%5==0)?green3:((j%3==0)?green2:((tier%2)?green:deep));
       smoothTube(root,mid,0.12f*scale*(1-t*0.55f),0.065f*scale,8,foliage);
       smoothTube(mid,tip,0.065f*scale,0.009f*scale,7,foliage);
       XMFLOAT3 axis{tip.x-root.x,tip.y-root.y,tip.z-root.z};
       for(int q=0;q<2;q++){
         float u=0.32f+q*0.25f;
         XMFLOAT3 origin{root.x+axis.x*u,root.y+axis.y*u,root.z+axis.z*u};
         XMFLOAT3 shoot{cosf(angle+XM_PIDIV2)*(0.30f+0.06f*q)*scale+axis.x*0.22f,
                        0.10f*scale+axis.y*0.16f,
                        sinf(angle+XM_PIDIV2)*(0.30f+0.06f*q)*scale+axis.z*0.22f};
         XMFLOAT3 shootTip{origin.x+shoot.x,origin.y+shoot.y,origin.z+shoot.z};
         smoothTube(origin,shootTip,0.040f*scale,0.008f*scale,5,green2);
         coniferBough(origin,shoot,0.82f*scale,seed+tier*311+j*17+q*7,foliage);
         XMFLOAT3 side{-sinf(angle)*0.055f*scale,0,cosf(angle)*0.055f*scale};
         XMFLOAT3 sa{origin.x+side.x,origin.y+0.055f*scale,origin.z+side.z};
         XMFLOAT3 sb{origin.x-side.x,origin.y+0.055f*scale,origin.z-side.z};
         XMFLOAT3 sc{shootTip.x-side.x*0.35f,shootTip.y+0.04f*scale,shootTip.z-side.z*0.35f};
         XMFLOAT3 sd{shootTip.x+side.x*0.35f,shootTip.y+0.04f*scale,shootTip.z+side.z*0.35f};
         quad(sa,sb,sc,sd,(q==1)?snow:snowShade);
       }
       for(int twig=0;twig<1;twig++){
         float u=0.62f+twig*0.22f;
         XMFLOAT3 ta{root.x+axis.x*u,root.y+axis.y*u,root.z+axis.z*u};
         XMFLOAT3 tb{ta.x+cosf(angle+XM_PIDIV2)*(twig?0.34f:-0.28f)*scale,
                     ta.y-0.10f*scale,
                     ta.z+sinf(angle+XM_PIDIV2)*(twig?0.34f:-0.28f)*scale};
         smoothTube(ta,tb,0.035f*scale,0.006f*scale,5,green2);
         XMFLOAT3 twigAxis{tb.x-ta.x,tb.y-ta.y,tb.z-ta.z};
         needleSprig(ta,twigAxis,0.58f*scale,seed+j*43+twig*19+tier*67,green3);
       }
     }
   }
   smoothTube({x,h*0.76f,z},{x+0.015f*scale,h*1.08f,z-0.012f*scale},0.09f*scale,0.003f*scale,8,green3);
   // Irregular terminal leader and short upper whorls replace the old stacked balls.
   for(int k=0;k<7;k++){
     float a=XM_2PI*k/7.0f+hashf(seed+k*17)*0.28f;
     float y=h*(0.76f+0.035f*(k%3));
     XMFLOAT3 root{x+cosf(a)*0.035f*scale,y,z+sinf(a)*0.035f*scale};
     XMFLOAT3 tip{x+cosf(a)*(0.58f+0.12f*hashf(seed+k*29))*scale,
                  y-0.22f*scale,
                  z+sinf(a)*(0.58f+0.12f*hashf(seed+k*29))*scale};
     smoothTube(root,tip,0.035f*scale,0.004f*scale,5,green2);
     needleSprig(root,{tip.x-root.x,tip.y-root.y,tip.z-root.z},0.58f*scale,seed+900+k,green3);
   }
   const float terrainOffset=groundHeight(x,z);
   for(size_t vi=treeVertexStart;vi<vertices.size();++vi) vertices[vi].p.y+=terrainOffset;
 }

 void birchBranch(XMFLOAT3 start,XMFLOAT3 direction,float length,float radius,int depth,unsigned seed){
   XMVECTOR D=XMVector3Normalize(XMLoadFloat3(&direction));
   XMFLOAT3 dir;XMStoreFloat3(&dir,D);
   XMFLOAT3 end{start.x+dir.x*length,start.y+dir.y*length,start.z+dir.z*length};
   XMFLOAT4 bark{0.72f,0.75f,0.73f,1};
   smoothTube(start,end,radius,radius*0.70f,7,bark);
   if(depth<=0)return;
   XMVECTOR dv=XMLoadFloat3(&dir);
   XMVECTOR ref=fabsf(dir.y)<0.88f?XMVectorSet(0,1,0,0):XMVectorSet(1,0,0,0);
   XMVECTOR side=XMVector3Normalize(XMVector3Cross(dv,ref));
   XMVECTOR up=XMVector3Normalize(XMVector3Cross(side,dv));
   XMFLOAT3 S,U;XMStoreFloat3(&S,side);XMStoreFloat3(&U,up);
   for(int child=0;child<2;child++){
     float sign=child?1.0f:-1.0f;
     float spread=0.36f+0.18f*hashf(seed+child*31+depth*7);
     XMFLOAT3 next{
       dir.x*0.68f+S.x*spread*sign+U.x*0.12f,
       dir.y*0.58f+S.y*spread*sign+U.y*(0.22f+0.10f*hashf(seed+child*17)),
       dir.z*0.68f+S.z*spread*sign+U.z*0.12f
     };
     XMFLOAT3 origin{start.x+dir.x*length*0.57f,start.y+dir.y*length*0.57f,start.z+dir.z*length*0.57f};
     birchBranch(origin,next,length*(0.58f+0.08f*hashf(seed+child*13)),radius*0.58f,depth-1,seed*3u+child+17u);
   }
 }
 void birch(float x,float z,float scale,unsigned seed){
   const size_t first=vertices.size();
   XMFLOAT3 base{x,0.0f,z};
   birchBranch(base,{0.035f*scale,1.0f,-0.025f*scale},10.5f*scale,0.17f*scale,4,seed);
   // Broken dark bark marks characteristic of a silver birch.
   for(int k=0;k<6;k++){
     float y=(1.1f+k*1.35f)*scale;
     float r=(0.17f*(1.0f-y/(11.0f*scale)))*scale;
     if(r<0.018f*scale)continue;
     cylinder(x+0.035f*scale*y/10.5f,z-0.025f*scale*y/10.5f,y,y+0.055f*scale,r,r*0.94f,9,{0.16f,0.18f,0.17f,1});
   }
   const float offset=groundHeight(x,z);
   for(size_t vi=first;vi<vertices.size();++vi)vertices[vi].p.y+=offset;
 }

 void rock(float x,float z,float s,unsigned seed){
   const size_t rockVertexStart=vertices.size();
   XMFLOAT4 c{0.34f+0.08f*hashf(seed),0.40f+0.08f*hashf(seed+1),0.48f+0.1f*hashf(seed+2),1};
   // Low-poly faceted boulder.
   for(int i=0;i<8;i++){float a=XM_2PI*i/8,b=XM_2PI*(i+1)/8;
     XMFLOAT3 p{x+cosf(a)*s,0.12f,z+sinf(a)*s},q{x+cosf(b)*s,0.12f,z+sinf(b)*s},top{x+0.12f*s,0.12f+s*0.72f,z-0.08f*s};
     tri(p,top,q,c);
   }
   const float terrainOffset=groundHeight(x,z);
   for(size_t vi=rockVertexStart;vi<vertices.size();++vi) vertices[vi].p.y+=terrainOffset;
 }
 void buildScene(){
   vertices.reserve(5200000);
   XMFLOAT4 snowGround{0.56f,0.68f,0.77f,1}, road{0.22f,0.34f,0.43f,1}, track{0.36f,0.48f,0.55f,1};
   // Continuous rolling snow terrain: a dense height field with broad drifts and fine undulation.
   // The old single flat quad made every tree appear to sit on a tabletop.
   const int terrainX=92,terrainZ=250;
   const float terrainW=84.0f,terrainD=268.0f;
   for(int iz=0;iz<terrainZ;iz++){
     float z0=-18.0f+terrainD*iz/terrainZ,z1=-18.0f+terrainD*(iz+1)/terrainZ;
     for(int ix=0;ix<terrainX;ix++){
       float x0=-42.0f+terrainW*ix/terrainX,x1=-42.0f+terrainW*(ix+1)/terrainX;
       auto point=[](float x,float z){return XMFLOAT3{x,groundHeight(x,z),z};};
       XMFLOAT3 a=point(x0,z0),b=point(x0,z1),c=point(x1,z1),d=point(x1,z0);
       float n=valueNoise(x0*0.16f,z0*0.16f);
       XMFLOAT4 col{0.53f+0.11f*n,0.64f+0.12f*n,0.73f+0.13f*n,1};
       tri(a,b,c,col);tri(a,c,d,col);
     }
   }
   // A gently bending path made from many joined snow panels.
   for(int i=0;i<34;i++){
     float z0=-12+i*7.8f,z1=z0+8.0f;
     float bend0=sinf(z0*0.018f)*2.1f,bend1=sinf(z1*0.018f)*2.1f;
     quad({bend0-3.1f,0.015f,z0},{bend1-3.1f,0.015f,z1},{bend1+3.1f,0.015f,z1},{bend0+3.1f,0.015f,z0},road);
     quad({bend0-1.85f,0.026f,z0},{bend1-1.85f,0.026f,z1},{bend1-0.95f,0.026f,z1},{bend0-0.95f,0.026f,z0},track);
     quad({bend0+0.95f,0.026f,z0},{bend1+0.95f,0.026f,z1},{bend1+1.85f,0.026f,z1},{bend0+1.85f,0.026f,z0},track);
   }
   // Soft snow berms along both path edges.
   for(int i=0;i<70;i++){float z=-10+i*3.65f,b=sinf(z*0.018f)*2.1f;
     cylinder(b-3.5f,z,0,0.55f,0.62f,0.48f,7,{0.78f,0.87f,0.93f,1});
     cylinder(b+3.5f,z,0,0.55f,0.62f,0.48f,7,{0.78f,0.87f,0.93f,1});
   }
   // Layered conifers, staggered to create a deep forest corridor.
   unsigned seed=1;
   for(int row=0;row<23;row++){
     float z=-4+row*9.5f;
     for(int side=-1;side<=1;side+=2){
       float x=side*(7.4f+hashf(seed++)*5.4f);
       pine(x,z+(hashf(seed++)-0.5f)*3.2f,0.78f+hashf(seed++)*0.58f,seed++);
       if(row%2==0) pine(side*(16.0f+hashf(seed++)*5.0f),z+4.0f,0.82f+hashf(seed++)*0.6f,seed++);
     }
   }
   // Dense, irregular understory: seedlings, saplings and scattered stones.
   for(int i=0;i<72;i++){
     float z=-8+hashf(i*19+3)*232.0f, side=(i%2)?1.0f:-1.0f;
     float x=side*(5.2f+hashf(i*31+8)*12.5f);
     if(i%4==0) rock(x,z,0.28f+hashf(i*7)*0.82f,i);
     else pine(x,z,0.24f+hashf(i*13)*0.43f,i+500);
   }
   // A second, broken background tree line creates overlapping silhouettes instead of two rows.
   for(int i=0;i<12;i++){
     float z=18.0f+hashf(i*41+91)*214.0f;
     float side=(i%2)?1.0f:-1.0f;
     float x=side*(19.0f+hashf(i*17+5)*18.0f);
     pine(x,z,0.66f+hashf(i*23+7)*0.58f,3000u+i);
   }
   // Leafless silver birches add a second species and break the repeated conifer outline.
   for(int i=0;i<10;i++){
     float z=8.0f+hashf(i*59+211)*205.0f;
     float side=(i%2)?1.0f:-1.0f;
     float x=side*(11.0f+hashf(i*37+19)*10.0f);
     birch(x,z,0.72f+hashf(i*43+3)*0.48f,4200u+i);
   }
   // Fallen trunks and exposed roots break the repeated vertical rhythm.
   for(int i=0;i<9;i++){
     float z=12.0f+i*23.0f, x=((i%2)?1.0f:-1.0f)*(7.5f+hashf(i*77)*2.5f);
     float len=3.8f+hashf(i*13)*2.4f, yaw=0.35f+hashf(i*29)*0.55f;
     XMFLOAT3 a{x,0.18f,z},b{x+cosf(yaw)*len,0.10f,z+sinf(yaw)*len};
     smoothTube(a,b,0.24f,0.10f,12,{0.16f,0.085f,0.052f,1});
     for(int k=0;k<4;k++){
       float t=0.22f+k*0.18f;
       XMFLOAT3 p{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
       XMFLOAT3 q{p.x+(k%2?0.7f:-0.8f),p.y+0.45f,p.z+(k%2?-0.5f:0.6f)};
       smoothTube(p,q,0.075f,0.008f,6,{0.12f,0.065f,0.04f,1});
     }
   }
   // Warm lanterns: dark posts, glowing amber housings and snow caps.
   for(int i=0;i<18;i++){
     float z=4+i*12.0f,b=sinf(z*0.018f)*2.1f,side=(i%2)?1.0f:-1.0f,x=b+side*4.8f;
     box(x,1.35f,z,0.13f,2.7f,0.13f,{0.10f,0.13f,0.17f,1});
     box(x,2.72f,z,0.58f,0.48f,0.58f,{0.95f,0.55f,0.18f,1});
     box(x,3.02f,z,0.68f,0.12f,0.68f,{0.82f,0.91f,0.97f,1});
   }
 }
 bool makeBuffer(ID3D11Buffer** out,const void* data,UINT bytes,UINT bind){
   D3D11_BUFFER_DESC d{}; d.ByteWidth=bytes; d.Usage=D3D11_USAGE_IMMUTABLE; d.BindFlags=bind;
   D3D11_SUBRESOURCE_DATA s{data,0,0}; HRESULT h=dev->CreateBuffer(&d,&s,out); return SUCCEEDED(h);
 }
 bool init(HWND h){
   hwnd=h; RECT r{}; GetClientRect(h,&r); width=std::max(1L,r.right-r.left); height=std::max(1L,r.bottom-r.top);
   DXGI_SWAP_CHAIN_DESC sc{}; sc.BufferCount=2; sc.BufferDesc.Width=width; sc.BufferDesc.Height=height; sc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sc.OutputWindow=h; sc.SampleDesc.Count=1; sc.Windowed=TRUE; sc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
   D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0},got{};
   HRESULT hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,levels,3,D3D11_SDK_VERSION,&sc,&swap,&dev,&got,&ctx);
   if(FAILED(hr)) return fail(L"D3D11 device creation failed.",hr);
   ComPtr<ID3D11Texture2D> back; hr=swap->GetBuffer(0,IID_PPV_ARGS(&back)); if(FAILED(hr))return fail(L"Backbuffer failed.",hr);
   hr=dev->CreateRenderTargetView(back.Get(),nullptr,&rtv); if(FAILED(hr))return fail(L"RTV failed.",hr);
   D3D11_TEXTURE2D_DESC dd{}; dd.Width=width;dd.Height=height;dd.MipLevels=1;dd.ArraySize=1;dd.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;dd.SampleDesc.Count=1;dd.BindFlags=D3D11_BIND_DEPTH_STENCIL;
   hr=dev->CreateTexture2D(&dd,nullptr,&depth);if(FAILED(hr))return fail(L"Depth texture failed.",hr);
   hr=dev->CreateDepthStencilView(depth.Get(),nullptr,&dsv);if(FAILED(hr))return fail(L"DSV failed.",hr);
   buildScene(); vertexCount=(UINT)vertices.size();
   if(!makeBuffer(vb.GetAddressOf(),vertices.data(),vertexCount*sizeof(Vertex),D3D11_BIND_VERTEX_BUFFER))return fail(L"Scene vertex buffer failed.");
   static const char* shader=R"SH(
cbuffer Frame:register(b0){row_major float4x4 vp;row_major float4x4 view;float4 cameraPos;float time;float3 pad;};
struct V{float3 p:POSITION;float3 n:NORMAL;float4 c:COLOR;};
struct O{float4 p:SV_POSITION;float3 w:TEXCOORD0;float3 n:NORMAL;float4 c:COLOR;float fog:TEXCOORD1;};
O VSMain(V v){O o;float3 p=v.p;float sway=sin(time*0.55+p.z*0.11+p.x*0.17)*0.035*saturate(p.y*0.16);p.x+=sway;o.w=p;o.n=normalize(v.n);o.c=v.c;o.p=mul(vp,float4(p,1));o.fog=saturate((length(p-cameraPos.xyz)-48.0)/175.0);return o;}
float hashNoise(float3 p){return frac(sin(dot(p,float3(127.1,311.7,74.7)))*43758.5453);}
float4 PSMain(O i):SV_TARGET{
 float3 N=normalize(i.n),V=normalize(cameraPos.xyz-i.w);
 float3 L=normalize(float3(-0.42,0.84,-0.32)),H=normalize(L+V);
 float diffuse=saturate(dot(N,L)),hemi=saturate(N.y*0.5+0.5);
 float rough=lerp(0.82,0.34,saturate(i.c.r*0.9));
 float spec=pow(saturate(dot(N,H)),lerp(18.0,72.0,1.0-rough))*0.16;
 float noise=hashNoise(floor(i.w*float3(31,57,31)));
 float macro=hashNoise(floor(i.w*float3(3.7,5.1,3.7)));
 float fine=hashNoise(i.w*float3(73.0,91.0,73.0));
 float grain=(noise-0.5)*0.075+(macro-0.5)*0.10+(fine-0.5)*0.025;
 float3 base=i.c.rgb*(0.93+grain);
 float3 lit=base*(0.24+0.31*hemi+0.78*diffuse)+spec;
 float rim=pow(1-saturate(dot(N,V)),3.0);
 lit+=rim*float3(0.20,0.31,0.40)*0.10;
 // Subtle cool skylight and warmer direct sun produce more natural color separation.
 lit+=base*float3(0.055,0.075,0.10)*hemi;
 float snowMask=saturate((N.y-0.12)*2.4)*step(0.60,base.r);
 lit=lerp(lit,lit*float3(1.05,1.09,1.13),snowMask*0.12);
 float sparkle=pow(saturate(sin(i.w.x*19+i.w.z*11+i.w.y*31+time*0.3)),24)*step(0.62,base.r);
 lit+=sparkle*0.12;
 lit=lerp(lit,float3(0.34,0.47,0.59),i.fog);
 lit=lit/(1+lit);lit=pow(saturate(lit),1/2.2);
 return float4(lit,1);
}
)SH";
   ComPtr<ID3DBlob> bvs,bps,err;
   hr=D3DCompile(shader,strlen(shader),"Forest.hlsl",nullptr,nullptr,"VSMain","vs_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&bvs,&err);if(FAILED(hr))return fail(L"Forest vertex shader compile failed.");
   hr=D3DCompile(shader,strlen(shader),"Forest.hlsl",nullptr,nullptr,"PSMain","ps_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&bps,&err);if(FAILED(hr))return fail(L"Forest pixel shader compile failed.");
   if(FAILED(dev->CreateVertexShader(bvs->GetBufferPointer(),bvs->GetBufferSize(),nullptr,&vs)))return fail(L"Forest VS create failed.");
   if(FAILED(dev->CreatePixelShader(bps->GetBufferPointer(),bps->GetBufferSize(),nullptr,&ps)))return fail(L"Forest PS create failed.");
   D3D11_INPUT_ELEMENT_DESC il[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},{"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}};
   hr=dev->CreateInputLayout(il,3,bvs->GetBufferPointer(),bvs->GetBufferSize(),&layout);if(FAILED(hr))return fail(L"Forest input layout failed.");
   D3D11_BUFFER_DESC cbd{};cbd.ByteWidth=sizeof(Frame);cbd.Usage=D3D11_USAGE_DEFAULT;cbd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
   hr=dev->CreateBuffer(&cbd,nullptr,&cb);if(FAILED(hr))return fail(L"Frame constant buffer failed.");
   const XMFLOAT2 corners[6]={{-1,-1},{-1,1},{1,-1},{1,-1},{-1,1},{1,1}};
   std::vector<Vertex> dummy; (void)corners;
   std::vector<Snow> flakes;flakes.reserve(SnowCount);
   for(UINT i=0;i<SnowCount;i++){float f=(float)i;flakes.push_back({XMFLOAT4((hashf(i*3)-0.5f)*52,hashf(i*7)*32,hashf(i*13)*235-8,0.055f+hashf(i*23)*0.11f),XMFLOAT4(hashf(i*31),hashf(i*37),hashf(i*41),f*0.754877f)});}
   if(!makeBuffer(snowIB.GetAddressOf(),flakes.data(),(UINT)(flakes.size()*sizeof(Snow)),D3D11_BIND_VERTEX_BUFFER))return fail(L"Snow instance buffer failed.");
   struct SV{XMFLOAT2 corner;}; const SV quad[6]={{{-1,-1}},{{-1,1}},{{1,-1}},{{1,-1}},{{-1,1}},{{1,1}}};
   if(!makeBuffer(snowVB.GetAddressOf(),quad,sizeof(quad),D3D11_BIND_VERTEX_BUFFER))return fail(L"Snow quad buffer failed.");
   static const char* snowShader=R"SN(
cbuffer Frame:register(b0){row_major float4x4 vp;row_major float4x4 view;float4 cameraPos;float time;float3 pad;};
struct V{float2 corner:CORNER;float4 ps:INSTANCEPOS;float4 phase:PHASE;};
struct O{float4 p:SV_POSITION;float2 uv:TEXCOORD0;float alpha:TEXCOORD1;};
O VSMain(V v){O o;float fall=frac(time*0.105+v.phase.x);float3 c=v.ps.xyz;c.y=29.0-fall*34.0;c.x+=sin(time*0.42+v.phase.w*7)*1.1+v.phase.y*0.7;c.z+=cos(time*0.19+v.phase.w*5)*0.7;float2 off=v.corner*v.ps.w;o.p=mul(vp,float4(c+float3(off,0),1));o.uv=v.corner;o.alpha=0.36+v.phase.z*0.48;return o;}
float4 PSMain(O i):SV_TARGET{float r=dot(i.uv,i.uv);float a=(1-smoothstep(0.22,1.0,r))*i.alpha;return float4(0.78,0.91,1.0,a);}
)SN";
   ComPtr<ID3DBlob> sv,sp;
   hr=D3DCompile(snowShader,strlen(snowShader),"Snow.hlsl",nullptr,nullptr,"VSMain","vs_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&sv,&err);if(FAILED(hr))return fail(L"Snow VS compile failed.");
   hr=D3DCompile(snowShader,strlen(snowShader),"Snow.hlsl",nullptr,nullptr,"PSMain","ps_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&sp,&err);if(FAILED(hr))return fail(L"Snow PS compile failed.");
   if(FAILED(dev->CreateVertexShader(sv->GetBufferPointer(),sv->GetBufferSize(),nullptr,&snowVS)))return fail(L"Snow VS create failed.");
   if(FAILED(dev->CreatePixelShader(sp->GetBufferPointer(),sp->GetBufferSize(),nullptr,&snowPS)))return fail(L"Snow PS create failed.");
   D3D11_INPUT_ELEMENT_DESC sil[]={{"CORNER",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"INSTANCEPOS",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,0,D3D11_INPUT_PER_INSTANCE_DATA,1},{"PHASE",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,16,D3D11_INPUT_PER_INSTANCE_DATA,1}};
   hr=dev->CreateInputLayout(sil,3,sv->GetBufferPointer(),sv->GetBufferSize(),&snowLayout);if(FAILED(hr))return fail(L"Snow input layout failed.");
   D3D11_BLEND_DESC bd{};bd.RenderTarget[0].BlendEnable=TRUE;bd.RenderTarget[0].SrcBlend=D3D11_BLEND_SRC_ALPHA;bd.RenderTarget[0].DestBlend=D3D11_BLEND_INV_SRC_ALPHA;bd.RenderTarget[0].BlendOp=D3D11_BLEND_OP_ADD;bd.RenderTarget[0].SrcBlendAlpha=D3D11_BLEND_ONE;bd.RenderTarget[0].DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;bd.RenderTarget[0].BlendOpAlpha=D3D11_BLEND_OP_ADD;bd.RenderTarget[0].RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
   hr=dev->CreateBlendState(&bd,&blend);if(FAILED(hr))return fail(L"Snow blend state failed.");
   D3D11_DEPTH_STENCIL_DESC ds{};ds.DepthEnable=TRUE;ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;ds.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
   hr=dev->CreateDepthStencilState(&ds,&snowDepth);if(FAILED(hr))return fail(L"Snow depth state failed.");
   D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;
   hr=dev->CreateRasterizerState(&rd,&raster);if(FAILED(hr))return fail(L"Rasterizer failed.");
   D3D11_QUERY_DESC qd{};qd.Query=D3D11_QUERY_TIMESTAMP;hr=dev->CreateQuery(&qd,&qStart);if(FAILED(hr))return fail(L"GPU query failed.");
   hr=dev->CreateQuery(&qd,&qEnd);if(FAILED(hr))return fail(L"GPU query failed.");
   qd.Query=D3D11_QUERY_TIMESTAMP_DISJOINT;hr=dev->CreateQuery(&qd,&qDisjoint);if(FAILED(hr))return fail(L"GPU query failed.");
   start=last=sample=clock::now();FILETIME a{},b{},c{},d{};if(GetProcessTimes(GetCurrentProcess(),&a,&b,&c,&d))prevCpu=FileTime(c)+FileTime(d);
   return true;
 }
 static ULONGLONG FileTime(const FILETIME& f){ULARGE_INTEGER u{};u.LowPart=f.dwLowDateTime;u.HighPart=f.dwHighDateTime;return u.QuadPart;}

 void writeClipboard(const std::wstring& value){
   if(OpenClipboard(hwnd)){
     EmptyClipboard();
     HGLOBAL m=GlobalAlloc(GMEM_MOVEABLE,(value.size()+1)*sizeof(wchar_t));
     if(m){void*p=GlobalLock(m);if(p){memcpy(p,value.c_str(),(value.size()+1)*sizeof(wchar_t));GlobalUnlock(m);if(!SetClipboardData(CF_UNICODETEXT,m))GlobalFree(m);}else GlobalFree(m);}
     CloseClipboard();
   }
 }
 void copyStats(){
   if(!lastSuiteReport.empty()){writeClipboard(lastSuiteReport);return;}
   std::wstringstream out;
   out<<L"X-Engine Forest Generation 2 Alpha 0.1.1 benchmark\r\nScene: Snowy pine forest path\r\nGPU: Direct3D 11 hardware adapter\r\n"
      <<std::fixed<<std::setprecision(2)<<L"FPS: "<<fps<<L"\r\nFrame time avg: "<<avg<<L" ms\r\nGPU time: "<<gpuMs<<L" ms\r\nScene vertices: "<<vertexCount
      <<L"\r\nSnow particles: "<<(snowOn?activeSnowCount:0)<<L"\r\nSnow: "<<(snowOn?L"ON":L"OFF")<<L"\r\n";
   writeClipboard(out.str());
 }
 void startSuite(){
   if(suiteRunning)return;
   suiteRunning=true;suiteMode=2;suiteSecond=0;suiteFpsSum=0;frames=0;sample=clock::now();
   suiteLines.clear();
   suiteLines.push_back(L"X-Engine Forest Generation 2 Alpha 0.1.1 AUTOMATED BENCHMARK");
   suiteLines.push_back(L"Each condition: 5 seconds; one FPS sample per second.");
   suiteLines.push_back(L"Conditions: 18000 snow / 9000 snow / no snow.");
   lastSuiteReport.clear();snowOn=true;activeSnowCount=SnowCount;
   SetWindowTextW(hwnd,L"X-Engine Gen 2.1 | Test 1/3: 18000 snow");
 }
 void suiteTick(double measuredFps,double frameMs){
   if(!suiteRunning)return;
   const wchar_t* mode=suiteMode==2?L"FULL_SNOW_18000":(suiteMode==1?L"HALF_SNOW_9000":L"NO_SNOW");
   std::wstringstream line;
   line<<mode<<L" | second "<<(suiteSecond+1)<<L"/5 | FPS "<<std::fixed<<std::setprecision(2)<<measuredFps<<L" | frame "<<frameMs<<L" ms";
   suiteLines.push_back(line.str());suiteFpsSum+=measuredFps;suiteSecond++;
   if(suiteSecond>=5){
     std::wstringstream summary;
     summary<<L"AVERAGE "<<mode<<L" | "<<std::fixed<<std::setprecision(2)<<suiteFpsSum/5.0<<L" FPS";
     suiteLines.push_back(summary.str());
     suiteMode--;suiteSecond=0;suiteFpsSum=0;
     if(suiteMode<0){
       suiteRunning=false;snowOn=true;activeSnowCount=SnowCount;
       std::wstringstream report;for(const auto& item:suiteLines)report<<item<<L"\r\n";
       lastSuiteReport=report.str();writeClipboard(lastSuiteReport);
       SetWindowTextW(hwnd,L"X-Engine Gen 2.1 | 15-second benchmark copied to clipboard");
       return;
     }
     snowOn=suiteMode>0;
     activeSnowCount=suiteMode==2?SnowCount:(suiteMode==1?HalfSnowCount:0);
   }
 }

 void render(){
   auto now=clock::now();double dt=std::chrono::duration<double,std::milli>(now-last).count();last=now;if(dt>0&&dt<5000){times[ti]=dt;ti=(ti+1)%times.size();tc=std::min(tc+1,times.size());}
   elapsed=std::chrono::duration<float>(now-start).count();
   float camX=sinf(elapsed*0.075f)*0.38f;
   XMMATRIX viewM=XMMatrixLookAtLH(XMVectorSet(camX,5.15f,-13.5f,1),XMVectorSet(0,5.0f,43,1),XMVectorSet(0,1,0,0));
   XMMATRIX proj=XMMatrixPerspectiveFovLH(XMConvertToRadians(66),float(width)/float(height),0.1f,360);
   Frame f{};XMStoreFloat4x4(&f.vp,XMMatrixTranspose(viewM*proj));XMStoreFloat4x4(&f.view,XMMatrixTranspose(viewM));f.cameraPos=XMFLOAT4(camX,4.7f,-12.5f,1);f.time=elapsed;ctx->UpdateSubresource(cb.Get(),0,nullptr,&f,0,0);
   const float clear[4]={0.055f,0.105f,0.17f,1};ctx->ClearRenderTargetView(rtv.Get(),clear);ctx->ClearDepthStencilView(dsv.Get(),D3D11_CLEAR_DEPTH,1,0);
   ID3D11RenderTargetView* target=rtv.Get();ctx->OMSetRenderTargets(1,&target,dsv.Get());D3D11_VIEWPORT vp{0,0,float(width),float(height),0,1};ctx->RSSetViewports(1,&vp);ctx->RSSetState(raster.Get());
   ctx->Begin(qDisjoint.Get());ctx->End(qStart.Get());
   UINT stride=sizeof(Vertex),offset=0;ID3D11Buffer* b=vb.Get();ctx->IASetVertexBuffers(0,1,&b,&stride,&offset);ctx->IASetInputLayout(layout.Get());ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);ID3D11Buffer* c=cb.Get();ctx->VSSetConstantBuffers(0,1,&c);ctx->PSSetConstantBuffers(0,1,&c);ctx->Draw(vertexCount,0);
   if(snowOn&&activeSnowCount>0){ID3D11Buffer* sb[]={snowVB.Get(),snowIB.Get()};UINT ss[]={sizeof(XMFLOAT2),sizeof(Snow)};UINT so[]={0,0};ctx->IASetVertexBuffers(0,2,sb,ss,so);ctx->IASetInputLayout(snowLayout.Get());ctx->VSSetShader(snowVS.Get(),nullptr,0);ctx->PSSetShader(snowPS.Get(),nullptr,0);ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);ctx->OMSetDepthStencilState(snowDepth.Get(),0);ctx->DrawInstanced(6,activeSnowCount,0,0);ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);}
   ctx->End(qEnd.Get());swap->Present(0,0);
   UINT64 a=0,btime=0;D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dis{};if(ctx->GetData(qDisjoint.Get(),&dis,sizeof(dis),0)==S_OK&&!dis.Disjoint&&dis.Frequency&&ctx->GetData(qStart.Get(),&a,sizeof(a),0)==S_OK&&ctx->GetData(qEnd.Get(),&btime,sizeof(btime),0)==S_OK&&btime>=a)gpuMs=double(btime-a)*1000.0/dis.Frequency;
   frames++;double e=std::chrono::duration<double>(now-sample).count();if(e>=1){fps=frames/e;avg=1000.0/fps;frames=0;sample=now;suiteTick(fps,avg);std::vector<double> sorted(times.begin(),times.begin()+tc);if(!sorted.empty()){std::sort(sorted.begin(),sorted.end());p95=sorted[(size_t)ceil(sorted.size()*0.95)-1];}
     FILETIME x{},y{},z{},w{};if(GetProcessTimes(GetCurrentProcess(),&x,&y,&z,&w)){ULONGLONG t=FileTime(z)+FileTime(w);DWORD n=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);if(prevCpu&&n)cpu=(double(t-prevCpu)/1e7)/(e*n)*100;prevCpu=t;}
     PROCESS_MEMORY_COUNTERS_EX m{};m.cb=sizeof(m);if(GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof(m)))ram=double(m.WorkingSetSize)/(1024*1024);
     std::wstringstream title;title<<L"X-Engine Forest Gen 2.1 0.1.1 | "<<std::fixed<<std::setprecision(1)<<fps<<L" FPS | "<<vertexCount/3<<L" triangles | "<<(snowOn?activeSnowCount:0)<<L" snowflakes | F1 snow F2 copy F3 15s suite";SetWindowTextW(hwnd,title.str().c_str());
   }
 }
public:
 bool run(HINSTANCE inst,int show){
   WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=[](HWND h,UINT m,WPARAM w,LPARAM l)->LRESULT{ForestApp* a=(ForestApp*)GetWindowLongPtrW(h,GWLP_USERDATA);if(m==WM_NCCREATE){auto*c=(CREATESTRUCTW*)l;a=(ForestApp*)c->lpCreateParams;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)a);}if(a){if(m==WM_SIZE&&w!=SIZE_MINIMIZED){a->width=LOWORD(l);a->height=HIWORD(l);return 0;}if(m==WM_KEYDOWN&&w==VK_F1){if(!a->suiteRunning){a->snowOn=!a->snowOn;a->activeSnowCount=SnowCount;}return 0;}if(m==WM_KEYDOWN&&w==VK_F2){a->copyStats();return 0;}if(m==WM_KEYDOWN&&w==VK_F3){a->startSuite();return 0;}if(m==WM_DESTROY){PostQuitMessage(0);return 0;}}return DefWindowProcW(h,m,w,l);};wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"XEngineForestGen21";RegisterClassExW(&wc);
   HWND h=CreateWindowExW(0,wc.lpszClassName,L"X-Engine Forest Generation 2 Alpha 0.1.1",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1280,800,nullptr,nullptr,inst,this);if(!h)return false;hwnd=h;if(!init(h))return false;ShowWindow(h,show);UpdateWindow(h);
   MSG msg{};bool go=true;while(go){while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){go=false;break;}TranslateMessage(&msg);DispatchMessageW(&msg);}if(go)render();}return true;
 }
};
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int n){ForestApp app;return app.run(h,n)?0:1;}
