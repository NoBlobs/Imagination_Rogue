#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) flat in vec4 v; layout(location=1) flat in int id; layout(location=0) out vec4 c; layout(std430,binding=0) buffer O { vec4 o[]; };
void main(){ if(ivec2(gl_FragCoord.xy)==ivec2(5,5)) { o[id]=v; o[16+id]=vec4(1); } c=vec4(1); }
