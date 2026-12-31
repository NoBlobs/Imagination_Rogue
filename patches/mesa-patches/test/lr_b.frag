#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform PC { vec4 rect; vec4 k; };
layout(input_attachment_index=0,set=0,binding=0) uniform subpassInput i0;
layout(input_attachment_index=1,set=0,binding=1) uniform subpassInput i1;
layout(input_attachment_index=2,set=0,binding=2) uniform subpassInput i2;
layout(input_attachment_index=3,set=0,binding=3) uniform subpassInput i3;
layout(location=0) out vec4 o;
void main(){ vec4 a=subpassLoad(i0),b=subpassLoad(i1),c=subpassLoad(i2),d=subpassLoad(i3); o=vec4(a.x+b.x*10+c.x*100+d.x*1000, a.y+b.z*64, c.y+d.z*64, a.w+b.w*2+c.w*3+d.w*4); }
