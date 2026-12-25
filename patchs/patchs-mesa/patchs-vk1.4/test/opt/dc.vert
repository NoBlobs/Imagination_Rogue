#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) out flat uint c;
void main(){ uint i=uint(gl_DrawID); vec2 p=vec2(float((gl_VertexIndex<<1)&2),float(gl_VertexIndex&2))*2.0; vec2 o=vec2(float(i&7u),float(i>>3)); gl_Position=vec4((o+p*0.2375+0.02)/4.0-1.0,0,1); c=i+1u; }
