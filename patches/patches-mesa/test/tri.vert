#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform PC { uvec2 a; uvec2 b; uint n; uint m; vec2 p[3]; };
void main(){ gl_Position=vec4(p[gl_VertexIndex%3],0,1); }
