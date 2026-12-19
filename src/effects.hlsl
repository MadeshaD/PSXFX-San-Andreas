sampler2D Image : register(s0);
sampler2D Palette : register(s1);
float4 GradeControl : register(c0); // saturation, contrast, strength, cell size
float4 ScreenControl : register(c1); // active grid XY, quantization mode, dither mode
float4 Levels : register(c2); // RGB levels minus one, threshold
float4 Row0 : register(c3);
float4 Row1 : register(c4);
float4 Row2 : register(c5);
float4 Row3 : register(c6);

float Threshold(float2 p){
 float2 q=frac(floor(p)*.25)*4;
 float4 row=q.y<1?Row0:(q.y<2?Row1:(q.y<3?Row2:Row3));
 return q.x<1?row.x:(q.x<2?row.y:(q.x<3?row.z:row.w));
}
float3 Grade(float3 c, float2 cell){
 float l=dot(c,float3(.299,.587,.114));
 c=saturate(lerp(float3(l,l,l),c,GradeControl.x));
 c=saturate((c-.5)*GradeControl.y+.5);
 float t=Threshold(cell/GradeControl.w);
 float strength=GradeControl.z;
 float3 levels=Levels.rgb;
 float3 delta=0;
 if(ScreenControl.w<.5){
  delta=(t-.5)*strength;
 }else{
  float brightness=dot(c,float3(.299,.587,.114));
  float3 signal=ScreenControl.w<1.5 ? float3(brightness,brightness,brightness) : c;
  c=lerp(c,c*step(t,signal*Levels.w),strength);
 }
 // RGB555 uses the signed 4x4 offset BEFORE truncating the low bits.
 // Other depths scale by the size of one quantization interval.
 float3 codes;
 if(ScreenControl.z>1.5) codes=floor(c*levels+delta);
 else if(ScreenControl.z>.5){
  float3 rgb=floor(c*255+.5);
  codes=floor(rgb*((levels+1)/256)+delta);
 }else codes=floor(c*levels+.5+delta);
 return lerp(saturate(codes/levels),c,step(254.5,levels));
}
float4 CopyPS(float2 uv:TEXCOORD0) : COLOR0 {
 return tex2Dlod(Image,float4(uv,0,0));
}
float4 PostPS(float2 uv:TEXCOORD0) : COLOR0 {
 float4 c=tex2Dlod(Image,float4(uv,0,0));
 c.rgb=Grade(c.rgb,floor(uv*ScreenControl.xy));
 [branch] if(ScreenControl.z>2.5){
  float intensity=dot(c.rgb,float3(0.33333333,0.33333333,0.33333333));
  c.rgb=tex2Dlod(Palette,float4(intensity,uv.y,0,0)).rgb;
 }
 return c;
}
