#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_EXT_nonuniform_qualifier : require
layout(set=0,binding=0) uniform sampler2D t[]; layout(push_constant) uniform P { uint e[4]; uint mode; }; layout(location=0) in vec4 c; layout(location=1) in vec2 uv; layout(location=0) out vec4 o;
void main(){ uvec2 x=uvec2(gl_FragCoord.xy); if(mode==0u) o=texture(t[nonuniformEXT(e[((x.x>>1)+(x.y>>1)*3u)&3u])],uv); else if(mode==1u) o=c; else o=textureLod(t[nonuniformEXT(e[(x.x+x.y*3u)&3u])],uv,1.0); }
