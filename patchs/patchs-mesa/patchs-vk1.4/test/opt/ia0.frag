#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) out vec4 a; layout(location=1) out vec4 b; layout(location=2) out vec4 c;
void main(){ float x=floor(gl_FragCoord.x)/255.0,y=floor(gl_FragCoord.y)/255.0; a=vec4(x,y,1.0/255.0,1); b=vec4(x,y,2.0/255.0,1); c=vec4(x,y,3.0/255.0,1); }
