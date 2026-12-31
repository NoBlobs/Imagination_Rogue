#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location = 0) in vec2 p;
layout(location = 1) in uint id;
layout(xfb_buffer = 0, xfb_stride = 48) out;
layout(location = 0, xfb_buffer = 0, xfb_offset = 16) out vec3 a;
layout(location = 1, xfb_buffer = 0, xfb_offset = 28) flat out uint b;
layout(xfb_buffer = 0) out gl_PerVertex { layout(xfb_offset = 0) vec4 gl_Position; float gl_PointSize; };
layout(location = 2, xfb_buffer = 0, xfb_offset = 32) out vec4 c;
void main() {
  float w = 1.0 + float(id % 3) * 0.5;
  gl_Position = vec4(p * w, 0.25 * w, w);
  gl_PointSize = 1.0;
  a = vec3(id, gl_VertexIndex, gl_InstanceIndex);
  b = id * 7u + 1u;
  c = vec4(p, float(id) * 0.5, 1.0);
}
