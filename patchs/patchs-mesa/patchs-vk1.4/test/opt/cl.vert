#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform P { vec4 v[6]; }; layout(location=0) out float t; void main(){ gl_Position=v[gl_VertexIndex]; t=float(gl_VertexIndex&1); }
