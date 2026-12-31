#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location = 0) in vec2 pos;
layout(location = 1) in vec4 col;
layout(location = 2) in vec2 off;
layout(location = 3) in float z;
layout(location = 0) out vec4 c;
layout(location = 1) flat out vec4 f;
layout(push_constant) uniform P { vec4 zk; };  // z, z of each vertex, scale and offset of the attribute
void main() {
  float v = zk.x + zk.y * (gl_VertexIndex % 3);
  gl_Position = vec4(pos + off, v * zk.z + zk.w + z * 1e-3, 1);
  gl_PointSize = 3;
  c = clamp(col, 0, 1);
  f = vec4(gl_VertexIndex * 37 % 256, gl_VertexIndex * 101 % 256, gl_VertexIndex * 7 % 256, 255) / 255;
}
