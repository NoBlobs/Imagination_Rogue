#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) in flat uint c; layout(location=0) out uvec4 o; layout(push_constant) uniform P { uint mode; };
void main(){ o=uvec4((c+1u)|uint(gl_ViewportIndex)<<8|uint(gl_Layer)<<16|(mode==3u?uint(gl_FragCoord.z*100.0+0.5)<<24:0u)); }
