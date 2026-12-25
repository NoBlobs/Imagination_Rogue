#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// The fragment shaders of the link test. V chooses the inputs, the outputs and what else happens.
#if V == 8 || V == 9
layout(early_fragment_tests) in;
#endif
#if V == 1  // the inputs of the vertex shader that packs them
layout(location = 0, component = 0) flat in vec2 i0;
layout(location = 0, component = 2) flat in vec2 i0b;
layout(location = 1) noperspective in vec4 i1;
layout(location = 2, component = 1) in vec3 i2;
layout(location = 4, component = 3) in float i4;
#define X vec4(i0 + i1.xy, i0b.x + i2.z, i4 + i2.x) * 0.5
#elif V == 2  // some of them, and some components
layout(location = 4) in float i4;
layout(location = 1) flat in vec2 i1;
#define X vec4(i1, i4, 1 - i4)
#elif V == 3  // only what isn't a varying
#define X vec4(gl_FragCoord.xy / 64, gl_FragCoord.z, gl_FrontFacing ? 1 : 0)
#elif V == 4  // at the samples
layout(location = 0) sample in vec4 i0;
layout(location = 2) noperspective centroid in vec2 i2;
#define X vec4(i0.xy, i2)
#elif V == 5  // other qualifiers than the ones of the vertex shader
layout(location = 0) flat in vec4 i0;
layout(location = 1) in vec3 i1;
layout(location = 2) flat in vec2 i2;
#define X vec4(i0.xy + i2, i1.xy) * 0.5
#elif V == 13  // arrays and matrices
layout(location = 0) in mat3x2 m;
layout(location = 4) flat in vec3 arr[3];
layout(location = 8) in S { float x; noperspective vec3 y; } st;
#define X (vec4(m * vec3(1, 0.5, 0.25), st.x, st.y.z) + arr[int(gl_FragCoord.x) % 3].xyzz) * 0.5
#else
layout(location = 0) in vec4 i0;
layout(location = 1) flat in vec3 i1;
layout(location = 2) noperspective in vec2 i2;
layout(location = 4) in float i4;
#define X mix(i0, vec4(i1.xy, i2), i4)
#endif

#if V == 6  // blending with two sources
layout(location = 0, index = 0) out vec4 o0;
layout(location = 0, index = 1) out vec4 o1;
#elif V == 7  // not all of the components, nor all of the attachments
layout(location = 0) out vec2 o0;
layout(location = 2) out float o2;
#elif V != 10
layout(location = 0) out vec4 o0;
layout(location = 1) out vec4 o1;
layout(location = 2) out vec4 o2;
#endif
#if V == 11
layout(depth_any) out float gl_FragDepth;
#endif
layout(push_constant) uniform P { vec4 k; };
layout(set = 0, binding = 0) buffer B { vec4 tab[16]; };

#if V == 14  // more values than registers
// nothing here makes a difference in the rounding of the varyings larger
#define T(n) t[n] = x * (n * 0.01 + 0.37) + tab[n & 15];
#define U(n) y = y * 0.4 + t[n] * t[n].wxyz * 0.3;
#define R(F, n) F(n) F(n + 1) F(n + 2) F(n + 3) F(n + 4) F(n + 5) F(n + 6) F(n + 7)
#define ALL(F) R(F, 0) R(F, 8) R(F, 16) R(F, 24) R(F, 32) R(F, 40) R(F, 48) R(F, 56) R(F, 64) R(F, 72)
#endif

void main() {
  vec4 x = X;
#if V == 6
  o0 = x;
  o1 = x.wzyx;
#elif V == 7
  o0 = x.xy;
  o2 = x.z;
#elif V == 10
  if (x.x < 0.3) discard;
#else
  o0 = x;
  o1 = x.yzwx;
  o2 = vec4(1 - x.xyz, x.w);
#endif
#if V == 8
  if (fract(x.y * 5) < 0.4) discard;
#elif V == 11
  gl_FragDepth = x.z;
  if (x.w < 0.1) discard;
#elif V == 12  // branches, a buffer and derivatives
  for (int i = 0; i < 16; i++) {
    if (tab[i].x < x.x) continue;
    o0 += tab[i] * k.y;
    if (o0.x > 1) break;
  }
  o1 = fwidth(x) * 4;
#elif V == 14
  vec4 t[80];
  ALL(T)
  vec4 y = x;
  ALL(U)
  o1 = y;
#endif
}
