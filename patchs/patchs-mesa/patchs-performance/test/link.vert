#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// The vertex shaders of the link test. V chooses the outputs and which components of the attributes
// are used.
layout(location = 0) in vec2 pos;
#if V == 5  // arrays and matrices
layout(location = 2) in vec4 ab[2];
#define a ab[0]
#define b ab[gl_VertexIndex % 2]
#else
layout(location = 2) in vec4 a;
layout(location = 3) in vec4 b;
#endif
layout(location = 5) in vec4 d;
layout(push_constant) uniform P { vec4 k; };
layout(set = 0, binding = 0) buffer B { vec4 tab[16]; };
out gl_PerVertex {
  vec4 gl_Position;
  float gl_PointSize;
#if V == 4
  float gl_ClipDistance[5];
#endif
};

#if V == 0  // one of each interpolation
layout(location = 0) out vec4 o0;
layout(location = 1) flat out vec3 o1;
layout(location = 2) noperspective out vec2 o2;
layout(location = 4) out float o4;
#elif V == 1  // out of order, and packed in components
layout(location = 0, component = 0) flat out vec2 o0;
layout(location = 0, component = 2) flat out vec2 o0b;
layout(location = 1) noperspective out vec4 o1;
layout(location = 2, component = 1) out vec3 o2;
layout(location = 4, component = 3) out float o4;
#elif V == 2  // too many
layout(location = 0) out vec4 o0;
layout(location = 1) flat out vec3 o1;
layout(location = 2) noperspective out vec2 o2;
layout(location = 4) out float o4;
layout(location = 5) out vec4 more[8];
layout(location = 14) flat out ivec4 mi;
#elif V == 3  // the values come from a loop with a buffer
layout(location = 0) out vec4 o0;
layout(location = 1) flat out vec3 o1;
layout(location = 2) noperspective out vec2 o2;
layout(location = 4) out float o4;
#elif V == 4  // clip distances
layout(location = 0) out vec4 o0;
layout(location = 1) flat out vec3 o1;
layout(location = 2) noperspective out vec2 o2;
layout(location = 4) out float o4;
#elif V == 5
layout(location = 0) out mat3x2 m;
layout(location = 4) flat out vec3 arr[3];
layout(location = 8) out S { float x; noperspective vec3 y; } st;
#endif

vec4 c(vec4 v) { return clamp(abs(v), 0, 1); }

void main() {
  float w = 1 + 0.5 * float(gl_VertexIndex % 3);  // so that the perspective matters
  gl_Position = vec4(pos, k.x + 0.05 * float(gl_VertexIndex / 3 % 8), 1) * w;
  gl_PointSize = 5;
#if V == 0
  o0 = c(a);
  o1 = c(b).xyz;
  o2 = c(d).xy;
  o4 = c(d).w;
#elif V == 1
  o0 = c(b).xy;
  o0b = c(b).zz;
  o1 = c(a).wzyx;
  o2 = c(d).yyy * vec3(1, 0.5, 0.25);
  o4 = c(d).x;
#elif V == 2
  o0 = c(a);
  o1 = c(b).zyx;
  o2 = c(d).yx;
  o4 = c(d).z;
  for (int i = 0; i < 8; i++) more[i] = c(a * (i + 1));
  mi = ivec4(gl_VertexIndex);
#elif V == 3
  vec4 s = vec4(0);
  for (int i = 0; i <= gl_VertexIndex % 7; i++) s += tab[(i + gl_InstanceIndex) & 15] * k.y;
  o0 = c(s + c(a) * 0.5);
  o1 = c(s).wzy;
  o2 = c(b).xw;
  o4 = c(s).x;
#elif V == 4
  o0 = c(a).yxzw;
  o1 = c(b).yyy;
  o2 = c(d).wz;
  o4 = c(a).x;
#elif V == 5
  m = mat3x2(c(a).xy, c(b).zw, c(d).xy);
  for (int i = 0; i < 3; i++) arr[(i + gl_VertexIndex) % 3] = c(b).xyz * (i + 1) / 3;
  st.x = c(d).z;
  st.y = c(a).yzw;
#endif
#if V == 4
  for (int i = 0; i < 5; i++) gl_ClipDistance[i] = 0.9 + 0.1 * i - pos.x * (i % 2 * 2 - 1);
#endif
}
