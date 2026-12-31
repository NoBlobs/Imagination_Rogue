#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_ARB_shader_viewport_layer_array : require
layout(push_constant) uniform P { uint mode; }; layout(location=0) out flat uint c;
void main(){ uint i=uint(gl_InstanceIndex); vec2 p=vec2((gl_VertexIndex<<1)&2,gl_VertexIndex&2)*2.0-1.0; gl_Position=vec4(p,mode==3u?(i&1u)==0u?0.5:1.5:0.5,1); c=i; gl_ViewportIndex=0; gl_Layer=0; if(mode==0u||mode==3u) gl_ViewportIndex=int(i); else if(mode==1u) gl_Layer=int(i); else { gl_ViewportIndex=int(i&15u); gl_Layer=int(i>>4); } }
