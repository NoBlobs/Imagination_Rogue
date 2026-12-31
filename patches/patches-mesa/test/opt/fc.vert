#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform P { vec4 v[6]; }; layout(location=0) flat out uvec2 f; layout(location=1) out float t; layout(location=2) flat out float g; void main(){ gl_Position=v[gl_VertexIndex]; f=uvec2(gl_VertexIndex*77+5,gl_VertexIndex*1000+0x01234567); t=1.0; g=float(gl_VertexIndex)*0.125+0.3; }
