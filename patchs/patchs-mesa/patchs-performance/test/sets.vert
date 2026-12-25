#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(set = 0, binding = 0) uniform A { vec4 a[4]; };
layout(push_constant) uniform P { vec4 k; };
layout(location = 0) out vec4 c;
void main() {
  vec2 p = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
  gl_Position = vec4(p * a[gl_InstanceIndex].xy + a[gl_InstanceIndex].zw, 0, 1);
  c = vec4(k.x * (gl_InstanceIndex + 1), 0, 0, 0);
}
