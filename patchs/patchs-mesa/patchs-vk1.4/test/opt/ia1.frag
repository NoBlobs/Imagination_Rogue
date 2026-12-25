#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_EXT_nonuniform_qualifier : require
layout(input_attachment_index=0,set=0,binding=0) uniform subpassInput ia[3]; layout(location=0) out vec4 o; layout(push_constant) uniform P { uint e[4]; uint mode; };
void main(){ uvec2 x=uvec2(gl_FragCoord.xy); o=mode==0u?subpassLoad(ia[nonuniformEXT((x.x+x.y)%3u)]):subpassLoad(ia[e[0]]); }
