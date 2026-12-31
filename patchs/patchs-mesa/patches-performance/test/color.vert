#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location = 0) in vec2 pos;
layout(location = 1) in vec4 col;
layout(location = 2) in vec2 off;
layout(location = 3) in float z;
layout(location = 0) out vec4 c;
void main() {
  gl_Position = vec4(pos + off, z, 1);
  c = col;
}
