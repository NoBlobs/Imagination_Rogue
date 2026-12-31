#version 450
#extension GL_ARB_shader_draw_parameters : require
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// Each draw fills the cell of 4x4 pixels that its instance index tells, with its parameters as the
// colour.
layout(location = 0) in uint idx;  // vertex n has n
layout(location = 0) flat out uvec4 c;
void main() {
  const vec2 k[6] = {{0, 0}, {1, 0}, {0, 1}, {0, 1}, {1, 0}, {1, 1}};
  uint cell = gl_InstanceIndex;
  vec2 p = vec2(cell % 16, cell / 16) + k[(gl_VertexIndex - gl_BaseVertexARB) % 6];
  gl_Position = vec4(p / 8 - 1, 0, 1);
  c = uvec4(gl_DrawIDARB, gl_BaseVertexARB, gl_BaseInstanceARB, idx == gl_VertexIndex ? 1 : 2);
}
