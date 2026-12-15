// GLSL ES 3.00 kaynakları
#pragma once
#include <string>

namespace sh {

static const char* VS_STD = R"(#version 300 es
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec4 aCol; layout(location=3) in vec2 aUV;
uniform mat4 uVP;
out vec3 vW; out vec3 vN; out vec4 vC; out vec2 vUV;
void main(){ vW=aPos; vN=aNrm; vC=aCol; vUV=aUV; gl_Position=uVP*vec4(aPos,1.0); }
)";

// Ortak aydınlatma (parça shader başına eklenir)
static const char* FS_PRE = R"(#version 300 es
precision highp float;
uniform vec3 uEye;
uniform vec3 uLDir[4];
uniform vec3 uLCol[4];
uniform vec3 uAmbSky; uniform vec3 uAmbGnd;
uniform vec4 uFog;
uniform float uExposure;
uniform float uTime;
vec3 tonemap(vec3 c){ c*=uExposure; c=(c*(2.51*c+0.03))/(c*(2.43*c+0.59)+0.14); return pow(clamp(c,0.0,1.0), vec3(0.4545)); }
vec3 applyFog(vec3 c, vec3 wp){ float d=length(wp-uEye); float f=1.0-exp(-d*uFog.a); return mix(c,uFog.rgb,f*0.85); }
vec3 lightDiffuse(vec3 n){ vec3 s=mix(uAmbGnd,uAmbSky,n.y*0.5+0.5); for(int i=0;i<4;i++) s+=uLCol[i]*max(dot(n,uLDir[i]),0.0); return s; }
vec3 lightSpec(vec3 n, vec3 v, float pw){ vec3 s=vec3(0.0); for(int i=0;i<4;i++){ vec3 h=normalize(uLDir[i]+v); s+=uLCol[i]*pow(max(dot(n,h),0.0),pw);} return s; }
float hash12(vec2 p){ vec3 p3=fract(vec3(p.xyx)*0.1031); p3+=dot(p3,p3.yzx+33.33); return fract((p3.x+p3.y)*p3.z); }
)";

static const char* FS_LIT = R"(
in vec3 vW; in vec3 vN; in vec4 vC; in vec2 vUV;
out vec4 oCol;
void main(){
  vec3 n=normalize(vN); vec3 v=normalize(uEye-vW);
  vec3 alb=vC.rgb*vC.rgb;
  vec3 c=alb*lightDiffuse(n)*0.85 + lightSpec(n,v,24.0)*0.03*vC.r;
  c=mix(c, vC.rgb*3.0, vC.a);
  c=applyFog(c,vW);
  oCol=vec4(tonemap(c),1.0);
}
)";

// Çim: biçme şeritleri, çizgiler, yıpranma
static const char* FS_GRASS = R"(
in vec3 vW; in vec3 vN; in vec4 vC; in vec2 vUV;
uniform sampler2D uGrass; uniform sampler2D uVar;
out vec4 oCol;
float lcov(float d, float fw){ float w=0.06; float we=max(w,fw*0.8); return (1.0-smoothstep(we-fw*0.5,we+fw*0.5,d))*(w/we); }
float segV(vec2 p, float x, float L){ return length(vec2(abs(p.x-x), max(abs(p.y)-L,0.0))); }   // x=sabit çizgi
float segH(vec2 p, float z, float x0, float x1){ return length(vec2(max(max(x0-abs(p.x), abs(p.x)-x1),0.0), abs(abs(p.y)-z))); } // z=sabit (|x| aralığı)
float circ(vec2 p, vec2 c, float R, vec2 dx, vec2 dy, out float fr){ vec2 n=normalize(p-c+vec2(1e-5)); fr=length(vec2(dot(dx,n),dot(dy,n))); return abs(length(p-c)-R); }
float markings(vec2 p, vec2 dx, vec2 dy){
  float fx=length(vec2(dx.x,dy.x)), fz=length(vec2(dx.y,dy.y));
  vec2 a=abs(p);
  if(a.x>53.2||a.y>34.8) return 0.0;
  // kaba eleme: hiçbir çizgiye yakın olmayan pikseller (çoğunluk) hesabı atlar
  float mg=0.5+3.0*max(fx,fz);
  float nx=min(min(abs(a.x-52.5),a.x),min(abs(a.x-36.0),abs(a.x-47.0)));
  float nz=min(min(abs(a.y-34.0),abs(a.y-20.16)),abs(a.y-9.16));
  float r0=length(p), r1=length(vec2(a.x,p.y)-vec2(41.5,0.0));
  float nc=min(abs(r0-9.15),abs(r1-9.15));
  float nk=abs(length(a-vec2(52.5,34.0))-1.0);
  if(min(min(nx,nz),min(min(nc,nk),min(r0,r1)))>mg) return 0.0;
  float sx = p.x>0.0 ? 1.0 : -1.0;
  vec2 q=vec2(abs(p.x),p.y);
  float dv=min(min(segV(q,52.5,34.0), segV(p,0.0,34.0)), min(segV(q,36.0,20.16), segV(q,47.0,9.16)));
  float dh=min(min(segH(p,34.0,0.0,52.5), segH(p,20.16,36.0,52.5)), segH(p,9.16,47.0,52.5));
  float c=max(lcov(dv,fx), lcov(dh,fz));
  float fr; float dc=circ(p,vec2(0.0),9.15,dx,dy,fr); c=max(c,lcov(dc,fr));
  if(abs(p.x)<36.0){ dc=circ(p,vec2(sx*41.5,0.0),9.15,dx,dy,fr); c=max(c,lcov(dc,fr)); }
  if(abs(p.x)<52.5 && abs(p.y)<34.0){ dc=circ(p,vec2(sx*52.5,(p.y>0.0?1.0:-1.0)*34.0),1.0,dx,dy,fr); c=max(c,lcov(dc,fr)); }
  float fs=max(fx,fz);
  float sp=min(length(p), length(q-vec2(41.5,0.0)));
  c=max(c, 1.0-smoothstep(0.11-fs*0.5,0.11+fs*0.5,sp));
  return c*step(abs(p.x),52.6)*step(abs(p.y),34.1);
}
void main(){
  vec2 p=vW.xz;
  vec3 g1=texture(uGrass,p*0.31).rgb, g2=texture(uGrass,p*0.047+vec2(0.37,0.11)).rgb;
  vec3 alb=mix(g1,g2,0.42);
  alb*=alb*1.6;
  vec4 vr=texture(uVar,(p+vec2(64.5,44.5))/vec2(129.0,89.0));
  vec3 v=normalize(uEye-vW);
  // biçme şeritleri: bakış yönüne göre parlaklık değişir
  float band=mod(floor((p.x+52.5)/5.25),2.0)*2.0-1.0;
  vec2 vd=normalize(v.xz+vec2(1e-4));
  float inStripe=step(abs(p.x),55.5)*step(abs(p.y),37.0);
  float stripe=band*(0.055+0.035*vd.x)*inStripe;
  alb*=(1.0+stripe)*(0.86+0.28*vr.r);
  // yıpranma: toprak tonu
  vec3 dirt=vec3(0.062,0.058,0.040);
  alb=mix(alb,dirt*(0.85+0.3*g1.g*3.0),vr.g*0.6);
  // saha dışı koyu zemin
  vec2 a=abs(p);
  float outer=clamp(step(57.6,a.x)+step(38.9,a.y),0.0,1.0);
  vec3 rough=alb*vec3(0.78,0.86,0.80);
  alb=mix(alb,rough,clamp(outer,0.0,1.0));
  vec2 dpx=dFdx(p), dpy=dFdy(p);
  float line=markings(p,dpx,dpy);
  vec3 paint=vec3(0.80,0.82,0.80)*(0.82+0.5*g1.g);
  alb=mix(alb,paint,line*0.95*(1.0-outer));
  // aydınlatma
  vec3 n=vec3(0.0,1.0,0.0);
  vec3 c=alb*lightDiffuse(n);
  float sheen=0.035*(1.0+stripe*1.5);
  c+=lightSpec(n,v,18.0)*sheen*(1.0-outer);
  // ışıkların sahanın ortasına odaklanması
  float focus=1.0-0.12*smoothstep(25.0,70.0,length(p*vec2(0.8,1.1)));
  c*=focus;
  c=applyFog(c,vW);
  oCol=vec4(tonemap(c),1.0);
}
)";

static const char* VS_SKY = R"(#version 300 es
layout(location=0) in vec3 aPos;
uniform mat4 uInvVP;
out vec3 vRay;
void main(){ vec4 f=uInvVP*vec4(aPos.xy,1.0,1.0); vRay=f.xyz/f.w; gl_Position=vec4(aPos.xy,0.99999,1.0); }
)";
static const char* FS_SKY = R"(
in vec3 vRay; out vec4 oCol;
void main(){
  vec3 r=normalize(vRay-uEye);
  float h=r.y;
  vec3 top=vec3(0.010,0.014,0.030), hor=vec3(0.060,0.055,0.060);
  vec3 c=mix(hor,top,smoothstep(-0.05,0.6,h));
  c+=vec3(0.10,0.07,0.04)*exp(-abs(h)*9.0)*0.6;   // şehir ışıması
  vec2 sc=floor(vec2(atan(r.z,r.x)*220.0, h*220.0));
  float st=step(0.9975,hash12(sc))*smoothstep(0.15,0.5,h);
  c+=vec3(st)*0.25;
  oCol=vec4(tonemap(c),1.0);
}
)";

// LED şerit ve reklam panoları (ışıyan)
static const char* FS_LED = R"(
in vec3 vW; in vec3 vN; in vec4 vC; in vec2 vUV;
uniform vec3 uTeamA; uniform vec3 uTeamB; uniform sampler2D uText; uniform float uMode;  // 0 şerit, 1 pano
out vec4 oCol;
void main(){
  if(vUV.x<0.0){ vec3 c=vec3(0.02,0.02,0.025)*lightDiffuse(normalize(vN)); oCol=vec4(tonemap(applyFog(c,vW)),1.0); return; }
  float u=vUV.x, v=fract(vUV.y);
  float speed= uMode>0.5 ? 2.5 : 1.2;
  float x=u-uTime*speed;
  float seg=floor(x/18.0);
  float fx=fract(x/18.0);
  float h=fract(sin(seg*12.9898)*43758.5453);
  vec3 bg = h<0.35 ? uTeamA : (h<0.55 ? uTeamB : vec3(0.02,0.025,0.035));
  // metin bandı
  vec2 tuv=vec2(x/(32.0*(uMode>0.5?0.92:1.15)), 1.0-v);
  float txt=texture(uText,tuv).r;
  vec3 ink = h<0.55 ? vec3(1.0) : mix(uTeamA,vec3(1.0),0.45);
  vec3 c=mix(bg*0.55, ink, txt);
  // LED pikselleri
  vec2 pix=fract(vec2(u*14.0, v*(uMode>0.5?12.0:14.0)));
  float dots=smoothstep(0.5,0.1,length(pix-0.5));
  c*= 0.55+0.6*dots;
  c*= 1.0-0.25*smoothstep(0.92,1.0,fx);
  c*=1.7;
  c=applyFog(c,vW);
  oCol=vec4(tonemap(c),1.0);
}
)";

// Seyirci: örnekli dörtgenler
static const char* VS_CROWD = R"(#version 300 es
layout(location=0) in vec2 aCorner;
layout(location=4) in vec3 iPos;
layout(location=5) in vec4 iData;
uniform mat4 uVP; uniform float uTime; uniform float uExcite;
out vec2 vUV; out vec3 vW; flat out vec4 vData; out float vLit;
float h1(float n){ return fract(sin(n)*43758.5453); }
void main(){
  float yaw=iData.x*6.2831853-3.14159265;
  vec3 fwd=vec3(cos(yaw),0.0,sin(yaw));
  vec3 right=vec3(-fwd.z,0.0,fwd.x);
  float ph=iData.w*6.2831853;
  float r1=h1(iData.w*97.3+iData.y*13.1);
  float excite=uExcite;
  float jumpOn=step(1.0-excite*0.95, r1);
  float bob=sin(uTime*(1.1+r1)+ph)*0.02;
  float jump=max(0.0,sin(uTime*7.5+ph))*0.28*jumpOn;
  float w=0.60+0.08*r1, h=1.22+0.1*r1;
  vec3 p=iPos+right*(aCorner.x*w)+vec3(0.0,aCorner.y*h+bob+jump-0.12,0.0)+fwd*0.12;
  float variant=floor(iData.y*255.0+0.5);
  float row=jumpOn>0.5 ? 1.0 : 0.0;
  vUV=vec2((variant+aCorner.x+0.5)/16.0, (row+1.0-aCorner.y)/2.0);
  vW=p; vData=iData;
  vLit=mix(1.0,0.55,clamp((iPos.y-2.0)/28.0,0.0,1.0));
  gl_Position=uVP*vec4(p,1.0);
}
)";
static const char* FS_CROWD = R"(
in vec2 vUV; in vec3 vW; flat in vec4 vData; in float vLit;
uniform sampler2D uAtlas; uniform vec3 uHome[2]; uniform vec3 uAway[2];
out vec4 oCol;
vec3 pal(float h){
  if(h<0.2) return vec3(0.08,0.08,0.09); if(h<0.4) return vec3(0.55,0.55,0.58);
  if(h<0.55) return vec3(0.12,0.16,0.30); if(h<0.7) return vec3(0.35,0.08,0.07);
  if(h<0.85) return vec3(0.75,0.72,0.66); return vec3(0.15,0.25,0.12);
}
void main(){
  vec4 t=texture(uAtlas,vUV);
  if(t.a<0.08) discard;
  float h=fract(sin(vData.w*311.7+vData.y*71.3)*43758.5453);
  float tint=floor(vData.z*255.0+0.5);
  vec3 shirt = tint<0.5 ? uHome[h<0.75?0:1] : (tint<1.5 ? uAway[h<0.75?0:1] : pal(h));
  shirt*=0.8+0.3*fract(h*13.7);
  float sk=fract(h*7.31);
  vec3 skin = sk<0.6 ? vec3(0.80,0.58,0.45) : (sk<0.85 ? vec3(0.58,0.40,0.28) : vec3(0.30,0.20,0.14));
  vec3 darkc = vec3(0.05,0.045,0.04)+vec3(0.12,0.09,0.05)*fract(h*3.7);
  vec3 alb=shirt*shirt*t.r + skin*skin*t.g + darkc*t.b;
  vec3 c=alb*vLit*1.25*(uAmbSky*2.0+uLCol[0]*0.9);
  c=applyFog(c,vW);
  oCol=vec4(tonemap(c), t.a);
}
)";

// Kale ağı: dalgalanma
static const char* VS_NET = R"(#version 300 es
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec4 aCol; layout(location=3) in vec2 aUV;
uniform mat4 uVP; uniform vec4 uRipple; uniform float uRippleT;
out vec3 vW; out vec3 vN; out vec2 vUV;
void main(){
  vec3 p=aPos;
  float d=length(p-uRipple.xyz);
  float w=uRipple.w*exp(-uRippleT*2.2)*exp(-d*1.2)*aCol.a;
  p+=normalize(aNrm)*w*(0.55*cos(d*5.0-uRippleT*14.0));
  p.y-=0.03*aCol.a;  // hafif sarkma
  vW=p; vN=aNrm; vUV=aUV;
  gl_Position=uVP*vec4(p,1.0);
}
)";
static const char* FS_NET = R"(
in vec3 vW; in vec3 vN; in vec2 vUV;
uniform sampler2D uTex;
out vec4 oCol;
void main(){
  vec4 t=texture(uTex,vUV);
  if(t.a<0.05) discard;
  vec3 n=normalize(vN);
  vec3 c=vec3(0.85)*(lightDiffuse(n)*0.6+lightDiffuse(-n)*0.4);
  c=applyFog(c,vW);
  oCol=vec4(tonemap(c),t.a);
}
)";

static const char* VS_FLAG = R"(#version 300 es
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec4 aCol; layout(location=3) in vec2 aUV;
uniform mat4 uVP; uniform float uTime;
out vec3 vW; out vec3 vN; out vec4 vC; out vec2 vUV;
void main(){
  vec3 p=aPos+aNrm*sin(uTime*7.0-aUV.x*5.0+aPos.x)*0.06*aUV.x;
  vW=p; vN=aNrm; vC=aCol; vUV=aUV;
  gl_Position=uVP*vec4(p,1.0);
}
)";

// Işık parlaması: kameraya dönük örnekli dörtgen, toplamalı karışım
static const char* VS_GLOW = R"(#version 300 es
layout(location=0) in vec2 aCorner;
layout(location=4) in vec4 iPosSize;
uniform mat4 uVP; uniform vec3 uRight; uniform vec3 uUp;
out vec2 vQ; out vec3 vW;
void main(){
  vec3 p=iPosSize.xyz+(uRight*aCorner.x+uUp*(aCorner.y-0.5))*iPosSize.w*2.0;
  vQ=vec2(aCorner.x*2.0,(aCorner.y-0.5)*2.0); vW=p;
  gl_Position=uVP*vec4(p,1.0);
}
)";
static const char* FS_GLOW = R"(
in vec2 vQ; in vec3 vW; uniform float uGlow; out vec4 oCol;
void main(){
  float r2=dot(vQ,vQ);
  float core=exp(-r2*40.0)*2.0, halo=exp(-r2*6.0)*0.35;
  vec3 c=vec3(1.0,0.97,0.9)*(core+halo)*uGlow;
  oCol=vec4(c,1.0);
}
)";

}  // namespace sh

namespace sh {
// ---------------- Derili karakter ----------------
static const char* VS_SKIN = R"(#version 300 es
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in uvec4 aBones;
layout(location=3) in vec4 aW; layout(location=4) in uvec4 aReg; layout(location=5) in vec4 aDet;
uniform mat4 uVP; uniform vec4 uBones[66]; uniform float uHairVol;
out vec3 vW; out vec3 vN; out vec3 vRest; flat out int vReg; out vec4 vDet;
void main(){
  vec3 p=aPos; if(aReg.x==5u) p+=aNrm*uHairVol;
  vec4 P=vec4(p,1.0); vec3 sp=vec3(0.0), sn=vec3(0.0);
  for(int k=0;k<4;k++){
    int b=int(aBones[k])*3; float w=aW[k];
    vec4 r0=uBones[b], r1=uBones[b+1], r2=uBones[b+2];
    sp+=w*vec3(dot(r0,P),dot(r1,P),dot(r2,P));
    sn+=w*vec3(dot(r0.xyz,aNrm),dot(r1.xyz,aNrm),dot(r2.xyz,aNrm));
  }
  vW=sp; vN=sn; vRest=aPos; vReg=int(aReg.x); vDet=aDet;
  gl_Position=uVP*vec4(sp,1.0);
}
)";
static const char* FS_SKIN = R"(
in vec3 vW; in vec3 vN; in vec3 vRest; flat in int vReg; in vec4 vDet;
uniform vec3 uSkin; uniform vec3 uHair; uniform vec3 uShirt; uniform vec3 uShirt2; uniform vec3 uShorts;
uniform vec3 uSocks; uniform vec3 uBoots; uniform vec3 uNumCol; uniform int uStyle; uniform int uNumber;
uniform sampler2D uDigits; uniform float uSelect;
out vec4 oCol;
float digitAt(vec2 uv, int d){ if(uv.x<0.0||uv.x>1.0||uv.y<0.0||uv.y>1.0) return 0.0; return texture(uDigits, vec2((float(d)+uv.x)/10.0, 1.0-uv.y)).r; }
float numMask(vec2 uv){
  if(uNumber<10) return digitAt(vec2((uv.x-0.25)*2.0, uv.y), uNumber);
  return max(digitAt(vec2(uv.x*2.0+0.06, uv.y), uNumber/10), digitAt(vec2(uv.x*2.0-1.06, uv.y), uNumber-(uNumber/10)*10));
}
vec3 lin(vec3 c){ return c*c; }
void main(){
  vec3 n=normalize(vN); vec3 v=normalize(uEye-vW);
  vec3 alb; float spec=0.02, pw=16.0, sheen=0.0;
  if(vReg==1){
    alb=uShirt;
    if(uStyle==1){ float s=step(0.5,fract(vRest.x*6.0+0.25)); alb=mix(uShirt,uShirt2,s); }
    else if(uStyle==2){ float s=step(0.5,fract(vRest.y*6.5)); alb=mix(uShirt,uShirt2,s); }
    else if(uStyle==3){ alb= vRest.x>0.0 ? uShirt : uShirt2; }
    else if(uStyle==4){ float d=abs(vRest.x*0.75+(vRest.y-1.30)*0.66); alb=mix(uShirt,uShirt2,step(d,0.055)); }
    // yaka ve kol bandı ikincil renkte
    float trim = step(1.515, vRest.y)*step(abs(vRest.x),0.09) ;
    alb=mix(alb,uShirt2,trim*0.9);
    // sırt numarası
    vec2 nb=vec2((0.115-vRest.x)/0.23, (vRest.y-1.13)/0.25);
    if(vRest.z<-0.03) alb=mix(alb,uNumCol,numMask(nb));
    // göğüs küçük numara
    vec2 nf=vec2((vRest.x+0.135)/0.07,(vRest.y-1.34)/0.065);
    if(vRest.z>0.06) alb=mix(alb,uNumCol,numMask(nf)*0.9);
    sheen=0.25; spec=0.05; pw=10.0;
  } else if(vReg==2){ alb=uShorts; sheen=0.2; spec=0.05; pw=10.0;
    vec2 ns=vec2((vRest.x-0.075)/0.06,(vRest.y-0.80)/0.06);
    if(vRest.z>0.02) alb=mix(alb,uNumCol*0.9+uShorts*0.1,numMask(ns)*0.8);
  } else if(vReg==3){ alb=uSocks; float band=step(0.47,vRest.y)*step(vRest.y,0.50); alb=mix(alb,uShirt2,band*0.85); sheen=0.15;
  } else if(vReg==4){ alb=uBoots; spec=0.35; pw=40.0;
  } else if(vReg==5){ alb=uHair; spec=0.06; pw=12.0;
  } else { alb=uSkin; spec=0.06; pw=14.0; }
  alb=lin(alb);
  alb=mix(alb, lin(vDet.rgb)*(vReg==0? (uSkin.r*0.6+0.55):1.0), vDet.a);
  vec3 dif=lightDiffuse(n);
  // derinin yumuşak ışık geçirgenliği
  if(vReg==0) dif=mix(dif, lightDiffuse(normalize(n+vec3(0.0,0.35,0.0))), 0.35);
  vec3 c=alb*dif;
  c+=lightSpec(n,v,pw)*spec;
  float fr=pow(1.0-max(dot(n,v),0.0),3.0);
  c+=alb*fr*sheen*1.2+vec3(0.9,0.95,1.0)*fr*0.06;
  c+=vec3(1.0,0.95,0.6)*fr*uSelect*0.8;
  c=applyFog(c,vW);
  oCol=vec4(tonemap(c),1.0);
}
)";
// Düzlemsel gölge: deri + ışık yönünde zemine izdüşüm
static const char* VS_SKIN_SHADOW = R"(#version 300 es
layout(location=0) in vec3 aPos; layout(location=2) in uvec4 aBones; layout(location=3) in vec4 aW;
uniform mat4 uVP; uniform vec4 uBones[66]; uniform vec3 uSDir;
void main(){
  vec4 P=vec4(aPos,1.0); vec3 sp=vec3(0.0);
  for(int k=0;k<4;k++){ int b=int(aBones[k])*3; float w=aW[k];
    sp+=w*vec3(dot(uBones[b],P),dot(uBones[b+1],P),dot(uBones[b+2],P)); }
  float t=max(sp.y,0.0)/max(-uSDir.y,0.05);
  vec3 g=sp+uSDir*t; g.y=0.012;
  gl_Position=uVP*vec4(g,1.0);
}
)";
static const char* VS_OBJ_SHADOW = R"(#version 300 es
layout(location=0) in vec3 aPos;
uniform mat4 uVP; uniform mat4 uModel; uniform vec3 uSDir;
void main(){
  vec3 sp=(uModel*vec4(aPos,1.0)).xyz;
  float t=max(sp.y,0.0)/max(-uSDir.y,0.05);
  vec3 g=sp+uSDir*t; g.y=0.012;
  gl_Position=uVP*vec4(g,1.0);
}
)";
static const char* FS_SHADOW = R"(#version 300 es
precision mediump float; uniform float uDark; out vec4 oCol;
void main(){ oCol=vec4(vec3(1.0-uDark),1.0); }
)";
// Top: çizgisel panel deseni (kesik ikosahedron)
static const char* VS_BALL = R"(#version 300 es
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm;
uniform mat4 uVP; uniform mat4 uModel; uniform mat4 uRot;
out vec3 vW; out vec3 vN; out vec3 vO;
void main(){ vec4 w=uModel*vec4(aPos,1.0); vW=w.xyz; vN=(uRot*vec4(aNrm,0.0)).xyz; vO=aNrm; gl_Position=uVP*w; }
)";
static const char* FS_BALL = R"(
in vec3 vW; in vec3 vN; in vec3 vO;
uniform vec3 uBallA; uniform vec3 uBallB;
out vec4 oCol;
const float PHI=1.6180339;
void main(){
  vec3 d=normalize(vO);
  // 12 beşgen merkezi (ikosahedron köşeleri)
  vec3 P[12]=vec3[12](vec3(0,1,PHI),vec3(0,-1,PHI),vec3(0,1,-PHI),vec3(0,-1,-PHI),vec3(1,PHI,0),vec3(-1,PHI,0),
    vec3(1,-PHI,0),vec3(-1,-PHI,0),vec3(PHI,0,1),vec3(-PHI,0,1),vec3(PHI,0,-1),vec3(-PHI,0,-1));
  float m1=-2.0, m2=-2.0;
  for(int i=0;i<12;i++){ float k=dot(d,normalize(P[i])); if(k>m1){m2=m1;m1=k;} else if(k>m2) m2=k; }
  float ang=acos(clamp(m1,-1.0,1.0));
  vec3 alb=vec3(0.92);
  float pent=1.0-smoothstep(0.30,0.32,ang);
  float ring=smoothstep(0.30,0.32,ang)*(1.0-smoothstep(0.44,0.46,ang));
  alb=mix(alb,uBallA,pent);
  alb=mix(alb,uBallB,ring*0.85);
  float seam=1.0-smoothstep(0.0,0.012,abs(m1-m2)*0.5);
  alb*=1.0-seam*0.35;
  alb*=alb;
  vec3 n=normalize(vN); vec3 v=normalize(uEye-vW);
  vec3 c=alb*lightDiffuse(n)+lightSpec(n,v,70.0)*0.35;
  c=applyFog(c,vW);
  oCol=vec4(tonemap(c),1.0);
}
)";
// Zemin işareti (kontrol edilen oyuncu halkası)
static const char* VS_MARK = R"(#version 300 es
layout(location=0) in vec2 aCorner;
uniform mat4 uVP; uniform vec3 uCenter; uniform float uSize; uniform float uYaw;
out vec2 vQ;
void main(){ vec2 q=vec2(aCorner.x*2.0,(aCorner.y-0.5)*2.0); vQ=q;
  vec3 p=uCenter+vec3(q.x*uSize,0.0,q.y*uSize); p.y=0.02; gl_Position=uVP*vec4(p,1.0); }
)";
static const char* FS_MARK = R"(#version 300 es
precision highp float; in vec2 vQ; uniform vec4 uColor; uniform float uYaw; uniform float uPulse; out vec4 oCol;
void main(){
  float r=length(vQ);
  float ring=smoothstep(0.62,0.70,r)*(1.0-smoothstep(0.80,0.88,r));
  vec2 dir=vec2(cos(uYaw),sin(uYaw));
  float a=dot(normalize(vQ+1e-5),dir);
  float arrow=step(0.70,r)*(1.0-step(1.0,r))*smoothstep(0.93,0.985,a);
  float glow=exp(-pow((r-0.75)*5.0,2.0))*0.35;
  float al=max(ring,arrow)*(0.85+0.15*uPulse)+glow*0.5;
  oCol=vec4(uColor.rgb, al*uColor.a);
}
)";
}  // namespace sh
