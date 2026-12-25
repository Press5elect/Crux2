#version 460 core
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
// Crux2 - random overlapping triangles with tfx.glsl's varyings (equal depths among them).
layout(location=0) out VSOutput { vec4 t; vec4 ti; vec4 c; float inv_cov; flat uint interior; } o;
layout(push_constant) uniform P { uint seed; } pc;
uint h(uint x){ x^=x>>16; x*=0x7feb352dU; x^=x>>15; x*=0x846ca68bU; x^=x>>16; return x; }
float r(uint k){ return float(h(k*2654435761u+pc.seed)&0xffffffu)/16777216.0; }
void main(){
  uint tri=uint(gl_VertexIndex)/3u, v=uint(gl_VertexIndex); uint k=v*16u;
  vec2 ctr=vec2(r(tri*16u+900001u),r(tri*16u+900002u))*2.4-1.2;
  float z=floor(r(tri*16u+900003u)*64.0)/64.0;           // equal depths too
  gl_Position=vec4(ctr+(vec2(r(k),r(k+1u))-0.5)*1.4, min(0.999,z+0.02*r(k+2u)*float(tri&1u)),1.0);
  float q=0.5+r(k+3u); vec2 uv=vec2(r(k+4u),r(k+5u))*2.0;
  o.t=vec4(uv*q,r(k+6u),q); o.ti=vec4(uv,uv*256.0*q);
  o.c=floor(vec4(r(k+7u),r(k+8u),r(k+9u),r(k+10u))*256.0); o.inv_cov=0.0; o.interior=1u; }
