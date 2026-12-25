#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
void main(){ gl_Position=vec4(vec2((gl_VertexIndex<<1)&2,gl_VertexIndex&2)*2.0-1.0,0,1); }
