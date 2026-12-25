#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform P { vec4 v[6]; }; void main(){ gl_Position=vec4(v[gl_VertexIndex].xy/32.0-1.0,0,1); }
