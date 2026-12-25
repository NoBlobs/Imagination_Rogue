#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_GOOGLE_include_directive : require
#include "spill.glsl"
layout(location = 0) out uint c;
void main() {
  const uvec4 r = spill(uint(gl_FragCoord.x) + uint(gl_FragCoord.y) * 64);
  c = r.x ^ r.y * 3 ^ r.z * 5 ^ r.w * 7;
}
