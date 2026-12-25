#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) in vec2 p; layout(location=1) in vec4 c; layout(location=2) in vec2 s; layout(location=3) in uint vid; layout(location=4) in uint iv;
layout(push_constant) uniform P { int ref, draw; } pc; layout(location=0) flat out uvec4 f; layout(location=1) out vec2 sm;
void main(){ int d=pc.draw+gl_DrawID; gl_Position=vec4(p+vec2(gl_InstanceIndex*0.11,d*0.13),0,1); bool ok=pc.ref!=0||(uint(gl_VertexIndex)==vid&&gl_BaseInstance<=gl_InstanceIndex); f=uvec4(vid,uint(gl_InstanceIndex)|iv<<8|uint(d)<<16|(ok?1u<<24:0u),packUnorm4x8(c),packSnorm2x16(s)); sm=p; }
