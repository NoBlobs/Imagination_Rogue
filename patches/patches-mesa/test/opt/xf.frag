#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location = 0) in vec3 a;
layout(location = 1) flat in uint b;
layout(location = 0) out vec4 o;
void main() { o = vec4(a.x / 32.0, float(b % 251u) / 255.0, a.z / 4.0, 1.0); }
