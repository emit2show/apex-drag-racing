#include "car_renderer.h"
#include "icon_art.h"
#include "hand_paint.h"
#include "vinyl_art.h"
#include "wheel_art.h"
#include "fx_textures.h"
#include "../core/video.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include <rlgl.h>

// Layered car renderer. Every aftermarket part is placed from the car's own outline (CarAnchors), in metres,
// so the same part sits correctly on a low coupe, a hatchback or a wagon.

namespace drag {

namespace {

constexpr float kDeg = 0.0174532925f;

const char* kVs330 =
    "#version 330\n"
    "in vec3 vertexPosition; in vec2 vertexTexCoord; in vec4 vertexColor;\n"
    "out vec2 fragTexCoord; out vec4 fragColor; out vec2 fragPos;\n"
    "uniform mat4 mvp;\n"
    "void main(){ fragTexCoord=vertexTexCoord; fragColor=vertexColor; fragPos=vertexPosition.xy; gl_Position=mvp*vec4(vertexPosition,1.0); }\n";

const char* kVs100 =
    "#version 100\n"
    "attribute vec3 vertexPosition; attribute vec2 vertexTexCoord; attribute vec4 vertexColor;\n"
    "varying vec2 fragTexCoord; varying vec4 fragColor; varying vec2 fragPos;\n"
    "uniform mat4 mvp;\n"
    "void main(){ fragTexCoord=vertexTexCoord; fragColor=vertexColor; fragPos=vertexPosition.xy; gl_Position=mvp*vec4(vertexPosition,1.0); }\n";

const char* kFsHead330 =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor; in vec2 fragPos; out vec4 finalColor;\n"
    "#define TEX texture\n"
    "#define OUT finalColor\n";

const char* kFsHead100 =
    "#version 100\n"
    "#extension GL_OES_standard_derivatives : enable\n"
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
    "precision highp float;\n"
    "#else\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 fragTexCoord; varying vec4 fragColor; varying vec2 fragPos;\n"
    "#define TEX texture2D\n"
    "#define OUT gl_FragColor\n";

// AAA Automotive Clearcoat PBR-inspired paint shader (GLES2 + GL330 compatible):
// Combines artwork surface tone with studio horizon reflection bands, dual-lobe clearcoat specular,
// two-scale metallic flake, iridescent pearl shift, velvety satin-matte response & lower-sill ground AO.
const char* kPaintColour =
    "uniform vec4 uColor; uniform vec4 uPearl; uniform vec4 uNeon;\n"
    "uniform float uFinish; uniform float uSweep;\n"
    "float hash(vec2 p){ return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453); }\n"
    "vec3 paintAt(vec2 uv, float tone, float ambient){\n"
    "  float v=uv.y;\n"
    "  float t=tone*1.8214;\n"
    "  float matte=step(2.5,uFinish);\n"
    "  float gloss=1.0-matte;\n"
    "  vec3 c=uColor.rgb;\n"
    "  // Iridescent Pearl two-tone shift along shoulders and curved highlights\n"
    "  if(uFinish>1.5 && uFinish<2.5){\n"
    "    float shift=clamp((t-0.72)*1.05 + (0.45-v)*0.55, 0.0, 0.72);\n"
    "    c=mix(c,uPearl.rgb,shift);\n"
    "  }\n"
    "  float luma=dot(c,vec3(0.30,0.59,0.11));\n"
    "  // How far from black the paint is: what is black stays black, and shines only where the light hits it\n"
    "  float body=smoothstep(0.08,0.27,max(c.r,max(c.g,c.b)));\n"
    "  // Base shading with deep glossy contrast (or smooth velvety satin-matte curve)\n"
    "  float shade=mix(pow(max(0.0001,min(t,1.32)),1.12), 0.24+0.74*min(t,1.18), matte);\n"
    "  c*=shade;\n"
    "  // Studio environment reflection curve: bright overhead softbox -> crisp dark beltline horizon -> subtle ground bounce\n"
    "  float sb=(v-0.31)*6.4; float skyBand=exp(-sb*sb)*smoothstep(0.45,1.15,t);\n"
    "  float hd=(v-0.55)*10.5; float horizonDip=exp(-hd*hd)*gloss;\n"
    "  float groundBounce=smoothstep(0.62,0.88,v)*smoothstep(0.25,0.95,t);\n"
    "  c*=1.0-horizonDip*0.16*(0.35+0.65*luma);\n"
    "  c+=vec3(0.09,0.10,0.13)*skyBand*gloss*(1.05-0.45*luma)*mix(0.40,1.0,body);\n"
    "  c+=vec3(0.055,0.062,0.075)*groundBounce*gloss*mix(0.35,1.0,body);\n"
    "  // Dark-paint rim lift so black/dark cars still reveal crisp bodywork contours\n"
    "  c+=vec3(0.075,0.085,0.105)*min(t,1.35)*(1.0-luma)*mix(0.12,1.0,body);\n"
    "  // Dual-lobe automotive clearcoat specular: broad metallic sheen + controlled lacquer highlight\n"
    "  c+=mix(c,vec3(1.0),0.32)*smoothstep(0.88,1.42,t)*mix(0.16,0.08,matte)*mix(mix(0.55,0.25,matte),1.0,body);\n"
    "  c+=vec3(0.96,0.98,1.0)*smoothstep(1.26,1.68,t)*mix(0.42,0.07,matte)*mix(mix(0.85,0.40,matte),1.0,body);\n"
    "  // Two-scale metallic micro-flake catching specular highlights\n"
    "  if(uFinish>0.5 && uFinish<2.5){\n"
    "    float n1=hash(floor(uv*vec2(1280.0,420.0)));\n"
    "    float n2=hash(floor(uv*vec2(640.0,210.0))+vec2(17.3,9.1));\n"
    "    float flake=(n1-0.5)*0.075 + smoothstep(0.88,1.0,n1*n2)*0.22*smoothstep(0.65,1.25,t);\n"
    "    c+=mix(c,vec3(1.0),0.35)*flake*mix(0.45,1.0,body);\n"
    "  }\n"
    "  // Synchronized dual studio softbox light sweep across clearcoat\n"
    "  if(uFinish<2.5){\n"
    "    float d1=(uv.x-uSweep+0.34*(v-0.5))*5.6;\n"
    "    float d2=(uv.x-(uSweep-0.14)+0.34*(v-0.5))*9.5;\n"
    "    float sw=(exp(-d1*d1)*0.40 + exp(-d2*d2)*0.20)*smoothstep(0.78,0.22,v)*step(-0.5,uSweep)*min(t,1.1);\n"
    "    c+=vec3(0.98,0.98,1.0)*sw;\n"
    "  }\n"
    "  // Subtle lower rocker ground contact occlusion\n"
    "  float bottomAO=mix(0.72,1.0,smoothstep(0.97,0.82,v));\n"
    "  c*=ambient*bottomAO;\n"
    "  return c+uNeon.rgb*uNeon.a*smoothstep(0.56,0.92,v)*0.52*min(t,1.0);\n"
    "}\n";

const char* kPaintFs =
    "uniform sampler2D texture0; uniform sampler2D maskTex;\n"
    "uniform float uHideWing; uniform float uAmbient;\n"
    "void main(){\n"
    "  vec4 p=TEX(texture0,fragTexCoord); vec4 m=TEX(maskTex,fragTexCoord);\n"
    "  float a=p.a*(1.0-m.r)*(1.0-uHideWing*smoothstep(0.0,0.30,m.g));\n"
    "  if(a<0.004) discard;\n"
    "  OUT=vec4(paintAt(fragTexCoord,p.r,uAmbient),a*fragColor.a);\n"
    "}\n";

// Vinyls: shapes of the catalogue, clipped to painted panels and following their shading.
const char* kVinylFs =
    "uniform sampler2D texture0; uniform sampler2D maskTex; uniform sampler2D paintTex;\n"
    "uniform vec2 uPivot; uniform vec2 uOrigin; uniform vec2 uSize; uniform vec2 uRot; uniform float uMirrorY; uniform float uHideWing; uniform float uAmbient;\n"
    "#ifndef RUB_OUT\n"
    "uniform sampler2D cutTex; uniform sampler2D handTex;\n"
    "float cutCover(vec4 cell, vec2 e){\n"
    "  vec2 in01=step(0.0,e)*step(e,vec2(1.0)); vec2 at=cell.xy+clamp(e,0.0,1.0)*cell.zw;\n"
    "  float hand=vinylCover(handTex,at); float cut=vinylCover(cutTex,at);\n"
    "  return (cell.w<0.0?hand:cut)*in01.x*in01.y;\n"
    "}\n"
    "uniform float uCuts; uniform vec4 uCutAt[MAX_CUTS]; uniform vec4 uCutSize[MAX_CUTS]; uniform vec4 uCutCell[MAX_CUTS]; uniform vec4 uCutX[MAX_CUTS]; uniform vec4 uCutY[MAX_CUTS];\n"  // the layers that rub out the group of this one
    // Undoes the corners out of place: where in the square shape is this point of the bent one. It goes on without a jump past the
    // edges, under 0 or over 1: a jump would spoil the smoothing of the pixels beside it and draw a dotted line there.
    "float crossed(vec2 a, vec2 b){ return a.x*b.y-a.y*b.x; }\n"
    // A shape that crosses itself can have two answers, and `real` is 0 where it has none.
    "vec4 straight(vec2 p, vec4 x, vec4 y, out float real){\n"
    "  vec2 a=vec2(x.x,y.x); vec2 e=vec2(x.y,y.y)-a; vec2 f=vec2(x.w,y.w)-a; vec2 g=a-vec2(x.y,y.y)+vec2(x.z,y.z)-vec2(x.w,y.w); vec2 h=p-a;\n"
    "  float k2=crossed(g,f); float k1=crossed(e,f)+crossed(h,g); float k0=crossed(h,e);\n"
    "  vec2 v=vec2(0.0); real=1.0;\n"
    "  if(abs(k2)<0.0005) v=vec2(-k0/(abs(k1)<0.00001?0.00001:k1));\n"
    "  else { float w=k1*k1-4.0*k0*k2; real=step(0.0,w); w=sqrt(max(w,0.0)); v=vec2(-k1-w,-k1+w)*0.5/k2; }\n"
    "  vec2 s=e+g*v.x; vec2 t=e+g*v.y;\n"
    "  vec2 across=vec2(dot(h-f*v.x,s)/max(dot(s,s),0.0000001),dot(h-f*v.y,t)/max(dot(t,t),0.0000001));\n"
    // Where a line of the shape closes to a point the answer is noise, that does not lead back to where it came from
    "  if(length(h-f*v.x-s*across.x)>0.004) across.x=-9.0; if(length(h-f*v.y-t*across.y)>0.004) across.y=-9.0;\n"
    "  return vec4(across.x,v.x,across.y,v.y);\n"
    "}\n"
    "#endif\n"
    "void main(){\n"
    "  vec2 q=fragPos; if(uMirrorY>0.0) q.y=2.0*uMirrorY-q.y;\n"
    "  vec2 d=q-uPivot; d=vec2(d.x*uRot.x+d.y*uRot.y, -d.x*uRot.y+d.y*uRot.x);\n"
    "  vec2 uv=(d+uOrigin)/uSize;\n"
    "  if(uv.x<0.0||uv.x>1.0||uv.y<0.0||uv.y>1.0) discard;\n"
    "  vec4 m=TEX(maskTex,uv); vec4 p=TEX(paintTex,uv);\n"
    "  vec4 c=vec4(fragColor.rgb,fragColor.a*vinylCover(texture0,fragTexCoord));\n"
    "  float a=c.a*p.a*(1.0-m.r)*(1.0-uHideWing*smoothstep(0.0,0.30,m.g));\n"
    "#ifdef RUB_OUT\n"
    "  OUT=vec4(paintAt(uv,p.r,uAmbient),a);\n"
    "#else\n"
    "  for(int i=0;i<MAX_CUTS;i++) if(float(i)<uCuts){\n"
    "    vec2 e=q-uCutAt[i].xy; e=vec2(e.x*uCutAt[i].z+e.y*uCutAt[i].w, -e.x*uCutAt[i].w+e.y*uCutAt[i].z)*uCutSize[i].xy;\n"
    "    float bent=uCutSize[i].w; float cover=0.0;\n"  // how much larger the cell is than its shape, negative when mirrored; 0 = no corner moved
    "    if(abs(bent)>0.5){ float real; vec4 two=straight(e,uCutX[i],uCutY[i],real)-0.5;\n"
    "      for(int j=0;j<2;j++){ e=j==0?two.xy:two.zw; float seen=real;\n"
    // Right after the point of a triangle the whole shape would fit in a pixel, and it would leave a spike
    "#if !defined(GL_ES) || defined(GL_OES_standard_derivatives)\n"
    "      vec2 thin=fwidth(e); if(max(abs(e.x),abs(e.y))>0.5&&thin.x+thin.y>0.2) seen=0.0;\n"
    "#endif\n"
    "      e=e*vec2(sign(bent),1.0)/abs(bent)+0.5; cover=max(cover,cutCover(uCutCell[i],e)*seen); }\n"
    "    } else cover=cutCover(uCutCell[i],e+0.5);\n"
    "    a*=1.0-cover*uCutSize[i].z;\n"
    "  }\n"
    "  float shade=min(p.r*1.8214,1.20);\n"
    "  OUT=vec4(c.rgb*shade*uAmbient,a);\n"
    "#endif\n"
    "}\n";

// Soot of a Diesel: only on the tail, following its outline from the bumper to the edge of the roof
const char* kSootFs =
    "uniform sampler2D texture0; uniform sampler2D maskTex; uniform sampler2D trimTex;\n"
    "uniform float uFilm; uniform float uTail; uniform float uSpan; uniform float uHideWing;\n"
    "float body(vec2 uv){ return max(TEX(texture0,uv).a,TEX(trimTex,uv).a)*(1.0-uHideWing*smoothstep(0.0,0.30,TEX(maskTex,uv).g)); }\n"
    "float speck(vec2 p){ vec2 i=floor(p); vec2 f=fract(p); f=f*f*(3.0-2.0*f);\n"
    "  vec4 h=fract(sin(vec4(dot(i,vec2(12.99,78.23)),dot(i+vec2(1.0,0.0),vec2(12.99,78.23)),dot(i+vec2(0.0,1.0),vec2(12.99,78.23)),dot(i+vec2(1.0,1.0),vec2(12.99,78.23))))*437.58);\n"
    "  return mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y); }\n"
    "void main(){\n"
    "  vec2 uv=fragTexCoord;\n"
    "  float x=(uv.x-uTail)*uSpan;\n"
    "  float a=body(uv);\n"
    "  if(a<0.004||x>0.24) discard;\n"
    "  float n=0.6*speck(vec2(uv.x*22.0,uv.y*22.0))+0.4*speck(vec2(uv.x*60.0,uv.y*54.0));\n"
    "  float reach=(0.035+0.050*uFilm)*(0.70+0.60*n)/uSpan;\n"
    "  // How far the open air behind the car is from here\n"
    "  float k=0.0;\n"
    "  for(int i=1;i<=10;i++){ float d=float(i)*0.1; float open=1.0-smoothstep(0.15,0.45,body(vec2(uv.x-reach*d,uv.y))); k=max(k,open*(1.0-d*d)); }\n"
    "  k*=1.0-smoothstep(0.18,0.24,x);\n"
    "  OUT=vec4(0.060,0.055,0.050,a*min(1.0,k*1.35)*min(1.0,uFilm*1.5)*(0.62+0.24*n));\n"
    "}\n";

// Trim, chrome, grilles, lamps & emblems: crisp dark contrast on grilles/rubber + metallic specular pop on chrome
const char* kTrimFs =
    "uniform sampler2D texture0; uniform sampler2D maskTex;\n"
    "uniform float uHideWing; uniform float uAmbient; uniform float uSweep;\n"
    "void main(){\n"
    "  vec4 t=TEX(texture0,fragTexCoord); vec4 m=TEX(maskTex,fragTexCoord);\n"
    "  float l=dot(t.rgb,vec3(0.30,0.59,0.11));\n"
    "  // Keep dark rubber seals, B-pillars and black roofs opaque so bright body paint never bleeds through\n"
    "  float darkMask=(1.0-smoothstep(0.18,0.34,l))*step(0.38,t.a);\n"
    "  float ta=mix(t.a, smoothstep(0.34,0.68,t.a), darkMask);\n"
    "  float a=ta*(1.0-uHideWing*smoothstep(0.0,0.30,m.g));\n"
    "  if(a<0.004) discard;\n"
    "  float chrome=smoothstep(0.58,0.92,l);\n"
    "  vec3 col=mix(t.rgb*0.92, t.rgb*1.12+vec3(0.06,0.07,0.08), chrome);\n"
    "  float d=(fragTexCoord.x-uSweep+0.34*(fragTexCoord.y-0.5))*6.0;\n"
    "  col+=vec3(0.95,0.98,1.0)*exp(-d*d)*0.30*chrome*step(-0.5,uSweep);\n"
    "  OUT=vec4(col*mix(uAmbient,1.0,0.25),a*fragColor.a);\n"
    "}\n";

// Photorealistic smoked/frosted automotive glass: sleek dark privacy tint, soft feathered sheen & deep ceramic frit seal
const char* kGlassFs =
    "uniform sampler2D texture0;\n"
    "uniform float uMode; uniform float uTint; uniform float uAmbient; uniform float uAspect; uniform vec2 uSpan; uniform float uSweep;\n"
    "void main(){\n"
    "  float g=TEX(texture0,fragTexCoord).r;\n"
    "  if(g<0.02) discard;\n"
    "  if(uMode<0.5){ OUT=vec4(vec3(0.022,0.026,0.032)*uAmbient,g*fragColor.a); return; }\n"
    "  float k=clamp((fragTexCoord.y-uSpan.x)/max(0.01,uSpan.y-uSpan.x),0.0,1.0);\n"
    "  float d=fragTexCoord.x*uAspect+fragTexCoord.y*0.95;\n"
    "  // Subtle satin frosted studio reflection (fades cleanly at roof/windshield edges)\n"
    "  float edgeFade=smoothstep(0.0,0.20,k)*smoothstep(0.38,0.88,g);\n"
    "  float s=fract(d*0.48+0.15);\n"
    "  float s1=(s-0.36)*6.5; float soft1=exp(-s1*s1)*0.11*edgeFade;\n"
    "  float swd=(fragTexCoord.x-uSweep+0.34*(fragTexCoord.y-0.5))*5.8;\n"
    "  float sweepGlint=exp(-swd*swd)*0.18*step(-0.5,uSweep)*(1.0-0.45*k)*edgeFade;\n"
    "  vec3 base=mix(vec3(0.048,0.062,0.076),vec3(0.012,0.014,0.018),uTint);\n"
    "  vec3 sky=vec3(0.20,0.25,0.32)*pow(max(0.0001,1.0-k),1.65)*(0.50-0.28*uTint)*edgeFade;\n"
    "  vec3 c=base+sky*0.65+vec3(0.68,0.74,0.82)*soft1*(1.0-0.45*uTint)+vec3(0.92,0.95,1.0)*sweepGlint;\n"
    "  // Deep smoked/frosted privacy opacity so cabin stays sleek and uniform\n"
    "  float a=clamp(mix(0.68,0.97,uTint)+(1.0-k)*0.10*edgeFade+soft1*0.18+sweepGlint*0.16,0.0,1.0);\n"
    "  // Ceramic frit black rubber gasket around glass perimeter\n"
    "  float seal=1.0-smoothstep(0.62,0.98,g);\n"
    "  c=mix(c,vec3(0.014),seal); a=mix(a,0.98,seal);\n"
    "  OUT=vec4(c*uAmbient,a*g*fragColor.a);\n"
    "}\n";

// Negative (erase) and positive (reveal) vinyl-shape masking + optional material repaint for modular PNG aero/spoilers/exhausts
const char* kAeroMaskFs =
    "uniform sampler2D texture0; uniform sampler2D vinylTex;\n"
    "uniform float uMirrorY; uniform float uMasks; uniform float uStartVis;\n"
    "uniform float uPaintMode; uniform vec4 uPaintCol;\n"
    "uniform vec4 uMaskAt[MAX_AMASKS]; uniform vec4 uMaskSize[MAX_AMASKS]; uniform vec4 uMaskCell[MAX_AMASKS];\n"
    "void main(){\n"
    "  vec4 t=TEX(texture0,fragTexCoord);\n"
    "  if(t.a<0.004) discard;\n"
    "  vec2 q=fragPos; if(uMirrorY>0.0) q.y=2.0*uMirrorY-q.y;\n"
    "  float vis=uStartVis;\n"
    "  for(int i=0;i<MAX_AMASKS;i++) if(float(i)<uMasks){\n"
    "    vec2 e=q-uMaskAt[i].xy;\n"
    "    e=vec2(e.x*uMaskAt[i].z+e.y*uMaskAt[i].w,-e.x*uMaskAt[i].w+e.y*uMaskAt[i].z)*uMaskSize[i].xy+0.5;\n"
    "    vec2 in01=step(0.0,e)*step(e,vec2(1.0));\n"
    "    float cov=vinylCover(vinylTex,uMaskCell[i].xy+clamp(e,0.0,1.0)*uMaskCell[i].zw)*in01.x*in01.y;\n"
    "    if(uMaskSize[i].z>0.5) vis=max(vis,cov);\n"
    "    else vis*=1.0-cov;\n"
    "  }\n"
    "  float a=t.a*fragColor.a*clamp(vis,0.0,1.0);\n"
    "  if(a<0.004) discard;\n"
    "  vec3 rgb=t.rgb*fragColor.rgb;\n"
    "  if(uPaintMode>0.5){\n"
    "    float l=dot(t.rgb,vec3(0.30,0.59,0.11));\n"
    "    float ink=smoothstep(0.04,0.13,l);\n"
    "    float shade=clamp(pow(max(l,0.001),0.68)*1.55,0.22,1.25);\n"
    "    float spec=smoothstep(0.62,0.96,l)*0.22;\n"
    "    vec3 rep=uPaintCol.rgb*shade+vec3(spec);\n"
    "    rgb=mix(t.rgb,rep,ink)*fragColor.rgb;\n"
    "  }\n"
    "  OUT=vec4(rgb,a);\n"
    "}\n";

Color Shade(Color c, float f) {
    return Color{static_cast<unsigned char>(std::clamp(c.r * f, 0.0f, 255.0f)),
                 static_cast<unsigned char>(std::clamp(c.g * f, 0.0f, 255.0f)),
                 static_cast<unsigned char>(std::clamp(c.b * f, 0.0f, 255.0f)), c.a};
}

Color WithAlpha(Color c, float a) {
    c.a = static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f);
    return c;
}

void SetF(const Shader& sh, const char* name, float v) {
    SetShaderValue(sh, GetShaderLocation(sh, name), &v, SHADER_UNIFORM_FLOAT);
}

void SetV2(const Shader& sh, const char* name, Vector2 v) {
    SetShaderValue(sh, GetShaderLocation(sh, name), &v, SHADER_UNIFORM_VEC2);
}

void SetCol(const Shader& sh, const char* name, Color c, float a) {
    Vector4 v{c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, a};
    SetShaderValue(sh, GetShaderLocation(sh, name), &v, SHADER_UNIFORM_VEC4);
}

void Tri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) std::swap(b, c);
    DrawTriangle(a, b, c, col);
}

void Quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) {
    Tri(a, b, c, col);
    Tri(a, c, d, col);
}

// Fills the area between two polylines with the same number of points.
void Ribbon(const std::vector<Vector2>& up, const std::vector<Vector2>& down, Color col) {
    for (size_t i = 0; i + 1 < up.size() && i + 1 < down.size(); ++i) Quad(up[i], up[i + 1], down[i + 1], down[i], col);
}

void RoundLine(Vector2 a, Vector2 b, float t, Color col) {
    DrawLineEx(a, b, t, col);
    DrawCircleV(a, t * 0.5f, col);
    DrawCircleV(b, t * 0.5f, col);
}

}  // namespace

void CarRenderer::EnsureShaders() {
    if (shaders_ready_) return;
    const int ver = rlGetVersion();
    const bool es2 = (ver == RL_OPENGL_ES_20 || ver == RL_OPENGL_ES_30);
    const char* vs = es2 ? kVs100 : kVs330;
    const std::string head = es2 ? kFsHead100 : kFsHead330;
    paint_sh_ = LoadShaderFromMemory(vs, (head + kPaintColour + kPaintFs).c_str());
    vinyl_sh_ = LoadShaderFromMemory(vs, (head + TextFormat("#define MAX_CUTS %d\n", VinylLayer::kMaxCuts) + kVinylEdgeGlsl + kVinylFs).c_str());
    rub_sh_ = LoadShaderFromMemory(vs, (head + "#define RUB_OUT\n" + kPaintColour + kVinylEdgeGlsl + kVinylFs).c_str());
    trim_sh_ = LoadShaderFromMemory(vs, (head + kTrimFs).c_str());
    glass_sh_ = LoadShaderFromMemory(vs, (head + kGlassFs).c_str());
    aero_mask_sh_ = LoadShaderFromMemory(vs, (head + TextFormat("#define MAX_AMASKS %d\n", AeroMaskLayer::kMaxMasks) + kVinylEdgeGlsl + kAeroMaskFs).c_str());
    soot_sh_ = LoadShaderFromMemory(vs, (head + kSootFs).c_str());
    shaders_ready_ = true;
}

const Texture2D* CarRenderer::showroom_ = nullptr;

CarRenderAnchors CarRenderer::DrawCarShowroom(const GameDatabase& db, const OwnedCar& owned, CarRenderPose pose) {
    const CarDef* def = db.FindCar(owned.car_id);
    pose.beam = false;
    if (def != nullptr && def->visual.anchors.Valid()) {
        CarRenderPose mirror = pose;
        mirror.reflection = true;
        DrawCar(db, owned, mirror);
        const int y = static_cast<int>(pose.ground_screen_y);
        const int h = static_cast<int>(def->visual.height_m * pose.px_per_meter);
        if (showroom_ != nullptr) {
            // The floor again over the mirrored car, thicker the further it is from the wheels
            const float sw = static_cast<float>(Video::kPointsW), k = static_cast<float>(showroom_->height) / static_cast<float>(GetScreenHeight());
            constexpr int kBands = 14;
            const float band = static_cast<float>(h) * 1.05f / kBands;
            for (int i = 0; i < kBands; ++i) {
                const float top = static_cast<float>(y) + band * static_cast<float>(i);
                const unsigned char a = static_cast<unsigned char>(255.0f * std::min(1.0f, 0.70f + 0.34f * static_cast<float>(i) / kBands));
                DrawTexturePro(*showroom_, Rectangle{0.0f, top * k, static_cast<float>(showroom_->width), band * k}, Rectangle{0.0f, top, sw, band}, Vector2{0.0f, 0.0f}, 0.0f, Color{255, 255, 255, a});
            }
        } else {
            DrawRectangleGradientV(static_cast<int>(Video::Left()), y, static_cast<int>(Video::Width()), h * 3 / 4, Color{33, 36, 48, 188}, Color{24, 26, 35, 255});
            DrawRectangle(static_cast<int>(Video::Left()), y + h * 3 / 4, static_cast<int>(Video::Width()), h, Color{24, 26, 35, 255});
        }
    }
    return DrawCar(db, owned, pose);
}

CarRenderAnchors CarRenderer::DrawCarHd(const CarDef& cdef, const OwnedCar& owned, const CarRenderPose& pose, Color caliper_col) {
    EnsureShaders();
    CarRenderAnchors out{};
    const CarVisualProfile& vis = cdef.visual;

    // ---- Artwork layers -------------------------------------------------------------------------------------------
    const std::string base_path = "assets/cars/" + cdef.ArtId();
    // A kit replaces the whole body; one this car does not have leaves the stock body
    const auto kit = vis.kits.find(owned.bodykit_preset);
    const Texture2D *paint_p = nullptr, *trim_p = nullptr, *mask_p = nullptr;
    const auto load = [&](const std::string& layer) {
        paint_p = TryGetOptionalSprite(layer + "_paint.png");
        trim_p = TryGetOptionalSprite(layer + "_trim.png");
        mask_p = TryGetOptionalSprite(layer + "_mask.png");
        return paint_p != nullptr && trim_p != nullptr && mask_p != nullptr;
    };
    const bool kit_art = kit != vis.kits.end() && load(base_path + "_kit" + std::to_string(kit->first));
    if (!kit_art && !load(base_path)) return out;
    const CarAnchors& an = kit_art ? kit->second : vis.anchors;
    const Texture2D paint_tex = *paint_p;
    const Texture2D trim_tex = *trim_p;
    const Texture2D mask_tex = *mask_p;

    // ---- Geometry -------------------------------------------------------------------------------------------------
    const float ppm = pose.px_per_meter;
    const float len = vis.length_m * ppm;
    const float hgt = vis.height_m * ppm;
    const float mx = 1.0f / vis.length_m;   // one metre along the car
    const float mv = 1.0f / vis.height_m;   // one metre of height
    const float tire_r = vis.wheel_radius_m * ppm;
    // A taller tyre lifts the whole car, a lower one drops it
    const float wheel_r = tire_r * cdef.chassis.TireRadius(owned.rim_size_inch, owned.tire_profile) / cdef.chassis.tire_radius_m;
    const float ride = ((owned.tuning.ride_height_offset_mm - std::min(owned.drop_mm, DropRoomMm(cdef, owned))) / 1000.0f) * ppm + (wheel_r - tire_r);
    const float x0 = pose.rear_bumper_screen_x;
    const float gy = pose.ground_screen_y;
    const Vector2 rear_w{x0 + vis.rear_axle_x * len, gy - tire_r};
    const float pitch = -pose.chassis_pitch_deg * kDeg;
    const float sn = std::sin(pitch);
    const float cs = std::cos(pitch);

    auto rotate = [&](Vector2 p) {
        float dx = p.x - rear_w.x;
        float dy = p.y - rear_w.y;
        return Vector2{rear_w.x + dx * cs - dy * sn, rear_w.y + dx * sn + dy * cs};
    };
    auto P = [&](float nx, float v) { return rotate(Vector2{x0 + nx * len, gy - ride - v * hgt}); };
    Vector2 front_w = rotate(Vector2{x0 + vis.front_axle_x * len, gy - tire_r});
    front_w.y = std::min(front_w.y, gy - tire_r);

    const Color body = Shade(owned.paint_color.ToRaylib(), pose.ambient);
    const Color dark = Shade(Color{24, 26, 31, 255}, pose.ambient);
    const Color dark_hi = Shade(Color{70, 76, 88, 255}, pose.ambient);
    const Color metal = Shade(Color{196, 203, 213, 255}, pose.ambient);
    const float fine = std::max(1.2f, ppm * 0.012f);

    out.body_origin = P(0.0f, 0.0f);
    out.body_size = Vector2{len, hgt};

    if (pose.reflection) {
        rlDrawRenderBatchActive();
        rlDisableBackfaceCulling();
        rlPushMatrix();
        rlTranslatef(0.0f, 2.0f * gy, 0.0f);
        rlScalef(1.0f, -1.0f, 1.0f);
    }

    // ---- 3-Tier Photorealistic Ground Ambient Occlusion & Underglow ------------------------------------------------
    const bool neon_on = owned.neon_enabled && owned.neon_color.a > 10;
    const Color neon = owned.neon_color.ToRaylib();
    if (!pose.reflection) {
        const Vector2 sc{x0 + len * 0.5f, gy - ppm * 0.01f};
        // Wide soft ambient penumbra + dense dark underbody AO core + sharp sill shadow
        DrawGlow(sc, len * 0.68f, ppm * 0.34f, Color{0, 0, 0, 175});
        DrawGlow(sc, len * 0.56f, ppm * 0.16f, Color{0, 0, 0, 238});
        DrawGlow(Vector2{sc.x, gy + ppm * 0.01f}, len * 0.48f, ppm * 0.075f, Color{0, 0, 0, 255});
        // Where the tyres touch the ground: soft, and under the light of the neon
        for (const Vector2& w : {rear_w, front_w}) {
            DrawGlow(Vector2{w.x, w.y + tire_r + ppm * 0.005f}, tire_r * 1.05f, ppm * 0.085f, Color{0, 0, 0, 255});
            DrawGlow(Vector2{w.x, w.y + tire_r}, tire_r * 0.62f, ppm * 0.040f, Color{0, 0, 0, 255});
        }
        if (neon_on) {
            const float nt = static_cast<float>(GetTime());
            float npulse = 1.0f;
            if (owned.neon_mode == 1) npulse = 0.50f + 0.50f * std::sin(nt * 3.0f);
            else if (owned.neon_mode == 2) npulse = 0.35f + 0.85f * std::clamp(pose.rpm_norm, 0.0f, 1.0f);
            else if (owned.neon_mode == 3) npulse = (std::fmod(nt * 9.0f, 1.0f) < 0.45f) ? 1.15f : 0.12f;
            BeginBlendMode(BLEND_ADDITIVE);
            DrawGlow(Vector2{sc.x, gy + ppm * 0.05f}, len * 0.68f, ppm * 0.52f, WithAlpha(neon, 0.52f * npulse));
            DrawGlow(Vector2{sc.x, gy + ppm * 0.02f}, len * 0.52f, ppm * 0.18f, WithAlpha(neon, 0.48f * npulse));
            EndBlendMode();
        }
        // Far-side wheels seen under the car
        for (const Vector2& w : {rear_w, front_w}) {
            DrawCircleV(Vector2{w.x + ppm * 0.07f, w.y - ppm * 0.02f}, tire_r * 0.95f, Color{8, 9, 12, 255});
        }
    }

    // ---- Parts mounted behind the bodywork: the body hides their base ------------------------------------------------
    const int sps = owned.spoiler_style;
    const bool hatch = vis.archetype == "hatchback_90s" || vis.archetype == "boxy_hatch" || vis.archetype == "wagon_sleeper";
    const bool hide_oem_wing = an.has_oem_wing && sps >= 1 && !kit_art;
    const float tail_x = hatch ? 0.075f : 0.025f;
    auto wing_profile = [&](float cx, float v, float chord_m, float thick_m, float tilt_m, Color col, Color hi) {
        const int n = 12;
        std::vector<Vector2> up;
        std::vector<Vector2> mid;
        std::vector<Vector2> dn;
        for (int i = 0; i <= n; ++i) {
            float t = static_cast<float>(i) / n;  // 0 = trailing edge (rear), 1 = leading edge
            float x = cx + (t - 0.5f) * chord_m * mx;
            float camber = v + tilt_m * mv * (1.0f - t) * (1.0f - t);
            float th = thick_m * mv * std::sqrt(std::max(0.0f, t)) * (1.0f - t * t * 0.55f) + 0.004f * mv;
            up.push_back(P(x, camber + th * 0.5f));
            mid.push_back(P(x, camber));
            dn.push_back(P(x, camber - th * 0.5f));
        }
        // Dual-tone 3D sculpted airfoil: bright upper camber + dark shadowed underside + crisp top clearcoat rim
        Ribbon(up, mid, Shade(col, 1.12f));
        Ribbon(mid, dn, Shade(col, 0.58f));
        for (int i = 0; i < n; ++i) DrawLineEx(up[i], up[i + 1], fine * 1.15f, hi);
        for (int i = 0; i < n; ++i) DrawLineEx(dn[i], dn[i + 1], fine * 0.8f, Color{8, 9, 12, 180});
    };

    if (sps >= 2 && !kit_art && !HasSpoilerArt()) {
        const Color paint_lo = Shade(body, 0.72f);
        const Color paint_hi = Shade(body, 1.25f);
        const float s_v = an.TopAt(tail_x + 0.045f);
        auto stands = [&](float height_m, float x_bot, float x_top, Color col, float w_m) {
            for (float off : {0.0f, 0.10f}) {
                Vector2 b = P(x_bot + off * mx, an.TopAt(x_bot + off * mx) - 0.05f * mv);
                Vector2 t = P(x_top + off * mx, s_v + height_m * mv);
                DrawLineEx(b, t, std::max(2.0f, w_m * ppm), off > 0.0f ? col : Shade(col, 0.7f));
            }
        };
        if (sps == 2) {
            std::vector<Vector2> up;
            std::vector<Vector2> dn;
            for (int i = 0; i <= 8; ++i) {
                float t = i / 8.0f;
                float x = tail_x - 0.05f * mx + t * 0.42f * mx;
                float surf = an.TopAt(std::max(x, 0.012f));
                up.push_back(P(x, surf + 0.10f * mv * (1.0f - t) * (1.0f - t)));
                dn.push_back(P(x, surf - 0.06f * mv));
            }
            Ribbon(up, dn, dark);
            for (int i = 0; i < 8; ++i) DrawLineEx(up[i], up[i + 1], fine, dark_hi);
        } else if (sps == 3) {
            stands(0.20f, tail_x + 0.05f, tail_x + 0.03f, paint_lo, 0.035f);
            wing_profile(tail_x + 0.02f, s_v + 0.21f * mv, 0.34f, 0.045f, 0.05f, body, paint_hi);
        } else if (sps == 4 || sps == 5 || sps == 9) {
            const float h = (sps == 9) ? 0.44f : ((sps == 5) ? 0.32f : 0.28f);
            const float chord = (sps == 9) ? 0.46f : 0.36f;
            const Color mount = (sps == 4) ? metal : dark;
            const float cx = tail_x + ((sps == 9) ? -0.01f : 0.005f);
            stands(h + ((sps == 5) ? 0.05f : -0.01f), tail_x + 0.055f, cx + 0.01f, mount, 0.022f);
            if (sps == 5) {
                Vector2 a = P(cx + 0.035f, s_v + (h + 0.05f) * mv);
                Vector2 b = P(cx, s_v + (h + 0.03f) * mv);
                DrawLineEx(a, b, std::max(2.0f, 0.022f * ppm), dark);
            }
            wing_profile(cx, s_v + h * mv, chord, 0.040f, 0.06f, dark, dark_hi);
            const float ep_h = (sps == 9) ? 0.24f : 0.15f;
            const float ex0 = cx - chord * 0.56f * mx;
            const float ex1 = cx + chord * 0.48f * mx;
            const float ev = s_v + h * mv;
            const Color plate = (sps == 9) ? body : Shade(dark, 1.25f);
            Quad(P(ex0, ev + ep_h * 0.62f * mv), P(ex1, ev + ep_h * 0.30f * mv), P(ex1, ev - ep_h * 0.38f * mv), P(ex0 + 0.03f * mx, ev - ep_h * 0.38f * mv), plate);
            DrawLineEx(P(ex0, ev + ep_h * 0.62f * mv), P(ex1, ev + ep_h * 0.30f * mv), fine, Shade(plate, 1.6f));
        } else if (sps == 6) {
            const float v = an.TopAt(tail_x + 0.02f);
            const float rear = -0.34f * mx;
            for (float off : {0.0f, 0.09f}) {
                DrawLineEx(P(0.02f, v - 0.26f * mv), P(rear + (0.05f + off) * mx, v + 0.01f * mv), std::max(1.8f, 0.018f * ppm), metal);
            }
            Quad(P(0.06f, v + 0.01f * mv), P(rear, v + 0.045f * mv), P(rear, v + 0.012f * mv), P(0.06f, v - 0.03f * mv), metal);
            Quad(P(rear, v + 0.10f * mv), P(rear + 0.02f * mx, v + 0.10f * mv), P(rear + 0.02f * mx, v), P(rear, v), Shade(metal, 0.7f));
        } else if (sps == 7) {
            std::vector<Vector2> up;
            std::vector<Vector2> dn;
            for (int i = 0; i <= 10; ++i) {
                float t = i / 10.0f;
                float x = -0.10f * mx + t * 0.62f * mx;
                float surf = an.TopAt(std::max(x, 0.012f));
                float lift = 0.13f * mv * (1.0f - t) * (1.0f - t);
                up.push_back(P(x, std::max(an.TopAt(0.03f), surf) + lift));
                dn.push_back(P(x, std::max(an.TopAt(0.03f) - 0.03f * mv, surf - 0.07f * mv) + lift * 0.55f));
            }
            Ribbon(up, dn, Shade(body, 0.85f));
            DrawLineEx(up[0], dn[0], std::max(2.5f, 0.03f * ppm), dark);
            for (int i = 0; i < 10; ++i) DrawLineEx(up[i], up[i + 1], fine, paint_hi);
        } else if (sps == 8) {
            const float cx = tail_x + 0.01f;
            stands(0.24f, tail_x + 0.045f, cx + 0.02f, dark, 0.03f);
            wing_profile(cx + 0.01f, s_v + 0.12f * mv, 0.30f, 0.045f, 0.05f, body, paint_hi);
            wing_profile(cx, s_v + 0.25f * mv, 0.34f, 0.045f, 0.06f, body, paint_hi);
            Quad(P(cx - 0.20f * mx, s_v + 0.36f * mv), P(cx + 0.14f * mx, s_v + 0.28f * mv), P(cx + 0.14f * mx, s_v + 0.06f * mv), P(cx - 0.16f * mx, s_v + 0.06f * mv), Shade(body, 0.88f));
        }
    }

    // Tail pipes come out from under the rear bumper
    const float pipe_v = an.rear_bottom + 0.012f * mv;
    const int exs = owned.exhaust_visual_style;
    out.exhaust_dir = Vector2{-1.0f, 0.0f};
    if (exs == 6) {
        for (float off : {0.0f, 0.06f}) RoundLine(P(0.05f, pipe_v), P(-0.42f * mx, pipe_v + (0.34f + off) * mv), 0.045f * ppm, off > 0.0f ? metal : Shade(metal, 0.7f));
        out.exhaust_screen_pos = P(-0.42f * mx, pipe_v + 0.38f * mv);
        out.exhaust_dir = Vector2{-1.0f, -0.45f};
    } else if (exs < 7) {
        const float dia = (exs == 1 || exs == 5) ? 0.105f : ((exs == 0) ? 0.055f : 0.070f);
        const float up_m = (exs == 1) ? 0.05f : 0.0f;
        const Color tip = (exs == 2) ? Shade(Color{96, 140, 226, 255}, pose.ambient) : metal;
        const int tips = (exs == 3) ? 2 : ((exs == 4) ? 2 : 1);
        for (int i = tips - 1; i >= 0 && exs != 0; --i) {
            Vector2 a = P(0.05f, pipe_v);
            Vector2 b = P((-0.03f + i * 0.035f) * mx, pipe_v + (up_m + i * 0.012f) * mv);
            DrawLineEx(a, b, dia * ppm, Shade(tip, i == 0 ? 0.88f : 0.62f));
            // Specular metallic ridge + burnt-titanium blue-violet heat tip on style 2
            DrawLineEx(Vector2{a.x, a.y - dia * ppm * 0.24f}, Vector2{b.x, b.y - dia * ppm * 0.24f}, dia * ppm * 0.20f, Shade(tip, 1.32f));
            if (exs == 2) {
                Vector2 m{a.x + (b.x - a.x) * 0.62f, a.y + (b.y - a.y) * 0.62f};
                DrawLineEx(m, b, dia * ppm * 0.92f, Shade(Color{136, 98, 240, 210}, pose.ambient));
            }
            DrawEllipse(static_cast<int>(b.x), static_cast<int>(b.y), dia * ppm * 0.20f, dia * ppm * 0.50f, Shade(metal, 1.15f));
            DrawEllipse(static_cast<int>(b.x), static_cast<int>(b.y), dia * ppm * 0.15f, dia * ppm * 0.42f, Color{10, 10, 13, 255});
        }
        out.exhaust_screen_pos = P(-0.04f * mx, pipe_v + up_m * mv);
    }

    if (owned.rear_bumper_style == 5 && !kit_art) {
        const float v = an.TopAt(0.02f) * 0.62f;
        DrawLineEx(P(0.03f, v), P(-0.12f * mx, v + 0.02f * mv), std::max(2.0f, 0.03f * ppm), metal);
        Vector2 a = P(-0.27f * mx, v + 0.13f * mv);
        Rectangle pack{a.x, a.y, 0.17f * ppm, 0.24f * ppm};
        DrawRectangleRounded(pack, 0.45f, 6, dark);
        DrawRectangleRounded(Rectangle{pack.x + pack.width * 0.12f, pack.y + pack.height * 0.40f, pack.width * 0.76f, pack.height * 0.16f}, 0.4f, 4, Color{205, 38, 38, 255});
    }

    // Helper: draws modular PNG components with optional masks, repaint, and front/behind-bodywork depth
    auto resolve_aero_paint = [&](int pmode) -> Color {
        switch (pmode) {
            case 1: return owned.paint_color.ToRaylib();
            case 2: return Color{38, 40, 46, 255};
            case 3: return Color{236, 240, 246, 255};
            case 4: return Color{224, 180, 74, 255};
            case 5: return Color{224, 38, 48, 255};
            case 6: return Color{212, 255, 0, 255};
            case 7: return Color{64, 212, 255, 255};
            default: return WHITE;
        }
    };
    auto draw_masked = [&](int target, int paint_mode, auto&& draw_fn) {
        std::array<Vector4, AeroMaskLayer::kMaxMasks> where{}, size{}, cell{};
        size_t n = 0;
        float start_vis = 1.0f;
        if (!owned.aero_masks.empty() && HasVinylAtlas()) {
            for (const AeroMaskLayer& m : owned.aero_masks) {
                if (m.target != target) continue;
                if (n == 0) start_vis = m.positive ? 0.0f : 1.0f;
                if (n >= where.size()) break;
                const VinylCell c = FindVinylCell(m.shape);
                const Vector2 at = P(m.pos_x, m.pos_y);
                const float turn = (m.rotation_deg - pose.chassis_pitch_deg) * DEG2RAD;
                where[n] = Vector4{at.x, at.y, std::cos(turn), std::sin(turn)};
                size[n] = Vector4{1.0f / std::max(1.0f, m.scale_x * len * c.grow),
                                  1.0f / std::max(1.0f, m.scale_y * hgt * c.grow),
                                  m.positive ? 1.0f : 0.0f, 0.0f};
                cell[n] = Vector4{c.uv.x, c.uv.y, c.uv.width, c.uv.height};
                ++n;
            }
        }
        if (n == 0 && paint_mode <= 0) {
            draw_fn();
            return;
        }
        const int count = static_cast<int>(n);
        SetF(aero_mask_sh_, "uMirrorY", pose.reflection ? gy : 0.0f);
        SetF(aero_mask_sh_, "uMasks", static_cast<float>(count));
        SetF(aero_mask_sh_, "uStartVis", count > 0 ? start_vis : 1.0f);
        SetF(aero_mask_sh_, "uPaintMode", paint_mode > 0 ? 1.0f : 0.0f);
        SetCol(aero_mask_sh_, "uPaintCol", resolve_aero_paint(paint_mode), 1.0f);
        if (count > 0) {
            SetShaderValueV(aero_mask_sh_, GetShaderLocation(aero_mask_sh_, "uMaskAt"), where.data(), SHADER_UNIFORM_VEC4, count);
            SetShaderValueV(aero_mask_sh_, GetShaderLocation(aero_mask_sh_, "uMaskSize"), size.data(), SHADER_UNIFORM_VEC4, count);
            SetShaderValueV(aero_mask_sh_, GetShaderLocation(aero_mask_sh_, "uMaskCell"), cell.data(), SHADER_UNIFORM_VEC4, count);
        }
        BeginShaderMode(aero_mask_sh_);
        if (HasVinylAtlas()) SetShaderValueTexture(aero_mask_sh_, GetShaderLocation(aero_mask_sh_, "vinylTex"), GetVinylAtlasTexture());
        draw_fn();
        EndShaderMode();
    };
    auto draw_modular = [&](bool behind_pass) {
        auto want_target = [&](int bit) -> bool {
            const bool is_behind = (owned.aero_behind_mask & (1 << bit)) != 0;
            return is_behind == behind_pass;
        };
        const unsigned char amb = static_cast<unsigned char>(std::clamp(pose.ambient, 0.25f, 1.0f) * 255.0f);
        const Color atint{amb, amb, amb, 255};
        if (sps >= 2 && HasSpoilerArt() && want_target(3)) {
            const std::string sgroup = SpoilerGroupFor(vis.archetype);
            constexpr float kSpoilerCellM = 0.80f;      // width of a cell of the sheet: SPAN_M in tools/build_spoilers.py
            const float home_x = sgroup == "hatch" ? an.RoofEnd() + 0.012f : 0.060f;
            const float sx = std::clamp(home_x + owned.spoiler_dx * mx, -0.50f, 1.30f);
            const float on_body = std::clamp(sx, home_x, 0.95f);
            const float sy = an.TopAt(on_body) + owned.spoiler_dy * mv;
            const Vector2 anchor_pt = P(sx, sy);
            const float width_px = kSpoilerCellM * std::clamp(owned.spoiler_scale, 0.35f, 2.40f) * ppm;
            // Along the slope of the bodywork under it; what stands on supports only follows it a little
            const float ahead = std::min(on_body + 0.030f, 0.95f);
            const float slope = std::atan2((an.TopAt(ahead) - an.TopAt(on_body)) * hgt, std::max(1.0f, (ahead - on_body) * len)) / kDeg;
            const float follow = std::clamp(slope, -14.0f, 22.0f) * (SpoilerIsFlush(sgroup, sps) ? 1.0f : 0.30f);
            const float rot_deg = owned.spoiler_rot - follow - pose.chassis_pitch_deg;
            const int coat = owned.spoiler_paint == 0 && SpoilerIsPainted(sgroup, sps) ? 1 : owned.spoiler_paint;
            draw_masked(3, coat, [&]() {
                DrawSpoilerArt(sgroup, sps, anchor_pt, width_px, rot_deg, atint, false);
            });
        }
        if (owned.front_bumper_style >= 10 && HasAeroArt("front") && want_target(0)) {
            const float fx = 0.945f + owned.front_dx * mx;
            const float fy = an.front_bottom + 0.04f * mv + owned.front_dy * mv;
            const float fw = 0.78f * std::clamp(owned.front_scale, 0.35f, 2.40f) * ppm;
            draw_masked(0, owned.front_paint, [&]() {
                DrawAeroArt("front", owned.front_bumper_style, P(fx, fy), fw, -pose.chassis_pitch_deg, atint, false);
            });
        }
        if (owned.rear_bumper_style >= 10 && HasAeroArt("rear") && want_target(1)) {
            const float rx = 0.045f + owned.rear_dx * mx;
            const float ry = an.rear_bottom + 0.04f * mv + owned.rear_dy * mv;
            const float rw = 0.78f * std::clamp(owned.rear_scale, 0.35f, 2.40f) * ppm;
            draw_masked(1, owned.rear_paint, [&]() {
                DrawAeroArt("rear", owned.rear_bumper_style, P(rx, ry), rw, -pose.chassis_pitch_deg, atint, false);
            });
        }
        if (owned.side_skirt_style >= 10 && HasAeroArt("skirt") && want_target(2)) {
            const float sx = (vis.rear_axle_x + vis.front_axle_x) * 0.5f + owned.skirt_dx * mx;
            const float sy = an.sill + 0.01f * mv + owned.skirt_dy * mv;
            const float sw_m = std::max(1.25f, (vis.front_axle_x - vis.rear_axle_x) * vis.length_m - vis.wheel_radius_m * 2.15f);
            const float sw_px = sw_m * std::clamp(owned.skirt_scale, 0.35f, 2.40f) * ppm;
            draw_masked(2, owned.skirt_paint, [&]() {
                DrawAeroArt("skirt", owned.side_skirt_style, P(sx, sy), sw_px, -pose.chassis_pitch_deg, atint, false);
            });
        }
        if (owned.exhaust_visual_style >= 10 && HasAeroArt("exhaust") && want_target(4)) {
            const int st_ex = owned.exhaust_visual_style;
            const ExhaustPlace place = ExhaustPlace::Of(vis, an, st_ex);
            const float ex = place.x + owned.exhaust_dx * mx;
            const float ey = place.y + owned.exhaust_dy * mv;
            const float ew = place.width_m * std::clamp(owned.exhaust_scale, 0.35f, 2.40f) * ppm;
            const Vector2 epos = P(ex, ey);
            const float rot_deg = owned.exhaust_rot - pose.chassis_pitch_deg;
            draw_masked(4, owned.exhaust_paint, [&]() {
                DrawAeroArt("exhaust", st_ex, epos, ew, rot_deg, atint, false);
            });
            const float er = (owned.exhaust_rot + place.aim_deg) * kDeg;
            const float rr = rot_deg * kDeg;
            out.exhaust_screen_pos = Vector2{epos.x + ew * (place.tip_x * std::cos(rr) - place.tip_y * std::sin(rr)),
                                             epos.y + ew * (place.tip_x * std::sin(rr) + place.tip_y * std::cos(rr))};
            out.exhaust_dir = Vector2{-std::cos(er), -std::sin(er)};
        }
    };
    if (owned.aero_behind_mask != 0) draw_modular(true);

    // ---- Wheel wells and wheels: the arch covers the top of the tyre, so lowering the car really tucks it --------------
    const bool slicks = owned.tires_id == "tires_s3" || owned.tires_id == "tires_s4" || owned.tires_id == "tires_s5";
    const float rim_ratio = RimRatio(cdef.chassis, owned);
    const int rim_style = owned.rims_style == 0 ? ArtRimForCar(cdef.number) : owned.rims_style;
    const bool factory_finish = rim_style >= kFirstArtRim && !owned.rim_painted;
    const unsigned char light = static_cast<unsigned char>(std::clamp(pose.ambient, 0.0f, 1.0f) * 255.0f);
    const Color rim_paint = factory_finish ? Color{light, light, light, 0} : Shade(owned.rim_color.ToRaylib(), pose.ambient);
    const Color blur_col = factory_finish ? Shade(RimArtAverage(rim_style), pose.ambient) : rim_paint;
    const float arch_r = tire_r * an.arch;
    for (Vector2 w : {rear_w, front_w}) {
        const Vector2 arch{w.x, w.y - ride};
        DrawCircleSector(arch, arch_r, 180.0f, 360.0f, 28, Color{8, 9, 12, 255});
        DrawRectangleV(Vector2{arch.x - arch_r, arch.y - 1.0f}, Vector2{arch_r * 2.0f, std::max(0.0f, tire_r - an.sill * hgt) + 1.0f}, Color{8, 9, 12, 255});
        const Vector2 c{w.x, w.y + (tire_r - wheel_r)};
        DrawWheelShowcase(c, wheel_r, rim_ratio, rim_style, rim_paint, caliper_col, pose.wheel_rotation_rad, slicks, owned.tire_style);
        const float rim_r = wheel_r * rim_ratio;
        const float blur = std::clamp((std::abs(pose.wheel_speed_rad) - 18.0f) / 45.0f, 0.0f, 1.0f);
        if (blur > 0.01f) {
            DrawRing(c, rim_r * 0.26f, rim_r * 0.87f, 0.0f, 360.0f, 40, WithAlpha(Shade(blur_col, 0.62f), blur * 0.80f));
            DrawRing(c, rim_r * 0.42f, rim_r * 0.52f, 0.0f, 360.0f, 40, WithAlpha(Shade(blur_col, 0.95f), blur * 0.35f));
            DrawRing(c, rim_r * 0.68f, rim_r * 0.80f, 0.0f, 360.0f, 40, WithAlpha(Shade(blur_col, 0.90f), blur * 0.30f));
        }
        if (pose.brake_glow > 0.02f) DrawHotDisc(c, rim_r * 0.77f, pose.brake_glow * (w.x == front_w.x ? 1.0f : 0.6f));
        // Subtle upper fender-arch lip shadow (keeps rims bright and flush)
        DrawGlow(Vector2{c.x, c.y - wheel_r * 0.88f}, wheel_r * 0.96f, wheel_r * 0.24f, Color{0, 0, 0, 92});
    }
    out.rear_wheel = rear_w;
    out.front_wheel = front_w;

    // ---- Bodywork layers ------------------------------------------------------------------------------------------
    const float spr_w = kit_art ? 1.26f * len : len;
    const float spr_h = kit_art ? 1.22f * hgt : hgt;
    const Vector2 origin{(kit_art ? vis.rear_axle_x + 0.18f : vis.rear_axle_x) * len, spr_h + ride - tire_r};
    const Rectangle dst{rear_w.x, rear_w.y, spr_w, spr_h};
    auto layer_quad = [&](const Texture2D& t) {
        DrawTexturePro(t, Rectangle{0.0f, 0.0f, static_cast<float>(t.width), static_cast<float>(t.height)}, dst, origin, -pose.chassis_pitch_deg, WHITE);
    };
    const float tint = std::clamp(owned.window_tint, 0.0f, 1.0f);
    const float hide = hide_oem_wing ? 1.0f : 0.0f;
    const float sweep_u = pose.light_sweep < 0.0f ? -9.0f : pose.light_sweep * 1.8f - 0.4f;
    auto glass_pass = [&](float mode) {
        const float vh = kit_art ? 1.22f : 1.0f;
        SetF(glass_sh_, "uMode", mode);
        SetF(glass_sh_, "uTint", tint);
        SetF(glass_sh_, "uAmbient", std::max(0.55f, pose.ambient));
        SetF(glass_sh_, "uAspect", spr_w / spr_h);
        SetV2(glass_sh_, "uSpan", Vector2{1.0f - an.glass[3] / vh, 1.0f - an.glass[2] / vh});
        SetF(glass_sh_, "uSweep", sweep_u);
        BeginShaderMode(glass_sh_);
        layer_quad(mask_tex);
        EndShaderMode();
    };

    glass_pass(0.0f);
    // Procedural cabin seat & roll cage removed for clean, uniform dark smoked glass across all player & AI cars

    auto set_paint = [&](const Shader& sh) {
        SetCol(sh, "uColor", owned.paint_color.ToRaylib(), 1.0f);
        SetCol(sh, "uPearl", owned.pearl_color.ToRaylib(), 1.0f);
        SetCol(sh, "uNeon", neon, neon_on ? 1.0f : 0.0f);
        SetF(sh, "uFinish", static_cast<float>(static_cast<int>(owned.paint_finish)));
        SetF(sh, "uSweep", pose.light_sweep < 0.0f ? -9.0f : pose.light_sweep * 1.8f - 0.4f);
    };
    set_paint(paint_sh_);
    SetF(paint_sh_, "uHideWing", hide);
    SetF(paint_sh_, "uAmbient", pose.ambient);
    BeginShaderMode(paint_sh_);
    SetShaderValueTexture(paint_sh_, GetShaderLocation(paint_sh_, "maskTex"), mask_tex);
    layer_quad(paint_tex);
    EndShaderMode();

    if (!owned.vinyls.empty() && HasVinylAtlas()) {
        const bool rubs = std::any_of(owned.vinyls.begin(), owned.vinyls.end(), [](const VinylLayer& v) { return v.erase && v.erase_group == 0; });
        for (const Shader* sh : {&vinyl_sh_, &rub_sh_}) {
            if (sh == &rub_sh_ && !rubs) continue;
            SetV2(*sh, "uPivot", rear_w);
            SetV2(*sh, "uOrigin", origin);
            SetV2(*sh, "uSize", Vector2{spr_w, spr_h});
            SetV2(*sh, "uRot", Vector2{cs, sn});
            SetF(*sh, "uMirrorY", pose.reflection ? gy : 0.0f);
            SetF(*sh, "uHideWing", hide);
            SetF(*sh, "uAmbient", pose.ambient);
        }
        if (rubs) set_paint(rub_sh_);
        // The layers over number `k` that rub out its group, handed to the shader
        Texture2D hand_cut{};   // the painting among them: there is room for one
        auto set_cuts = [&](size_t k) {
            hand_cut = Texture2D{};
            std::array<Vector4, VinylLayer::kMaxCuts> where{}, size{}, cell{}, bent_x{}, bent_y{};
            size_t n = 0;
            for (size_t e = k + 1; e < owned.vinyls.size() && n < where.size() && owned.vinyls[k].group > 0; ++e) {
                const VinylLayer& cut = owned.vinyls[e];
                if (!cut.erase || cut.erase_group != owned.vinyls[k].group) continue;
                VinylCell c = FindVinylCell(cut.shape);
                if (cut.painting != nullptr) {
                    if (hand_cut.id != 0) continue;
                    hand_cut = HandPaintingTexture(cut.painting);
                    if (hand_cut.id == 0) continue;
                    c.uv = Rectangle{0.0f, 1.0f, 1.0f, -1.0f};  // kept upside down, and that tells it from the ones of the catalogue
                    c.grow = 1.0f;
                }
                const Vector2 at = P(cut.pos_x, cut.pos_y);
                const float turn = (cut.rotation_deg - pose.chassis_pitch_deg) * DEG2RAD;
                where[n] = Vector4{at.x, at.y, std::cos(turn), std::sin(turn)};
                size[n] = Vector4{(cut.mirrored ? -1.0f : 1.0f) / std::max(1.0f, cut.scale_x * len * c.grow), 1.0f / std::max(1.0f, cut.scale_y * hgt * c.grow), static_cast<float>(cut.color.a) / 255.0f, 0.0f};
                cell[n] = Vector4{c.uv.x, c.uv.y, c.uv.width, c.uv.height};
                if (!cut.corners.Square()) {
                    size[n] = Vector4{1.0f / std::max(1.0f, cut.scale_x * len), 1.0f / std::max(1.0f, cut.scale_y * hgt), size[n].z, cut.mirrored ? -c.grow : c.grow};
                    bent_x[n] = Vector4{cut.corners.X(0), cut.corners.X(1), cut.corners.X(2), cut.corners.X(3)};
                    bent_y[n] = Vector4{cut.corners.Y(0), cut.corners.Y(1), cut.corners.Y(2), cut.corners.Y(3)};
                }
                ++n;
            }
            SetF(vinyl_sh_, "uCuts", static_cast<float>(n));
            if (n == 0) return false;
            const int count = static_cast<int>(n);
            SetShaderValueV(vinyl_sh_, GetShaderLocation(vinyl_sh_, "uCutAt"), where.data(), SHADER_UNIFORM_VEC4, count);
            SetShaderValueV(vinyl_sh_, GetShaderLocation(vinyl_sh_, "uCutSize"), size.data(), SHADER_UNIFORM_VEC4, count);
            SetShaderValueV(vinyl_sh_, GetShaderLocation(vinyl_sh_, "uCutCell"), cell.data(), SHADER_UNIFORM_VEC4, count);
            SetShaderValueV(vinyl_sh_, GetShaderLocation(vinyl_sh_, "uCutX"), bent_x.data(), SHADER_UNIFORM_VEC4, count);
            SetShaderValueV(vinyl_sh_, GetShaderLocation(vinyl_sh_, "uCutY"), bent_y.data(), SHADER_UNIFORM_VEC4, count);
            return true;
        };
        const bool cuts = std::any_of(owned.vinyls.begin(), owned.vinyls.end(), [](const VinylLayer& v) { return v.erase && v.erase_group > 0; });
        SetF(vinyl_sh_, "uCuts", 0.0f);
        const Shader* active = nullptr;
        for (size_t k = 0; k < owned.vinyls.size(); ++k) {
            const VinylLayer& vl = owned.vinyls[k];
            if (vl.erase && vl.erase_group > 0) continue;
            // A layer that rubs out paints the car again, only inside its shape
            const Shader* wanted = vl.erase ? &rub_sh_ : &vinyl_sh_;
            bool bare = wanted != active;  // every batch that is sent forgets its extra textures
            if (wanted != active) {
                if (active != nullptr) EndShaderMode();
                active = wanted;
                BeginShaderMode(*active);
            }
            if ((cuts && !vl.erase) || !vl.corners.Convex()) {
                rlDrawRenderBatchActive();  // the layers before this one keep the values they were given, and a fine net fits in one batch
                bare = true;
            }
            const bool cut = cuts && !vl.erase && set_cuts(k);
            if (bare) {
                SetShaderValueTexture(*active, GetShaderLocation(*active, "maskTex"), mask_tex);
                SetShaderValueTexture(*active, GetShaderLocation(*active, "paintTex"), paint_tex);
                if (cut) SetShaderValueTexture(*active, GetShaderLocation(*active, "cutTex"), GetVinylAtlasTexture());
                if (cut && hand_cut.id != 0) SetShaderValueTexture(*active, GetShaderLocation(*active, "handTex"), hand_cut);
            }
            const Vector2 c = P(vl.pos_x, vl.pos_y);
            rlPushMatrix();
            rlTranslatef(c.x, c.y, 0.0f);
            rlRotatef(vl.rotation_deg - pose.chassis_pitch_deg, 0.0f, 0.0f, 1.0f);
            DrawVinylLayer(vl, vl.scale_x * len, vl.scale_y * hgt, vl.color.ToRaylib());
            rlPopMatrix();
        }
        EndShaderMode();
    }

    SetF(trim_sh_, "uHideWing", hide);
    SetF(trim_sh_, "uAmbient", pose.ambient);
    SetF(trim_sh_, "uSweep", sweep_u);
    BeginShaderMode(trim_sh_);
    SetShaderValueTexture(trim_sh_, GetShaderLocation(trim_sh_, "maskTex"), mask_tex);
    layer_quad(trim_tex);
    EndShaderMode();

    if (pose.soot_film > 0.01f) {
        SetF(soot_sh_, "uFilm", pose.soot_film);
        SetF(soot_sh_, "uTail", kit_art ? 0.18f / 1.26f : 0.0f);
        SetF(soot_sh_, "uSpan", kit_art ? 1.26f : 1.0f);
        SetF(soot_sh_, "uHideWing", hide);
        BeginShaderMode(soot_sh_);
        SetShaderValueTexture(soot_sh_, GetShaderLocation(soot_sh_, "maskTex"), mask_tex);
        SetShaderValueTexture(soot_sh_, GetShaderLocation(soot_sh_, "trimTex"), trim_tex);
        layer_quad(paint_tex);
        EndShaderMode();
    }

    // Original trim.png windows remain 100% intact (no glass cutout or tint overlay on top)

    // ---- Modular 2.5D PNG Aero/Spoilers/Exhausts in front of bodywork ----
    draw_modular(false);

    // ---- Parts mounted on top of the bodywork ---------------------------------------------------------------------
    const float h0 = an.hood_x0;
    const float h1 = 0.955f;
    auto hood_ribbon = [&](float t0, float t1, auto top_m, auto bot_m, Color col, float edge) {
        const int n = 16;
        std::vector<Vector2> up;
        std::vector<Vector2> dn;
        for (int i = 0; i <= n; ++i) {
            float t = t0 + (t1 - t0) * i / n;
            float x = h0 + (h1 - h0) * t;
            float k = (t - t0) / (t1 - t0);
            up.push_back(P(x, an.TopAt(x) + top_m(k) * mv));
            dn.push_back(P(x, an.TopAt(x) + bot_m(k) * mv));
        }
        Ribbon(up, dn, col);
        if (edge > 0.0f) {
            for (int i = 0; i < n; ++i) DrawLineEx(up[i], up[i + 1], fine, Shade(col, edge));
        }
    };
    auto konst = [](float v) { return [v](float) { return v; }; };

    if (!kit_art) {
        const int hs = owned.hood_style;
        // Carbon weave sheen helper for carbon hoods/vents
        auto carbon_weave = [&](float t0, float t1) {
            for (int k = 0; k < 10; ++k) {
                const float f = t0 + (t1 - t0) * (static_cast<float>(k) + 0.3f) / 10.0f;
                const float x = h0 + (h1 - h0) * f;
                const float x2 = h0 + (h1 - h0) * std::min(t1, f + 0.045f);
                DrawLineEx(P(x, an.TopAt(x) - 0.004f * mv), P(x2, an.TopAt(x2) - 0.042f * mv), fine * 0.85f, Color{255, 255, 255, 24});
            }
        };
        if (hs == 1 || hs == 8) {
            hood_ribbon(0.02f, 0.97f, konst(0.005f), konst(-0.052f), Color{20, 22, 27, 255}, 2.4f);
            carbon_weave(0.04f, 0.95f);
        }
        if (hs == 2 || hs == 7 || hs == 8) {
            for (int k = 0; k < 4; ++k) {
                hood_ribbon(0.30f + k * 0.11f, 0.36f + k * 0.11f, konst(0.006f), konst(-0.036f), Color{8, 9, 12, 255}, 0.0f);
                hood_ribbon(0.30f + k * 0.11f, 0.36f + k * 0.11f, konst(0.009f), konst(0.003f), dark_hi, 0.0f);
            }
        } else if (hs == 3) {
            hood_ribbon(0.02f, 0.92f, [](float k) { return 0.088f * std::pow(1.0f - k, 0.7f); }, konst(-0.012f), Shade(body, 0.96f), 1.45f);
            hood_ribbon(0.0f, 0.042f, konst(0.084f), konst(0.0f), Color{8, 9, 12, 255}, 0.0f);
        } else if (hs == 4 || hs == 9) {
            const float sh = (hs == 9) ? 0.195f : 0.105f;
            hood_ribbon(0.08f, 0.78f, [sh](float k) { return sh * std::min(1.0f, k * 2.4f) * (0.65f + 0.35f * k); }, konst(-0.012f), Shade(body, 0.96f), 1.45f);
            hood_ribbon(0.755f, 0.805f, [sh](float k) { return sh * (1.0f - 0.10f * k); }, konst(0.012f), Color{8, 9, 12, 255}, 0.0f);
        } else if (hs == 5) {
            // Sculpted billet supercharger blower: polished ribbed housing, chrome pulley, drive belt & triple butterfly scoop
            const float bx = h0 + (h1 - h0) * 0.30f;
            const float bv = an.TopAt(bx);
            const float w = 0.42f * mx;
            Quad(P(bx - 0.01f * mx, bv + 0.03f * mv), P(bx + w + 0.01f * mx, bv + 0.02f * mv), P(bx + w, an.TopAt(bx + w) - 0.035f * mv), P(bx, bv - 0.035f * mv), Color{16, 18, 22, 255});
            Quad(P(bx, bv + 0.20f * mv), P(bx + w, bv + 0.18f * mv), P(bx + w, an.TopAt(bx + w) - 0.02f * mv), P(bx, bv - 0.02f * mv), Shade(metal, 0.92f));
            Quad(P(bx, bv + 0.20f * mv), P(bx + w, bv + 0.18f * mv), P(bx + w, bv + 0.12f * mv), P(bx, bv + 0.14f * mv), Shade(metal, 1.24f));
            for (int k = 1; k < 7; ++k) DrawLineEx(P(bx + w * k / 7.0f, bv + 0.185f * mv), P(bx + w * k / 7.0f, bv + 0.01f * mv), fine, Shade(metal, 0.52f));
            // Chrome top scoop with crimson intake butterflies
            Quad(P(bx + 0.015f * mx, bv + 0.31f * mv), P(bx + w * 0.96f, bv + 0.29f * mv), P(bx + w * 0.87f, bv + 0.18f * mv), P(bx + 0.05f * mx, bv + 0.195f * mv), Shade(metal, 1.18f));
            Quad(P(bx + 0.04f * mx, bv + 0.29f * mv), P(bx + w * 0.91f, bv + 0.275f * mv), P(bx + w * 0.86f, bv + 0.20f * mv), P(bx + 0.07f * mx, bv + 0.21f * mv), Color{215, 32, 42, 255});
            DrawLineEx(P(bx + w * 0.96f, bv + 0.29f * mv), P(bx + w * 0.87f, bv + 0.18f * mv), std::max(2.2f, 0.032f * ppm), Color{10, 11, 14, 255});
            // Billet front pulley & ribbed Gilmer belt
            DrawLineEx(P(bx + w + 0.03f * mx, bv + 0.09f * mv), P(bx + w + 0.03f * mx, bv - 0.03f * mv), std::max(2.0f, 0.036f * ppm), Color{20, 22, 26, 255});
            DrawCircleV(P(bx + w + 0.03f * mx, bv + 0.09f * mv), 0.058f * ppm, Color{24, 26, 32, 255});
            DrawRing(P(bx + w + 0.03f * mx, bv + 0.09f * mv), 0.028f * ppm, 0.054f * ppm, 0.0f, 360.0f, 16, Shade(metal, 1.15f));
            DrawCircleV(P(bx + w + 0.03f * mx, bv + 0.09f * mv), 0.018f * ppm, Color{16, 18, 22, 255});
        } else if (hs == 6) {
            hood_ribbon(0.25f, 0.72f, konst(0.004f), konst(-0.042f), Color{74, 112, 148, 215}, 1.9f);
        }

        auto flare = [&](Vector2 w, Color col) {
            const Vector2 a{w.x, w.y - ride};
            const float half = std::asin(std::clamp((an.sill * hgt - tire_r) / (tire_r * 1.1f), -0.9f, 0.9f)) / kDeg;
            const float a0 = 180.0f + std::max(-20.0f, half) * 1.0f;
            const float a1 = 360.0f - std::max(-20.0f, half) * 1.0f;
            const int n = 28;
            std::vector<Vector2> up;
            std::vector<Vector2> dn;
            for (int i = 0; i <= n; ++i) {
                float t = static_cast<float>(i) / n;
                float ang = (a0 + (a1 - a0) * t) * kDeg;
                float width = 0.058f + 0.125f * std::sin(t * 3.14159f);
                up.push_back(Vector2{a.x + std::cos(ang) * arch_r * (0.97f + width), a.y + std::sin(ang) * arch_r * (0.97f + width)});
                dn.push_back(Vector2{a.x + std::cos(ang) * arch_r * 0.97f, a.y + std::sin(ang) * arch_r * 0.97f});
            }
            // Sculpted shadow crease around fender flare + glossy highlight + stainless rivet bolts
            for (int i = 0; i < n; ++i) DrawLineEx(up[i], up[i + 1], fine * 2.2f, Color{8, 9, 12, 175});
            Ribbon(up, dn, Shade(col, 0.84f));
            for (int i = 0; i < n; ++i) DrawLineEx(up[i], up[i + 1], fine * 1.05f, Shade(col, 1.32f));
            for (int i = 3; i < n; i += 4) {
                Vector2 m{(up[i].x * 0.62f + dn[i].x * 0.38f), (up[i].y * 0.62f + dn[i].y * 0.38f)};
                DrawCircleV(m, std::max(1.2f, 0.013f * ppm), Color{12, 13, 16, 255});
                DrawCircleV(Vector2{m.x - 0.5f, m.y - 0.5f}, std::max(0.7f, 0.007f * ppm), metal);
            }
        };

        const int fbs = owned.front_bumper_style;
        if (fbs >= 1 && fbs < 10) {
            const float fb = an.front_bottom;
            const float bx = vis.front_axle_x + vis.wheel_radius_m * 1.18f * mx;
            const float ext = (fbs == 3) ? 0.105f : ((fbs == 9) ? 0.055f : 0.020f);
            const float drop = (fbs == 2 || fbs == 4 || fbs == 8 || fbs == 9) ? 0.064f : 0.032f;
            const bool painted = fbs == 2 || fbs == 4 || fbs == 8 || fbs == 9;
            Quad(P(bx, fb + 0.02f * mv), P(1.0f + ext * mx * 0.5f, fb + 0.035f * mv), P(1.0f + ext * mx, fb - drop * mv), P(bx + 0.03f * mx, fb - drop * mv), painted ? Shade(body, 0.68f) : dark);
            // Crisp specular splitter blade edge
            Quad(P(bx + 0.03f * mx, fb - drop * mv + 0.014f * mv), P(1.0f + (ext + 0.025f) * mx, fb - drop * mv + 0.014f * mv), P(1.0f + (ext + 0.025f) * mx, fb - drop * mv - 0.008f * mv), P(bx + 0.03f * mx, fb - drop * mv - 0.008f * mv), Color{12, 13, 16, 255});
            DrawLineEx(P(bx + 0.03f * mx, fb - drop * mv + 0.014f * mv), P(1.0f + (ext + 0.025f) * mx, fb - drop * mv + 0.014f * mv), fine * 0.9f, painted ? Shade(body, 1.25f) : dark_hi);
            if (fbs == 3) {
                const Vector2 top_rod = P(0.985f, fb + 0.20f * mv);
                const Vector2 bot_rod = P(1.0f + 0.075f * mx, fb - 0.02f * mv);
                DrawLineEx(top_rod, bot_rod, std::max(1.8f, 0.014f * ppm), metal);
                DrawCircleV(top_rod, std::max(1.6f, 0.015f * ppm), dark);
                DrawCircleV(bot_rod, std::max(1.6f, 0.015f * ppm), dark);
            } else if (fbs == 5) {
                // Detailed Front-Mount Intercooler with dark recessed backing, brushed aluminum end-tank & horizontal cooling fins
                const float ix = 1.0f - 0.115f * mx;
                Quad(P(ix - 0.01f * mx, fb + 0.225f * mv), P(1.0f + 0.016f * mx, fb + 0.215f * mv), P(1.0f + 0.016f * mx, fb + 0.042f * mv), P(ix - 0.01f * mx, fb + 0.042f * mv), Color{10, 11, 14, 255});
                Quad(P(ix, fb + 0.215f * mv), P(1.0f + 0.012f * mx, fb + 0.205f * mv), P(1.0f + 0.012f * mx, fb + 0.05f * mv), P(ix, fb + 0.05f * mv), Shade(metal, 0.92f));
                for (int k = 1; k < 7; ++k) DrawLineEx(P(ix, fb + (0.05f + k * 0.023f) * mv), P(1.0f + 0.011f * mx, fb + (0.05f + k * 0.023f) * mv), fine * 0.85f, Shade(metal, 0.45f));
                DrawLineEx(P(ix, fb + 0.215f * mv), P(1.0f + 0.012f * mx, fb + 0.205f * mv), fine, Shade(metal, 1.25f));
            } else if (fbs == 6) {
                for (float v : {0.10f, 0.22f}) {
                    Tri(P(1.0f - 0.36f * mx, fb + (v + 0.10f) * mv), P(1.0f - 0.03f * mx, fb + v * mv), P(1.0f - 0.34f * mx, fb + (v + 0.055f) * mv), dark);
                    DrawLineEx(P(1.0f - 0.36f * mx, fb + (v + 0.10f) * mv), P(1.0f - 0.03f * mx, fb + v * mv), fine, dark_hi);
                }
            } else if (fbs == 8) {
                flare(front_w, body);
            }
        }

        const int sss = owned.side_skirt_style;
        if (sss >= 1 && sss < 10) {
            const float s0 = vis.rear_axle_x + vis.wheel_radius_m * 1.12f * mx;
            const float s1 = vis.front_axle_x - vis.wheel_radius_m * 1.12f * mx;
            const bool painted = sss == 2 || sss == 4 || sss == 8;
            const float low = (sss == 2 || sss == 9 || sss == 8) ? 0.075f : 0.042f;
            const Color col = painted ? Shade(body, 0.58f) : ((sss == 7) ? metal : dark);
            Quad(P(s0, an.sill + 0.025f * mv), P(s1, an.sill + 0.025f * mv), P(s1 - 0.03f * mx, an.sill - low * mv), P(s0 + 0.03f * mx, an.sill - low * mv), col);
            DrawLineEx(P(s0, an.sill + 0.025f * mv), P(s1, an.sill + 0.025f * mv), fine, Shade(col, painted ? 1.5f : 2.4f));
            if (sss == 3 || sss == 6) Tri(P(s0, an.sill - 0.02f * mv), P(s0 + 0.20f * mx, an.sill - 0.02f * mv), P(s0 + 0.02f * mx, an.sill + 0.17f * mv), dark);
            if (sss == 5) RoundLine(P(s0 + 0.30f * mx, an.sill - 0.005f * mv), P(s0 + 0.12f * mx, an.sill - 0.03f * mv), 0.06f * ppm, metal);
        }

        const int rbs = owned.rear_bumper_style;
        if (rbs >= 1 && rbs < 10 && rbs != 5 && rbs != 7) {
            const float rb = an.rear_bottom;
            const float rx = vis.rear_axle_x - vis.wheel_radius_m * 1.18f * mx;
            const bool painted = rbs == 1 || rbs == 8;
            const float out_m = (rbs == 6 || rbs == 9) ? 0.10f : 0.02f;
            const Color col = painted ? Shade(body, 0.60f) : dark;
            Quad(P(-out_m * mx, rb + 0.07f * mv), P(rx, rb + 0.02f * mv), P(rx - 0.03f * mx, rb - 0.055f * mv), P(-out_m * mx, rb + 0.015f * mv), col);
            if (!painted) {
                for (int k = 0; k < 3; ++k) {
                    const float fx = -out_m * mx + (0.03f + k * 0.07f) * mx;
                    DrawLineEx(P(fx, rb + 0.05f * mv), P(fx + 0.05f * mx, rb - 0.02f * mv), fine, dark_hi);
                }
            }
            if (rbs == 8) flare(rear_w, body);
        }
    }

    // ---- Side exhausts (legacy procedural styles 7..9 only; styles >= 10 use modular PNG exhausts) ----
    if (exs == 7) {
        const float ex = vis.rear_axle_x + vis.wheel_radius_m * 1.25f * mx;
        RoundLine(P(ex + 0.35f * mx, an.sill - 0.005f * mv), P(ex, an.sill - 0.025f * mv), 0.07f * ppm, metal);
        out.exhaust_screen_pos = P(ex - 0.02f * mx, an.sill - 0.025f * mv);
        out.exhaust_dir = Vector2{-0.75f, 0.25f};
    } else if (exs == 8) {
        const Vector2 p = P(h0 + 0.45f * (h1 - h0), an.TopAt(h0 + 0.45f * (h1 - h0)) - 0.09f * mv);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), 0.065f * ppm, 0.05f * ppm, metal);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), 0.045f * ppm, 0.034f * ppm, Color{12, 12, 14, 255});
        out.exhaust_screen_pos = p;
        out.exhaust_dir = Vector2{-0.35f, -0.92f};
    } else if (exs == 9) {
        const float ex = vis.front_axle_x - vis.wheel_radius_m * 1.35f * mx;
        for (int k = 0; k < 4; ++k) {
            const Vector2 a = P(ex - k * 0.09f * mx, an.sill + 0.05f * mv);
            const Vector2 b = P(ex - (k * 0.09f + 0.10f) * mx, an.sill + 0.20f * mv);
            RoundLine(a, b, 0.045f * ppm, Shade(metal, 0.95f - k * 0.08f));
            DrawCircleV(b, 0.016f * ppm, Color{12, 12, 14, 255});
        }
        out.exhaust_screen_pos = P(ex - 0.25f * mx, an.sill + 0.20f * mv);
        out.exhaust_dir = Vector2{-0.75f, -0.55f};
    }

    // ---- Lights ---------------------------------------------------------------------------------------------------
    Color hl{255, 244, 222, 255};
    const int hls = owned.headlights_style;
    if (hls == 1 || hls == 5) hl = Color{235, 244, 255, 255};
    else if (hls == 2) hl = Color{255, 214, 70, 255};
    else if (hls == 4) hl = Color{214, 234, 255, 255};
    else if (hls == 8) hl = Color{110, 200, 255, 255};
    else if (hls == 9) hl = Color{0, 255, 214, 255};
    if (owned.headlight_color == 1) hl = Color{240, 248, 255, 255};
    else if (owned.headlight_color == 2) hl = Color{255, 212, 48, 255};
    else if (owned.headlight_color == 3) hl = Color{72, 215, 255, 255};
    else if (owned.headlight_color == 4) hl = Color{255, 38, 52, 255};
    else if (owned.headlight_color == 5) hl = Color{205, 255, 0, 255};
    else if (owned.headlight_color == 6) hl = Color{186, 78, 255, 255};
    const float hx = 0.968f;
    const Vector2 hp = an.head[1] > 0.0f ? P(an.head[0], an.head[1]) : P(hx, an.TopAt(0.955f) - 0.115f * mv);
    if (hls == 3 || hls == 7) {
        DrawEllipse(static_cast<int>(hp.x - 0.05f * ppm), static_cast<int>(hp.y), 0.12f * ppm, 0.05f * ppm, Color{14, 15, 18, static_cast<unsigned char>(hls == 7 ? 255 : 170)});
    }
    if (pose.headlights_on && hls != 7) {
        BeginBlendMode(BLEND_ADDITIVE);
        const float power = (hls == 3) ? 0.55f : 1.0f;
        if (!pose.reflection && pose.beam) {
            const Texture2D& beam = BeamTexture();
            const float bl = ppm * 5.2f;
            const float bh = ppm * 1.9f;
            DrawTexturePro(beam, Rectangle{0.0f, 0.0f, static_cast<float>(beam.width), static_cast<float>(beam.height)},
                           Rectangle{hp.x, hp.y, bl, bh}, Vector2{0.0f, bh * 0.5f}, 3.0f - pose.chassis_pitch_deg, WithAlpha(hl, 0.30f * power));
            DrawGlow(Vector2{hp.x + ppm * 2.3f, gy + ppm * 0.03f}, ppm * 2.0f, ppm * 0.16f, WithAlpha(hl, 0.26f * power));
            DrawGlow(hp, ppm * 0.52f, ppm * 0.34f, WithAlpha(hl, 0.36f * power));
            DrawGlow(hp, ppm * 0.30f, ppm * 0.20f, WithAlpha(hl, 0.56f * power));
            DrawGlow(hp, ppm * 0.12f, ppm * 0.085f, WithAlpha(WHITE, power));
        } else {
            // Showroom / daytime crisp LED-Xenon lens glint (keeps headlight optics sharp without milky white fog)
            DrawGlow(hp, ppm * 0.28f, ppm * 0.17f, WithAlpha(hl, 0.24f * power));
            DrawGlow(hp, ppm * 0.15f, ppm * 0.095f, WithAlpha(hl, 0.44f * power));
            DrawGlow(hp, ppm * 0.085f, ppm * 0.060f, WithAlpha(WHITE, 0.82f * power));
        }
        if (hls == 4) DrawRing(Vector2{hp.x - 0.04f * ppm, hp.y}, 0.035f * ppm, 0.052f * ppm, 0.0f, 360.0f, 22, hl);
        if (hls == 5 || hls == 9) DrawLineEx(P(hx - 0.16f * mx, an.TopAt(0.93f) - 0.10f * mv), hp, std::max(2.0f, 0.022f * ppm), hl);
        EndBlendMode();
    }

    Color tl{255, 34, 30, 255};
    const int tls = owned.taillights_style;
    if (tls == 5) tl = Color{255, 110, 30, 255};
    else if (tls == 9) tl = Color{255, 40, 190, 255};
    const Vector2 tp = an.tail[1] > 0.0f ? P(an.tail[0], an.tail[1]) : P(0.014f, std::max(an.rear_bottom + 0.12f, an.TopAt(0.02f) - 0.20f * mv));
    if (tls == 1 || tls == 6) {
        DrawEllipse(static_cast<int>(tp.x + 0.03f * ppm), static_cast<int>(tp.y), 0.05f * ppm, 0.08f * ppm, Color{16, 8, 9, static_cast<unsigned char>(tls == 6 ? 230 : 165)});
    }
    if (pose.headlights_on || pose.braking) {
        BeginBlendMode(BLEND_ADDITIVE);
        const float p = (pose.braking ? 1.0f : 0.45f) * ((tls == 1 || tls == 6) ? 0.55f : 1.0f);
        DrawGlow(tp, ppm * (0.30f + 0.24f * p), ppm * (0.24f + 0.16f * p), WithAlpha(tl, 0.68f * p));
        DrawGlow(tp, ppm * 0.08f, ppm * 0.10f, WithAlpha(Color{255, 190, 165, 255}, p));
        if (!pose.reflection && pose.braking) {
            // Realistic red brake light reflection cast onto wet tarmac behind rear bumper
            DrawGlow(Vector2{tp.x - ppm * 0.35f, gy + ppm * 0.03f}, ppm * 0.95f, ppm * 0.14f, WithAlpha(tl, 0.28f * p));
        }
        if (tls == 3) {
            for (float off : {-0.05f, 0.05f}) DrawRing(Vector2{tp.x + 0.02f * ppm, tp.y + off * ppm}, 0.022f * ppm, 0.034f * ppm, 0.0f, 360.0f, 16, tl);
        } else if (tls == 4 || tls == 7) {
            DrawLineEx(Vector2{tp.x, tp.y - 0.09f * ppm}, Vector2{tp.x, tp.y + 0.09f * ppm}, std::max(2.0f, 0.025f * ppm), tl);
        }
        EndBlendMode();
    }

    if (pose.reflection) {
        rlDrawRenderBatchActive();
        rlPopMatrix();
        rlEnableBackfaceCulling();
    }

    out.driven_tire_contact = Vector2{(owned.Drive(cdef) == "FWD") ? front_w.x : rear_w.x, gy - 3.0f};
    out.engine_bay_pos = P(h0 + 0.45f * (h1 - h0), an.TopAt(h0 + 0.45f * (h1 - h0)) - 0.10f * mv);
    return out;
}

}  // namespace drag
