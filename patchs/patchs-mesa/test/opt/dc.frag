#version 450
// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
layout(location=0) in flat uint c; layout(location=0) out uvec4 o; void main(){ o=uvec4(c); }
