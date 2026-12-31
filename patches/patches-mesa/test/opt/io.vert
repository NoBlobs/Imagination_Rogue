#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_EXT_shader_explicit_arithmetic_types : require
#extension GL_EXT_shader_16bit_storage : require
layout(location=0) out f16vec2 a; layout(location=1) flat out i16vec3 b; layout(location=2) flat out uint64_t c; layout(location=3) out f16vec4 d[2];
void main(){ vec2 p=vec2(gl_VertexIndex&1,gl_VertexIndex>>1)*4-1; gl_Position=vec4(p,0,1); a=f16vec2(p); b=i16vec3(-5,1234,int16_t(-30000)); c=0x123456789abcdef0ul; d[0]=f16vec4(p.xyxy)*float16_t(0.5); d[1]=f16vec4(p.yxyx)*float16_t(2); }
