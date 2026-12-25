#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location = 0) flat in vec4 c;
layout(location = 1) in vec4 x[8];
layout(location = 0) out vec4 o0;
layout(location = 1) out vec4 o1;
void main() {
  vec4 s = vec4(0);
  for (int j = 0; j < 8; j++) s += x[j];
  o0 = c + (dot(s, vec4(1)) < -1e9 ? vec4(1) : vec4(0));
  o1 = o0;
}
