#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// What the pixels of a triangle could get wrong if they are shaded together with the ones of another
// one: the colour, the derivatives, the discard, the coordinates and how many times it runs.
layout(location = 0) in vec4 c;
layout(location = 0) out vec4 o;
layout(constant_id = 0) const int mode = 0;
layout(set = 0, binding = 0) buffer B { uint n, sum; };
void main() {
  switch (mode) {
    case 0: o = c; break;
    case 1: o = abs(vec4(dFdx(c.x), dFdy(c.x), dFdx(c.y), dFdy(c.y))) * 8; break;
    case 2:
      atomicAdd(n, 1);
      atomicAdd(sum, uint(gl_FragCoord.x) * 64 + uint(gl_FragCoord.y));
      o = c;
      break;
    case 3: if (c.x < 0.5) discard; o = c; break;
    case 4: o = vec4(c.xyz, 0.25); break;
    case 5: o = vec4(fwidth(gl_FragCoord.xy), gl_FrontFacing ? 1 : 0, dFdxFine(gl_FragCoord.x)); break;
    case 6: for (int i = 0; i < 64; i++) o = fract(o * 1.7 + c); break;
  }
}
