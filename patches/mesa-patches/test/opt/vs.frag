#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(push_constant) uniform P { int slot; }; layout(std430,set=0,binding=0) buffer O { uint o[]; };
void main(){ atomicAdd(o[slot],uint(bitCount(gl_SampleMaskIn[0]))); atomicAdd(o[16+slot],1u); }
