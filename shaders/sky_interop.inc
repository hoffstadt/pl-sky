#ifndef SKY_INTEROP_INC
#define SKY_INTEROP_INC

/*
   sky_interop.inc
*/

/*
Index of this file:
// [SECTION] includes
// [SECTION] structs
*/

//-----------------------------------------------------------------------------
// [SECTION] includes
//-----------------------------------------------------------------------------

#include "pl_shader_interop.h"

//-----------------------------------------------------------------------------
// [SECTION] structs
//-----------------------------------------------------------------------------

PL_BEGIN_STRUCT(plAtmosphereSettings)

    vec3 scatteringRayleighGround;
    float planetRadius;

    vec3 extinctionRayleighGround;
    float atmosphereHeight;

    vec3 ozoneExtinction;
    float scatteringMieGround;

    float extinctionMieGround;
    float mieScatteringExponent; // used in mie phase function
    float g_time;
    int bMultiScatter;

    vec4 tSunColorRadius;
    vec4 tSunDirection;
    vec4 tCameraPos;

    // x = maximum aerial distance in atmosphere units
    // y = depth exponent
    // z = world-to-atmosphere scale
    // w = sun intensity
    vec4 tAerialInfo;

    mat4 tCameraProjectionInv;
    mat4 tInvViewMatNoTranslation;
    mat4 tShadowViewProj;
    mat4 tCameraViewInv;

PL_END_STRUCT(plAtmosphereSettings)

#endif // SKY_INTEROP_INC