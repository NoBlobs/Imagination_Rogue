#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_EXT_buffer_reference : require
layout(buffer_reference,std430,buffer_reference_align=4) buffer R { uint v[]; };
layout(push_constant) uniform P { R r; };
layout(std430,set=0,binding=0) buffer O { uint v[]; }; layout(r32ui,set=0,binding=1) uniform uimage2D im; layout(std430,set=0,binding=2) buffer C { uint add, mx, cas, orr; };
void main(){ uint i=uint(gl_VertexIndex+gl_InstanceIndex*3); v[i]=i*7u+1u; r.v[i]=i^0x5555u; imageStore(im,ivec2(i&31u,i>>5),uvec4(i+100u)); imageAtomicAdd(im,ivec2(i&31u,20),1u); atomicAdd(add,1u); atomicMax(mx,i); uint o=cas; for(;;){ uint n=atomicCompSwap(cas,o,o+1u); if(n==o) break; o=n; } atomicOr(orr,1u<<(i&31u)); gl_Position=vec4(vec2((gl_VertexIndex<<1)&2,gl_VertexIndex&2)*2.0-1.0,0,1); }
