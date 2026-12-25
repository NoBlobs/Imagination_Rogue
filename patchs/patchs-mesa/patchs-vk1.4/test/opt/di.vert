#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_EXT_nonuniform_qualifier : require
layout(set=0,binding=0) uniform sampler2D t[]; layout(push_constant) uniform P { uint e[4]; uint mode; }; layout(location=0) out vec4 c; layout(location=1) out vec2 uv;
void main(){ vec2 p=vec2((gl_VertexIndex<<1)&2,gl_VertexIndex&2); uv=p*4.0; c=vec4(0);
 if(mode!=1u) gl_Position=vec4(p*2.0-1.0,0,1);
 else { uint i=uint(gl_InstanceIndex); vec2 o=vec2(float(i&7u),float(i>>3))/4.0-1.0; gl_Position=vec4(o+p*0.125,0,1); c=texelFetch(t[nonuniformEXT(e[(i*3u+(i>>2))&3u])],ivec2(1,1),2); } }
