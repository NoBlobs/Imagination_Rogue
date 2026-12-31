// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// Subgroup operations, the same for fragment and compute shaders. Each invocation writes 16 words:
// the subgroup, its number and size, the active ones, and 13 results that the CPU calculates again.
#extension GL_KHR_shader_subgroup_basic : require
#extension GL_KHR_shader_subgroup_vote : require
#extension GL_KHR_shader_subgroup_ballot : require
#extension GL_KHR_shader_subgroup_arithmetic : require
#extension GL_KHR_shader_subgroup_shuffle : require
#extension GL_KHR_shader_subgroup_shuffle_relative : require
#extension GL_KHR_shader_subgroup_clustered : require
#extension GL_KHR_shader_subgroup_quad : require
#extension GL_KHR_shader_subgroup_rotate : require
#ifdef TYPES
#extension GL_EXT_shader_explicit_arithmetic_types : require
#extension GL_EXT_shader_subgroup_extended_types_int8 : require
#extension GL_EXT_shader_subgroup_extended_types_int16 : require
#extension GL_EXT_shader_subgroup_extended_types_int64 : require
#extension GL_EXT_shader_subgroup_extended_types_float16 : require
#endif
#ifdef FRAG
layout(location = 0) out vec4 col;
#ifdef SAMPLE
#define SELF ((uint(gl_FragCoord.y) * 64 + uint(gl_FragCoord.x)) * 4 + gl_SampleID)
#else
#define SELF (uint(gl_FragCoord.y) * 64 + uint(gl_FragCoord.x))
#endif
#else
layout(local_size_x = 128) in;
#define SELF gl_GlobalInvocationID.x
#endif
layout(constant_id = 0) const uint MODE = 0;
layout(constant_id = 1) const uint CONTEXT = 0;
layout(std430, set = 0, binding = 0) buffer O { uint o[]; };
uint val(uint i) { return (i + 1) * 2654435761u; }
uint fb(float f) { return floatBitsToUint(f); }
void body(uint self) {
  uint id = gl_SubgroupInvocationID, v = val(id), w = val(self + 1000), r[13];
  uint act = subgroupBallot(true).x;
  for (int i = 0; i < 13; i++) r[i] = 0;
#ifdef TYPES
  uint64_t l = uint64_t(v) << 32 | (v ^ 0xffff0000u), lw = uint64_t(w) << 32 | ~w;
  uvec2 t = unpack32(subgroupAdd(l));
  r[0] = t.x; r[1] = t.y;
  t = unpack32(subgroupBroadcastFirst(l));
  r[2] = t.x; r[3] = t.y;
  t = unpack32(subgroupMax(l));
  r[4] = t.x; r[5] = t.y;
  t = unpack32(subgroupQuadSwapDiagonal(lw));
  r[6] = t.x; r[7] = t.y;
  r[8] = fb(float(subgroupAdd(float16_t(id))));
  r[9] = uint(subgroupAdd(uint8_t(v))) | uint(subgroupMin(uint16_t(v >> 7))) << 16;
  r[10] = uint(subgroupQuadSwapHorizontal(uint8_t(w))) | uint(uint16_t(subgroupShuffleXor(int16_t(v), 1))) << 16;
  t = unpack32(subgroupShuffleXor(l, 2));
  r[11] = t.x; r[12] = t.y;
#else
  bool c = (v & 0x40000) != 0;
  if (MODE == 0) {
    uvec4 cb = subgroupBallot(c);
    r[0] = uint(subgroupElect());
    r[1] = cb.x;
    r[2] = uint(subgroupAny(c)) | uint(subgroupAll(c)) << 1 | uint(subgroupAllEqual(c)) << 2 |
           uint(subgroupAllEqual(gl_SubgroupSize)) << 3 | uint(subgroupAll(v != 0)) << 4 |
           uint(subgroupAllEqual(v)) << 5 | uint(subgroupInverseBallot(uvec4(0xf0f0f0f0u))) << 6;
    r[3] = subgroupBroadcastFirst(v);
    r[4] = subgroupBroadcast(v, 3);
    r[5] = subgroupShuffle(v, 31 - id);
    r[6] = subgroupShuffleXor(v, 5);
    r[7] = subgroupShuffleUp(v, 1);
    r[8] = subgroupShuffleDown(v, 2);
    r[9] = subgroupRotate(v, 3);
    r[10] = subgroupBallotInclusiveBitCount(cb) | subgroupBallotExclusiveBitCount(cb) << 8 |
            subgroupBallotBitCount(cb) << 16;
    r[11] = uint(subgroupShuffle(c, id ^ 1)) | uint(subgroupBroadcast(c, 2)) << 1;
    r[12] = subgroupClusteredRotate(v, 1, 4);
  } else if (MODE == 1) {
    r[0] = subgroupAdd(v);
    r[1] = subgroupMin(v);
    r[2] = subgroupMax(v);
    r[3] = subgroupMul(v | 1);
    r[4] = subgroupAnd(v | 0xffff);
    r[5] = subgroupOr(v & 0x11111111);
    r[6] = subgroupXor(v);
    r[7] = subgroupInclusiveAdd(v);
    r[8] = subgroupExclusiveAdd(v);
    r[9] = subgroupExclusiveMin(v);
    r[10] = subgroupInclusiveXor(v);
    r[11] = subgroupClusteredAdd(v, 4);
    r[12] = subgroupClusteredMax(v, 8);
  } else if (MODE == 2) {
    float f = float(id) - 7.5;
    r[0] = fb(subgroupAdd(f));
    r[1] = fb(subgroupMin(f));
    r[2] = fb(subgroupMax(-f));
    r[3] = fb(subgroupExclusiveAdd(f));
    r[4] = fb(subgroupInclusiveMul((id & 1) != 0 ? 2.0 : -1.0));
    r[5] = uint(subgroupMin(int(v)));
    r[6] = uint(subgroupMax(int(v)));
    r[7] = uint(subgroupInclusiveMin(int(v)));
    r[8] = uint(subgroupExclusiveMax(int(v)));
    r[9] = fb(subgroupClusteredMin(f, 2));
    r[10] = uint(subgroupOr(c)) | uint(subgroupAnd(c)) << 1 | uint(subgroupXor(c)) << 2;
    r[11] = uint(subgroupClusteredXor(c, 4)) | uint(subgroupInclusiveOr(c)) << 1;
    uvec3 t = subgroupBroadcastFirst(uvec3(v, ~v, v >> 3));
    r[12] = t.x + t.y * 3 + t.z * 5;
  } else {
    r[0] = subgroupQuadBroadcast(w, 0);
    r[1] = subgroupQuadBroadcast(w, 1);
    r[2] = subgroupQuadBroadcast(w, 2);
    r[3] = subgroupQuadBroadcast(w, 3);
    r[4] = subgroupQuadSwapHorizontal(w);
    r[5] = subgroupQuadSwapVertical(w);
    r[6] = subgroupQuadSwapDiagonal(w);
    r[7] = fb(subgroupQuadSwapHorizontal(float(int(w)) * 0.37));
    vec2 t = subgroupQuadSwapDiagonal(vec2(float(self) * 0.125, -float(self)));
    r[8] = fb(t.x);
    r[9] = fb(t.y);
    bool b = (w & 0x80000) != 0;
    r[10] = uint(subgroupQuadSwapHorizontal(b)) | uint(subgroupQuadSwapVertical(b)) << 1 |
            uint(subgroupQuadSwapDiagonal(b)) << 2 | uint(subgroupQuadBroadcast(b, 2)) << 3;
    // the numbers of the quad, only for information
    r[11] = subgroupQuadBroadcast(id, 0) | subgroupQuadBroadcast(id, 1) << 8 |
            subgroupQuadBroadcast(id, 2) << 16 | subgroupQuadBroadcast(id, 3) << 24;
    r[12] = 0;
  }
#endif
  o[self * 16 + 2] = act;
  for (int i = 0; i < 13; i++) o[self * 16 + 3 + i] = r[i];
}
void main() {
  uint self = SELF, id = gl_SubgroupInvocationID;
  // the number of the subgroup. A helper invocation has the position of one that belongs to another subgroup
#ifdef FRAG
  uint first = subgroupMin(gl_HelperInvocation ? ~0u : self + 1);
#else
  uint first = subgroupBroadcastFirst(self + 1);
#endif
  // the quads are never divided
  if (CONTEXT == 0) {
    body(self);
  } else if (CONTEXT == 1) {
    if (((id >> 2) * 5 & 7) > 2) body(self);
  } else {
    for (uint i = 0; i <= (id >> 2) % 3; i++)
      if (i == 1) body(self);
  }
  o[self * 16] = first;
  o[self * 16 + 1] = id | gl_SubgroupSize << 8;
#ifdef FRAG
  col = vec4(1);
#endif
}
