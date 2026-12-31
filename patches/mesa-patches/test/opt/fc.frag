#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) flat in uvec2 f; layout(location=1) in float t; layout(location=2) flat in float g; layout(location=0) out uvec4 o; void main(){ o=uvec4(f,floatBitsToUint(g),t>0.99&&t<1.01?1:2); }
