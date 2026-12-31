#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform P { int m; } pc;
layout(location = 0) flat out vec4 c;
layout(location = 1) out vec4 x[8]; // only to use more memory
const vec2 Q[6] = {vec2(0, 0), vec2(1, 0), vec2(0, 1), vec2(0, 1), vec2(1, 0), vec2(1, 1)};
void main() {
  vec2 q = Q[gl_VertexIndex % 6]; vec2 a;
  if (pc.m == 0) { a = q * 100.0; c = vec4(0, 1, 0, 1); }
  else if (pc.m == 2) { a = vec2(0, 900) + q * vec2(100, 124); c = vec4(1); }
  else { int i = gl_VertexIndex / 6; int l = i / 131072; i %= l > 0 ? 65536 : 131072; // only the first ones cover all of it
     a = vec2(512, 0) + (vec2(i % 256, i / 256) + q) * 2.0; c = vec4(1, 0, 0, 1); }
  for (int j = 0; j < 8; j++) x[j] = vec4(gl_VertexIndex & 255, gl_VertexIndex >> 8 & 255, a + float(j));
  gl_Position = vec4(a / 512.0 - 1.0, 0.5, 1);
}
