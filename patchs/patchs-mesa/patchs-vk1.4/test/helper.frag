#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_EXT_buffer_reference : enable
#extension GL_EXT_buffer_reference2 : enable
#extension GL_EXT_buffer_reference_uvec2 : enable
#extension GL_EXT_scalar_block_layout : enable
layout(std430, buffer_reference, buffer_reference_align=4) buffer B { uint v[]; };
layout(push_constant) uniform PC { uvec2 a; uvec2 b; uint n; uint m; };
layout(location=0) out vec4 c;
void main(){ ivec2 q=ivec2(gl_FragCoord.xy); int i=q.y*64+q.x; B(a).v[i]=1; atomicAdd(B(b).v[i],1); float f=float(B(a).v[i])*gl_FragCoord.x; c=vec4(1,abs(dFdx(f))>1e9?1:0,0,1); }
