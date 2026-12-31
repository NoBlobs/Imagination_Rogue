// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// More values alive than registers, and instructions that use two or three of them. perf-test.c does the same.
layout(set = 0, binding = 0) buffer B { uint v[256]; uvec4 o[256]; };
// all of the indices are constant, so that the array is only variables
#define T(n) t[n] = (v[(id + (n)) & 255] ^ (n)) * (2 * (n) + 1);
#define T8(a) T((a) * 8) T((a) * 8 + 1) T((a) * 8 + 2) T((a) * 8 + 3) T((a) * 8 + 4) T((a) * 8 + 5) T((a) * 8 + 6) T((a) * 8 + 7)
#define T40(a) T8(a) T8(a + 1) T8(a + 2) T8(a + 3) T8(a + 4)
#define U(n) y = y * 3 + (t[n] * t[319 - (n)] ^ t[((n) * 7 + 3) % 320]);
#define U8(a) U((a) * 8) U((a) * 8 + 1) U((a) * 8 + 2) U((a) * 8 + 3) U((a) * 8 + 4) U((a) * 8 + 5) U((a) * 8 + 6) U((a) * 8 + 7)
#define U40(a) U8(a) U8(a + 1) U8(a + 2) U8(a + 3) U8(a + 4)

uvec4 spill(uint id) {
  uint t[320];
  T40(0) T40(5) T40(10) T40(15) T40(20) T40(25) T40(30) T40(35)
  uint y = id;
  U40(0) U40(5) U40(10) U40(15)
  // vectors of them
  return uvec4(t[100], t[203], t[51], y) + uvec4(t[17], t[17], t[300], t[222]) * uvec4(t[250], t[33], t[121], t[10]);
}
