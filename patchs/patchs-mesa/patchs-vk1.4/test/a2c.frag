#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform PC { vec4 rect; vec4 k; };
layout(location=0) out vec4 o0;
layout(location=1) out vec4 o1;
void main(){ float l = gl_FragCoord.x < 32.0 ? 1.0 : 0.0; o0 = vec4(5, 6, 7, l); o1 = vec4(8, 9, 10, 1.0 - l); }
