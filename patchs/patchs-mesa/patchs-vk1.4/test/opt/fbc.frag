#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// One colour, a gradient, or noise, in stripes of blocks or everywhere.
layout(constant_id = 0) const uint CONTENT = 3;
layout(push_constant) uniform PC { uint seed, w, h; };
layout(location = 0) out vec4 c;
void main() {
  uvec2 p = uvec2(gl_FragCoord.xy);
  uint n = (p.x * 73856093u) ^ (p.y * 19349663u) ^ (seed * 83492791u);
  n = (n ^ (n >> 13)) * 1274126177u;
  n ^= n >> 16;
  uint k = CONTENT < 3 ? CONTENT : (p.x / 16 + p.y / 16 + seed) % 3;
  c = k == 0 ? vec4(0.25, 0.5, 0.75, 1) : k == 1 ? vec4(p, p.yx) / 256 : unpackUnorm4x8(n);
}
