#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// A colour for a format of integers, which can't have the average of the samples.
layout(location = 0) in vec4 c;
layout(location = 0) out uint o;
void main() { o = packUnorm4x8(c); }
