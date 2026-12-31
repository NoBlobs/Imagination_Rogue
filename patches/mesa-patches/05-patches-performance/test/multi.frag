#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location = 0) flat in uvec4 c;
layout(location = 0) out uvec4 o;
void main() { o = c; }
