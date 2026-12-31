#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform PC { vec4 rect; vec4 k; };
layout(location=0) out vec4 o0;
layout(location=1) out vec4 o1;
layout(location=2) out vec4 o2;
layout(location=3) out vec4 o3;
void main(){ ivec2 p=ivec2(gl_FragCoord.xy);
 o0=vec4(1, p.x, p.y, 1*k.x);
 o1=vec4(2, p.x, p.y, 2*k.x);
 o2=vec4(3, p.x, p.y, 3*k.x);
 o3=vec4(4, p.x, p.y, 4*k.x);
}
