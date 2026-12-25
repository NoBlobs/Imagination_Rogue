#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) in vec4 at; layout(location=0) flat out vec4 v; layout(location=1) flat out int id;
void main(){ int k=gl_VertexIndex; v=at; id=k/3; gl_Position=vec4(k%3==1?1:-1,k%3==2?1:-1,0,1); }
