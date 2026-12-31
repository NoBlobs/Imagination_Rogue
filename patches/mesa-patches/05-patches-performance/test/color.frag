#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location = 0) in vec4 c;
layout(location = 0) out vec4 o;
layout(constant_id = 0) const float scale = 1;
void main() { o = c * scale; }
