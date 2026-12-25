#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// An operation that gives another result in another order.
layout(location = 0) in vec4 c;
layout(location = 0) out uint o;
layout(set = 0, binding = 0, input_attachment_index = 0) uniform usubpassInput d;
void main() { o = subpassLoad(d).x * 31u + uint(c.x * 255 + 0.5); }
