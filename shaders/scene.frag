#version 450
#extension GL_ARB_separate_shader_objects : enable

/*
   scene.frag
*/

/*
Index of this file:
// [SECTION] includes
// [SECTION] input & output
// [SECTION] bind groups
// [SECTION] helpers
// [SECTION] entry
*/

//-----------------------------------------------------------------------------
// [SECTION] includes
//-----------------------------------------------------------------------------

#include "pl_math.glsl"
#include "sky_interop.inc"

//-----------------------------------------------------------------------------
// [SECTION] input & output
//-----------------------------------------------------------------------------

// input
layout(location = 0) in struct plShaderIn {
    vec3 tPosition;
    vec3 tNormal;
} tShaderIn;

// output
layout(location = 0) out vec4 outColor;

//-----------------------------------------------------------------------------
// [SECTION] bind groups
//-----------------------------------------------------------------------------

// bind group 0 (global)
layout(set = 0, binding = 0) readonly uniform _plAtmosphereSettings { plAtmosphereSettings tData; } tAtmosphereSettings;
layout(set = 0, binding = 1)  uniform sampler tSamplerLinearClamp;
layout(set = 0, binding = 2)  uniform sampler tSamplerNearestClamp;

// bind group 1
layout(set = 1, binding = 0) uniform texture3D aerialPerspectiveLut;
layout(set = 1, binding = 1) uniform texture2D tShadowMap;

layout(set = 3, binding = 0) uniform PL_DYNAMIC_DATA
{
    mat4 tMVP;
} tDynamicData;

//-----------------------------------------------------------------------------
// [SECTION] helpers
//-----------------------------------------------------------------------------

float
textureProj(vec4 shadowCoord, vec2 offset)
{
	float shadow = 1.0;
    vec2 comp2 = shadowCoord.st + offset;

	if ( shadowCoord.z > -1.0 && shadowCoord.z < 1.0 )
    {
		float dist = texture(sampler2D(tShadowMap, tSamplerLinearClamp), comp2).r;
		if (shadowCoord.w > 0 && dist > shadowCoord.z)
        {
			shadow = 0.0; // ambient
		}
	}
	return shadow;
}

float hash12(vec2 p)
{
    vec3 p3  = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float
filterPCF(vec4 sc, vec2 offset)
{
    ivec2 texDim = textureSize(sampler2D(tShadowMap, tSamplerLinearClamp), 0).xy;
    vec2 texelSize = 1.0 / vec2(texDim);
    int range = 3;
    float shadowSum = 0.0;
    float weightSum = 0.0;

    for (int x = -range; x <= range; x++)
    {
        for (int y = -range; y <= range; y++)
        {
            // Texel-centered PCF offset

            vec2 jitter = (hash12(gl_FragCoord.xy + vec2(x, y)) - 0.5) * texelSize;

            vec2 pcfOffset = (vec2(x, y) + 0.5) * texelSize + jitter;

            // ----- tent (pyramid) weights -----
            float wx = 1.0 - abs(float(x)) / (float(range) + 1.0);
            float wy = 1.0 - abs(float(y)) / (float(range) + 1.0);
            float w  = wx * wy;
            // --------------------------------------

            shadowSum += w * textureProj(sc, offset + pcfOffset);
            weightSum += w;
        }
    }
    return shadowSum / weightSum;
}

//-----------------------------------------------------------------------------
// [SECTION] entry
//-----------------------------------------------------------------------------

void main()
{
    vec3 shadingNormal = normalize(tShaderIn.tNormal);
    vec3 sunlightColor = tAtmosphereSettings.tData.tSunColorRadius.rgb;
    vec3 ambient = vec3(0.0);
    vec4 shadowCoord = biasMat * tAtmosphereSettings.tData.tShadowViewProj * vec4(tShaderIn.tPosition, 1.0);
    float shadow = filterPCF(shadowCoord, vec2(0));
    vec3 cameraPos = tAtmosphereSettings.tData.tCameraPos.xyz;
    vec3 w_o = normalize(cameraPos - tShaderIn.tPosition);
    vec3 w_i = -normalize(tAtmosphereSettings.tData.tSunDirection.xyz);
    vec3 w_h = normalize(w_i + w_o);
    vec3 surfaceColor = vec3(0.5, 0.5, 0.5) * (max(0.0, dot(shadingNormal, w_i)) * sunlightColor + ambient);
    surfaceColor += sunlightColor * ( 0.1 * pow(max(0.0, dot(shadingNormal, w_h)), 6.0));
    outColor.rgb = shadow * surfaceColor;
    outColor.a = 1.0;
}

