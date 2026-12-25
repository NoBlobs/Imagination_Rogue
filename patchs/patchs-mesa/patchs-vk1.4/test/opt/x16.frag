#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_EXT_shader_16bit_storage : require
#extension GL_EXT_shader_explicit_arithmetic_types : require
layout(location = 0) in f16vec4 a;
layout(location = 1) flat in u16vec2 b;
layout(location = 1, component = 2) flat in int16_t c;
layout(location = 2) in float d;
layout(location = 7) in float16_t e;
layout(location = 3) flat in uint16_t f[3];
layout(location = 6) flat in uint id;
layout(location = 0) out vec4 o;
void main() {
  int i = int(id);
  bool ok = vec4(a) == vec4(i * 0.5) + vec4(0, 1, 2, 3) && uvec2(b) == uvec2(i * 3 + 7, 60000 + i) && int(c) == -i && d == i * 0.25 && float(e) == float(-i) && uint(f[0]) == i + 100 && uint(f[1]) == i + 200 && uint(f[2]) == i + 300;
  o = ok ? vec4(1, 0, 1, 1) : vec4(0, 1, 0, 1);
}
