#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform PC { vec4 rect; vec4 k; };
layout(location=0) out vec4 o0;
layout(location=1) out vec4 o1;
layout(location=2) out vec4 o2;
layout(location=3) out uint o3;
layout(location=4) out vec4 o4;
layout(location=5) out vec4 o5;
layout(location=6) out uint o6;
layout(location=7) out vec4 o7;
void main(){ ivec2 p=ivec2(gl_FragCoord.xy);
 o0=vec4(1+p.x, p.y, 0, k.x)/255.0;
 o1=vec4(2+p.x, p.y, 3, k.x)/255.0;
 o2=vec4(3+p.x, p.y, 6, k.x)/255.0;
 o3=uint(k.x)*4u+uint(p.x)+uint(p.y)*64u;
 o4=vec4(5+p.x, p.y, 12, k.x)/255.0;
 o5=vec4(6+p.x, p.y, 15, k.x)/255.0;
 o6=uint(k.x)*7u+uint(p.x)+uint(p.y)*64u;
 o7=vec4(8+p.x, p.y, 21, k.x)/255.0;
}
