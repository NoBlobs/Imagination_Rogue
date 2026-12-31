#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_EXT_shader_explicit_arithmetic_types : require
#extension GL_EXT_shader_16bit_storage : require
layout(location=0) in f16vec2 a; layout(location=1) flat in i16vec3 b; layout(location=2) flat in uint64_t c; layout(location=3) in f16vec4 d[2]; layout(location=0) out f16vec4 o;
void main(){ bool ok=b==i16vec3(-5,1234,-30000) && c==0x123456789abcdef0ul && distance(vec4(d[0]),vec4(a.xyxy)*0.5)<0.01 && distance(vec4(d[1]),vec4(a.yxyx)*2.0)<0.02; o=f16vec4(a,ok?1:0,float16_t(dFdx(float(a.x))*0.25)); }
