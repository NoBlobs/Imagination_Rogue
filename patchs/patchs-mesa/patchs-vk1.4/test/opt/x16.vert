#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_EXT_shader_16bit_storage : require
#extension GL_EXT_shader_explicit_arithmetic_types : require
layout(xfb_buffer = 0, xfb_stride = 32) out;
layout(location = 0, xfb_buffer = 0, xfb_offset = 0) out f16vec4 a;
layout(location = 1, xfb_buffer = 0, xfb_offset = 8) flat out u16vec2 b;
layout(location = 1, component = 2, xfb_buffer = 0, xfb_offset = 12) flat out int16_t c;
layout(location = 2, xfb_buffer = 0, xfb_offset = 16) out float d;
layout(location = 7, xfb_buffer = 0, xfb_offset = 20) out float16_t e;
layout(location = 3, xfb_buffer = 0, xfb_offset = 24) flat out uint16_t f[3];
layout(location = 6) flat out uint id;
void main() {
  int i = gl_VertexIndex;
  a = f16vec4(vec4(i * 0.5) + vec4(0, 1, 2, 3));
  b = u16vec2(i * 3 + 7, 60000 + i);
  c = int16_t(-i);
  d = i * 0.25;
  e = float16_t(-i);
  f[0] = uint16_t(i + 100); f[1] = uint16_t(i + 200); f[2] = uint16_t(i + 300);
  id = i;
  gl_Position = vec4((i % 8 * 4 + 0.5) / 32.0 - 1.0, (i / 8 * 4 + 0.5) / 32.0 - 1.0, 0.5, 1);
  gl_PointSize = 1.0;
}
