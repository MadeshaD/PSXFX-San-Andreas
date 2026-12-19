struct Output {
 float4 pos : POSITION0;
 float4 color : COLOR0;
 float3 uvw : TEXCOORD0;
 float3 viewPos : TEXCOORD1;
 float3 uvDepth : TEXCOORD2;
 float4 weightedRGB : TEXCOORD3;
#ifdef HAS_CUBE
 float3 reflection : TEXCOORD4;
#endif
};
#ifndef PIXEL_STAGE
// Shader model 3.0. Constants shared by fixed-function meshes and seam inserts.
row_major float4x4 WVP : register(c0);
row_major float4x4 World : register(c4);
row_major float4x4 NormalMatrix : register(c8);
float4 Grid : register(c12); // width, height, snap amount, active light span
float4 MatDiffuse : register(c13);
float4 MatAmbient : register(c14);
float4 MatEmissive : register(c15);
float4 GlobalAmbient : register(c16);
float4 Sources : register(c17); // diffuse, ambient, emissive, lighting enabled
float4 Directions[8] : register(c18);
float4 LightColors[8] : register(c26);
float4 LightAmbient[8] : register(c34);
row_major float4x4 View : register(c42);
float4 Misc : register(c47); // fog density, range fog, view snap, cube interpolation
float4 ViewStep : register(c48); // XY projection steps
float4 ViewShift : register(c49); // off-axis projection offset
float4 LightPosition[8] : register(c50);
float4 Falloff[8] : register(c58); // attenuation 0..2, exponent
float4 Cone[8] : register(c66); // cos(outer), reciprocal cone width
#ifdef HAS_CUBE
row_major float4x4 CubeMatrix : register(c74);
#endif
struct Input {
 float3 pos : POSITION0;
#ifndef NO_COLOR
 float4 color : COLOR0;
#endif
#ifndef NO_UV
 float2 uv : TEXCOORD0;
#endif
#ifdef HAS_NORMAL
 float3 normal : NORMAL0;
#endif
};
float4 SelectSource(float mode, float4 material, float4 color) {
 return mode > 0.5 ? color : material;
}
float4 GeometryPosition(float4 p,float4 Grid,float4 Misc) {
 // Do not snap points behind or extremely close to the eye plane.
 float snapAmount=Grid.z;
 if (p.w > 0.0009765625 && snapAmount > 0.0) {
  if(Misc.z>.5){
   // Keep Z/W intact through near-plane clipping, even on long road triangles.
   float2 cell = (p.xy/p.w-ViewShift.xy)/ViewStep.xy;
   p.xy -= frac(cell)*ViewStep.xy*(snapAmount*p.w);
  }else{
   float2 s=(p.xy/p.w*float2(.5,-.5)+.5)*Grid.xy;
   float2 target=((floor(s+.5)/Grid.xy-.5)*float2(2,-2))*p.w;
   p.xy=lerp(p.xy,target,snapAmount);
  }
 }
 return p;
}
Output ShadeVertex(Input i,float4 p) {
 Output o;
#ifdef NO_COLOR
 float4 inputColor=float4(1,1,1,1);
#else
 float4 inputColor=i.color;
#endif
#ifdef NO_UV
 float2 inputUV=float2(0,0);
#else
 float2 inputUV=i.uv;
#endif
 float4 wp = mul(float4(i.pos,1),World);
 o.pos = p;
 o.color = inputColor;
 if (Sources.w > 0.5) {
  float4 diffuse = SelectSource(Sources.x,MatDiffuse,inputColor);
  float3 ambient = SelectSource(Sources.y,MatAmbient,inputColor).rgb;
  float3 emissive = SelectSource(Sources.z,MatEmissive,inputColor).rgb;
  float3 color = emissive + ambient * GlobalAmbient.rgb;
#ifdef HAS_NORMAL
  float3 n = mul(float4(i.normal,0),NormalMatrix).xyz;
  n /= max(length(n),0.000001);
#else
  float3 n=0;
#endif
  [loop] for(int j=0;j<(int)Grid.w;j++){
   float3 L=-Directions[j].xyz;
   float atten=1;
   if(LightAmbient[j].w>.5){
    float3 offset=LightPosition[j].xyz-wp.xyz;
    float dist=length(offset);
    L=offset/max(dist,1e-6);
    float denom=dot(Falloff[j].xyz,float3(1,dist,dist*dist));
    atten=dist<=Directions[j].w ? rcp(max(denom,1e-6)) : 0;
    if(LightAmbient[j].w>1.5){
     float f=saturate((dot(-L,Directions[j].xyz)-Cone[j].x)*Cone[j].y);
     atten*=f>0 ? pow(f,Falloff[j].w) : 0;
    }
   }
   color+=atten*(ambient*LightAmbient[j].rgb+diffuse.rgb*LightColors[j].rgb*saturate(dot(n,L)));
  }
  o.color = float4(saturate(color),diffuse.a);
 }
 float w=p.w;
 // Signed W is still required for the existing affine UV path.
 o.uvw=float3(inputUV*w,w);
 o.uvDepth=float3(inputUV,w*w);
 float positive=max(w,0.0);
 o.weightedRGB=float4(saturate(o.color.rgb)*positive,positive);
 o.viewPos = mul(wp,View).xyz;
#ifdef HAS_CUBE
 float3 viewNormal=mul(mul(float4(i.normal,0),NormalMatrix),View).xyz;
 viewNormal/=max(length(viewNormal),1e-6);
 float3 incident=o.viewPos/max(length(o.viewPos),1e-6);
 float3 reflected=reflect(incident,viewNormal);
 o.reflection=mul(float4(reflected,1),CubeMatrix).xyz*lerp(1,p.w,Misc.w);
#endif
 return o;
}
Output VSMain(Input i) {
 return ShadeVertex(i,GeometryPosition(mul(float4(i.pos,1),WVP),Grid,Misc));
}
// Snap each endpoint once, then interpolate the bridge in clip space.
Output StitchVS(Input i,float4 a:TEXCOORD3,float4 b:TEXCOORD4,float2 t:TEXCOORD5,float4 c:TEXCOORD6){
 float4 origin=GeometryPosition(a,Grid,Misc);
 float4 ab=GeometryPosition(b,Grid,Misc)-origin;
 float4 ac=GeometryPosition(c,Grid,Misc)-origin;
 return ShadeVertex(i,origin+ab*t.x+ac*t.y);
}
#else
// Pixel constants occupy a different register bank from vertex constants.
float4 FogColor : register(c0);
float4 PSFog : register(c1); // enabled, mode, start, end
float4 PSMisc : register(c2); // density, range fog
float4 TextureGrid : register(c4); // reduced width, color-only, reduced height, brightness
float4 AffineControl : register(c3); // strength, max displacement in base texels, width, height
float2 BoundedUV(float2 baseUV, float3 affineUVW, float4 control) {
 float amount = saturate(control.x);
 if (amount <= 0.0 || control.y <= 0.0 || affineUVW.z <= 0.0001) return baseUV;
 float2 size = max(control.zw, float2(1.0,1.0));
 float2 delta = (affineUVW.xy / affineUVW.z - baseUV) * size;
 // Smooth radial cap. Apply amount AFTER the cap for linear strength control.
 delta /= 1.0 + length(delta) / control.y;
 return baseUV + amount * delta / size;
}
float2 PrecisionUV(float2 uv,float2 steps){
 if(steps.x<1.0)return uv;
 return (floor(uv*steps)+0.5)/steps;
}
float3 VertexRGB(float3 base,float4 weighted,float w,float secondMoment,float strength){
 if(strength<=0.0||w<=0.0001)return base;
 // Interpolated W^2 / mean(W)^2 - 1 is the relative depth variance.
 // Keep full screen-linear shading through 2:1 depth, then ease back
 // towards the game's lighting on long or near-plane-crossing faces.
 float meanSq=w*w;
 float excess=max(secondMoment-1.125*meanSq,0.0);
 float blend=strength*meanSq/(meanSq+4.0*excess);
 return lerp(base,weighted.rgb/max(weighted.a,0.0001),blend);
}
sampler2D BaseTexture : register(s0);
#ifdef HAS_CUBE
samplerCUBE Environment : register(s1);
#endif
float4 PSMain(Output i) : COLOR0 {
 if(TextureGrid.w<0)return float4(1,0,1,1); // diagnostic color for bridge draws only
 float2 uv=BoundedUV(i.uvDepth.xy,i.uvw,AffineControl);
 float2 sampled=PrecisionUV(uv,float2(PSMisc.z,FogColor.a));
 float4 c = i.color;
 c.rgb=VertexRGB(c.rgb,i.weightedRGB,i.uvw.z,i.uvDepth.z,PSMisc.w);
 // Match the exact point-sampled centers of a downscaled source, even
 // when the original would not have fit into a copy cache.
 float2 dx=ddx(uv),dy=ddy(uv);
 if(TextureGrid.y<.5){
  if(TextureGrid.x>.5){
   sampled=PrecisionUV(sampled,TextureGrid.xz);
   c*=tex2Dlod(BaseTexture,float4(sampled,0,0));
  }else c*=tex2Dgrad(BaseTexture,sampled,dx,dy);
 }
#ifdef HAS_CUBE
 float3 reflection=texCUBE(Environment,i.reflection).rgb;
 c.rgb=TextureGrid.y<-.5?c.rgb+reflection:c.rgb*reflection;
#endif
 c.rgb=saturate(c.rgb*TextureGrid.w);
 if(PSFog.x > 0.5) {
  float z = PSMisc.y > 0.5 ? length(i.viewPos) : abs(i.viewPos.z);
  // Cut at the active weather range, without zeroing projected W.
  if(PSFog.x>1.5)clip(PSFog.w-z);
  float f = 1;
  if (PSFog.y < 1.5) f = exp(-PSMisc.x*z); // D3DFOG_EXP=1
  else if (PSFog.y < 2.5) f = exp(-pow(PSMisc.x*z,2));
  else f = (PSFog.w-z)/max(PSFog.w-PSFog.z,0.000001);
  c.rgb = lerp(FogColor.rgb,c.rgb,saturate(f));
 }
 return c;
}

#endif
