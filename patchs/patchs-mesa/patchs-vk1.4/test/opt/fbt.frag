#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(set = 0, binding = 0) uniform sampler2D a;
layout(location = 0) out vec4 c;
void main() { c = textureLod(a, gl_FragCoord.xy / 1024, 0); }
