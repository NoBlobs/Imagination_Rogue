#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location = 0) in vec2 p;
layout(location = 1) in uint id;
layout(location = 0) out vec3 a;
layout(location = 1) flat out uint b;
void main() {
  float w = 1.0 + float(id % 3) * 0.5;
  int i = gl_InstanceIndex - gl_BaseInstance;
  gl_Position = vec4((p * (i == 0 ? 1.0 : 0.45) + vec2(0, float(gl_DrawID) * 0.05)) * w, 0.25 * w, w);
  a = vec3(id, gl_VertexIndex, i);
  b = id * 7u + 1u;
}
