#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(set = 0, binding = 0) buffer B { uint o[]; };
void main() { atomicAdd(o[gl_VertexIndex], 1); atomicMax(o[32 + gl_DrawID], uint(gl_InstanceIndex) + 1); gl_Position = vec4(4, 4, 0, 1); gl_PointSize = 1; }
