#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform PC { vec4 rect; vec4 k; };
void main(){ vec2 v=vec2(gl_VertexIndex==1||gl_VertexIndex==3||gl_VertexIndex==4, gl_VertexIndex==2||gl_VertexIndex==4||gl_VertexIndex==5); gl_Position=vec4(mix(rect.xy,rect.zw,v),0.5,1); }
