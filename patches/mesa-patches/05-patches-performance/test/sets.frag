#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(set = 1, binding = 2) uniform B { vec4 b; };
layout(set = 3, binding = 1) readonly buffer C { vec4 d[]; };
layout(push_constant) uniform P { vec4 k; };
layout(location = 0) in vec4 c;
layout(location = 0) out vec4 o;
void main() { o = c + b + d[1] + vec4(0, 0, 0, k.y); }
