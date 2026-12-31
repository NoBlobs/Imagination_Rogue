#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location = 0) in vec4 c;
layout(location = 1) flat in vec4 f;
layout(location = 0) out vec4 o0;
layout(location = 1) out vec4 o1;
void main() {
  o0 = c * 0.75 + f * 0.25;
  o1 = f;
}
