#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
#extension GL_ARB_sparse_texture_clamp : require
layout(set=0,binding=0) uniform sampler2D t; layout(push_constant) uniform P { float scale, ml, bias; int mode; }; layout(location=0) out vec4 o;
void main(){ vec2 u=gl_FragCoord.xy/64.0*scale; vec2 dx=vec2(scale/64.0,0),dy=vec2(0,scale/64.0); o.x=mode==0?textureClampARB(t,u,ml).x:mode==1?textureClampARB(t,u,ml,bias).x:mode==2?textureGradClampARB(t,u,dx,dy,ml).x:textureClampARB(t,vec2(0.3),ml).x; o.y=mode==0?texture(t,u).x:0; o.zw=vec2(0); }
