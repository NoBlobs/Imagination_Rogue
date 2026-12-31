#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// With early tests the driver can draw it as opaque.
layout(early_fragment_tests) in;
layout(location = 0) in vec4 c;
layout(location = 0) out vec4 o0;
layout(location = 1) out vec4 o1;
void main() {
  o0 = c;
  o1 = c;
}
