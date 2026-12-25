#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// The same as masked.frag, without the second output.
layout(early_fragment_tests) in;
layout(location = 0) in vec4 c;
layout(location = 0) out vec4 o0;
void main() { o0 = c; }
