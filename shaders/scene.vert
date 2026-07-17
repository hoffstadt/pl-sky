#version 450
#extension GL_ARB_separate_shader_objects : enable

/*
   scene.vert
*/

/*
Index of this file:
// [SECTION] includes
// [SECTION] input & output
// [SECTION] bind groups
// [SECTION] entry
*/

//-----------------------------------------------------------------------------
// [SECTION] includes
//-----------------------------------------------------------------------------

#include "sky_interop.inc"

//-----------------------------------------------------------------------------
// [SECTION] input & output
//-----------------------------------------------------------------------------

// input
layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;

// output
layout(location = 0) out struct plShaderOut {
    vec3 tPosition;
    vec3 tNormal;
} tShaderOut;

//-----------------------------------------------------------------------------
// [SECTION] bind groups
//-----------------------------------------------------------------------------

layout(set = 3, binding = 0) uniform PL_DYNAMIC_DATA
{
    mat4 tMVP;
} tDynamicData;

//-----------------------------------------------------------------------------
// [SECTION] entry
//-----------------------------------------------------------------------------

void main() 
{
    tShaderOut.tNormal = inNormal;
    tShaderOut.tPosition = inPos;

    gl_Position = tDynamicData.tMVP * vec4(inPos, 1.0);
}