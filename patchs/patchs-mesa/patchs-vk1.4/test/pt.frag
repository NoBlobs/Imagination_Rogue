#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) flat in int id; layout(location=0) out vec4 c; layout(std430,binding=0) buffer O { uint o[]; };
void main(){ atomicAdd(o[id],1); c=vec4(1); }
