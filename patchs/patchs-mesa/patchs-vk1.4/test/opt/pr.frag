#version 460
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) flat in uvec4 f; layout(location=1) in vec2 sm; layout(location=0) out uvec4 o; void main(){ o=f; if(gl_FrontFacing) o.y|=1u<<25; if(any(greaterThan(abs(sm),vec2(1.01)))) o.y&=~(1u<<24); }
