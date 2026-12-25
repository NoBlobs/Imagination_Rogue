#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform P { vec4 a, b; }; layout(location=0,index=0) out vec4 o0; layout(location=0,index=1) out vec4 o1;
void main(){ float f=floor(gl_FragCoord.x)/63.0; o1=b*vec4(f,1.0,1.0-f,f); o0=a; }
