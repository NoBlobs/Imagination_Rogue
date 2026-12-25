#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// A point for each vertex, with a hash of its attributes as the colour.
layout(location = 0) in vec4 a[8];
layout(location = 0) out vec4 c;
void main() {
  uint h = 2166136261u;
  for (int i = 0; i < 8; i++) {
    uvec4 u = floatBitsToUint(a[i]);
    h = (h ^ u.x) * 16777619u;
    h = (h ^ u.y) * 16777619u;
    h = (h ^ u.z) * 16777619u;
    h = (h ^ u.w) * 16777619u;
  }
  gl_PointSize = 1;
  gl_Position = vec4((vec2(gl_VertexIndex % 64, gl_VertexIndex / 64) + 0.5) / 32 - 1, 0, 1);
  c = unpackUnorm4x8(h);
}
