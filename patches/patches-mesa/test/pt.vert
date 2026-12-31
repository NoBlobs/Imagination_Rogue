#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) flat out int id;
void main(){ id=gl_VertexIndex; gl_Position=vec4(0,0,0,1); gl_PointSize=1; }
