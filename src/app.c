/*
     - demonstrates loading APIs
     - demonstrates loading extensions
     - demonstrates hot reloading
     - demonstrates starter extension
     - demonstrates bind groups
     - demonstrates textures, bind groups
     - demonstrates compute shaders
*/

/*
Index of this file:
// [SECTION] includes
// [SECTION] structs
// [SECTION] apis
// [SECTION] pl_app_load
// [SECTION] pl_app_shutdown
// [SECTION] pl_app_resize
// [SECTION] pl_app_update
*/

//-----------------------------------------------------------------------------
// [SECTION] includes
//-----------------------------------------------------------------------------

#include <stdio.h>
#include "pl.h"
#include "pl_ds.h"
#include "pl_memory.h"
#define PL_MATH_INCLUDE_FUNCTIONS
#include "pl_math.h"
#include "pl_stl.h"

// extensions
#include "pl_log_ext.h"
#include "pl_platform_ext.h"
#include "pl_graphics_ext.h"
#include "pl_image_ext.h"
#include "pl_shader_ext.h"
#include "pl_starter_ext.h"
#include "pl_draw_ext.h"
#include "pl_ui_ext.h"
#include "pl_camera_ext.h"

// shader interop
#include "sky_interop.inc"

//-----------------------------------------------------------------------------
// [SECTION] structs
//-----------------------------------------------------------------------------

typedef struct _plAppData
{
    // window
    plWindow* ptWindow;

    // compute shaders
    plComputeShaderHandle tTransmissionLutShader;
    plComputeShaderHandle tMultiscatterShader;
    plComputeShaderHandle tSkyViewLutShader;
    plComputeShaderHandle tAerialLutShader;
    plComputeShaderHandle tPostProcessShader;

    // shaders
    plShaderHandle tSkyShader;
    plShaderHandle tSceneShader;
    plShaderHandle tShadowShader;
    
    // textures
    plTextureHandle atTransmissionLut[PL_MAX_FRAMES_IN_FLIGHT];
    plTextureHandle atMultiscatterLut[PL_MAX_FRAMES_IN_FLIGHT];
    plTextureHandle atAerialLut[PL_MAX_FRAMES_IN_FLIGHT];
    plTextureHandle atSkyLut[PL_MAX_FRAMES_IN_FLIGHT];
    plTextureHandle atShadowMap[PL_MAX_FRAMES_IN_FLIGHT];

    // samplers
    plSamplerHandle tSamplerLinearClamp;
    plSamplerHandle tSamplerNearestClamp;

    // texture draw handles
    plBindGroupHandle atTransmissionLutHandle[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle atMultiscatterLutHandle[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle atSkyLutHandle[PL_MAX_FRAMES_IN_FLIGHT];

    // bind groups
    plBindGroupHandle       atGlobalBindGroup[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle       atTransmissionBG1[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle       atMultiscatterBG1[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle       atSkyLutBG1[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle       atSkyBG1[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle       atAerialBG1[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle       atSceneBG1[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle       atPostBG1[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupLayoutHandle tGlobalBindGroupLayout;
    plBindGroupLayoutHandle tTransmissionBGLayout1;
    plBindGroupLayoutHandle tMultiscatterBG1Layout;
    plBindGroupLayoutHandle tSkyLutBG1Layout;
    plBindGroupLayoutHandle tSkyBG1Layout;
    plBindGroupLayoutHandle tAerialBG1Layout;
    plBindGroupLayoutHandle tSceneBG1Layout;
    plBindGroupLayoutHandle tPostBG1Layout;

    // buffers
    plBufferHandle atAtmosphereSettingBuffer[PL_MAX_FRAMES_IN_FLIGHT];
    plBufferHandle tVertexBuffer;

    // bind pool
    plBindGroupPool* ptBindGroupPool;

    // misc.
    plDynamicDataBlock tCurrentDynamicBufferBlock;

    // offscreen rendering
    bool               bResize;
    plVec2             tOffscreenSize;
    plTextureHandle    atColorTexture[PL_MAX_FRAMES_IN_FLIGHT];
    plBindGroupHandle  atColorTextureBg[PL_MAX_FRAMES_IN_FLIGHT];
    plTextureHandle    atDepthTexture[PL_MAX_FRAMES_IN_FLIGHT];

    // scene stuff
    plCamera tCamera;
    plCamera tShadowCamera;
    plDrawList3D* pt3dDrawlist;
    plAtmosphereSettings tAtmosphereSettings;
    uint32_t uVertexCount;

    plTempAllocator tTempAllocator;

    // options
    bool bShowLuts;
    bool bShowSky;
    bool bShowTerrain;
    bool bShadows;

    plVec2 tShadowMapResolution;
    plVec2 tTransmissionLutResolution;
    plVec2 tMultiscatterLutResolution;
    plVec2 tSkyLutResolution;
    plVec3 tAerialLutResolution;
} plAppData;

//-----------------------------------------------------------------------------
// [SECTION] apis
//-----------------------------------------------------------------------------

const plIOI*       gptIO      = NULL;
const plWindowI*   gptWindows = NULL;
const plGraphicsI* gptGfx     = NULL;
const plImageI*    gptImage   = NULL;
const plShaderI*   gptShader  = NULL;
const plFileI*     gptFile    = NULL;
const plStarterI*  gptStarter = NULL;
const plDrawI*     gptDraw    = NULL;
const plUiI*       gptUI      = NULL;
const plCameraI*   gptCamera  = NULL;

//-----------------------------------------------------------------------------
// [SECTION] helpers
//-----------------------------------------------------------------------------

// setup helpers
void pl__create_bind_group_layouts(plAppData*);
void pl__create_bind_groups(plAppData*);
void pl__update_bind_groups(plAppData*);
void pl__create_luts(plAppData*);
void pl__create_shadow_map(plAppData*);
void pl__create_samplers(plAppData*);

void pl__create_offscreen_resources(plAppData*);
void pl__update_shaders            (plAppData*);
void pl__update_luts               (plAppData*);
void pl__load_apis                 (plApiRegistryI*);

//-----------------------------------------------------------------------------
// [SECTION] pl_app_load
//-----------------------------------------------------------------------------

PL_EXPORT void*
pl_app_load(plApiRegistryI* ptApiRegistry, plAppData* ptAppData)
{
    // NOTE: on first load, "pAppData" will be NULL but on reloads
    //       it will be the value returned from this function

    // if "ptAppData" is a valid pointer, then this function is being called
    // during a hot reload.
    if(ptAppData)
    {
        // re-retrieve the apis since we are now in
        // a different dll/so
        pl__load_apis(ptApiRegistry);
        return ptAppData;
    }

    // this path is taken only during first load, so we
    // allocate app memory here
    ptAppData = malloc(sizeof(plAppData));
    memset(ptAppData, 0, sizeof(plAppData));

    ptAppData->bShowSky = true;
    ptAppData->bShowTerrain = true;
    ptAppData->bShadows = true;
    
    ptAppData->tShadowMapResolution = (plVec2){1024.0f, 1024.0f};
    ptAppData->tTransmissionLutResolution = (plVec2){256.0f, 256.0f};
    ptAppData->tMultiscatterLutResolution = (plVec2){64.0f, 64.0f};
    ptAppData->tSkyLutResolution = (plVec2){200.0f, 100.0f};
    ptAppData->tAerialLutResolution = (plVec3){128.0f, 128.0f, 32.0f};

    ptAppData->tAtmosphereSettings.tSunDirection = (plVec4){0.0f, -1.0f, 0.0f, 0.001f};
	ptAppData->tAtmosphereSettings.atmosphereHeight = 100.0f;
	ptAppData->tAtmosphereSettings.bMultiScatter = 1;
	ptAppData->tAtmosphereSettings.planetRadius = 6371.0f;
    ptAppData->tAtmosphereSettings.scatteringRayleighGround.x = 0.0058f;
    ptAppData->tAtmosphereSettings.scatteringRayleighGround.y = 0.0135f;
    ptAppData->tAtmosphereSettings.scatteringRayleighGround.z = 0.0331f;
    ptAppData->tAtmosphereSettings.extinctionRayleighGround.x = 0.0058f;
    ptAppData->tAtmosphereSettings.extinctionRayleighGround.y = 0.0135f;
    ptAppData->tAtmosphereSettings.extinctionRayleighGround.z = 0.0331f;
    ptAppData->tAtmosphereSettings.ozoneExtinction.x = 0.00065f;
    ptAppData->tAtmosphereSettings.ozoneExtinction.y = 0.00188f;
    ptAppData->tAtmosphereSettings.ozoneExtinction.z = 0.00008f;
    ptAppData->tAtmosphereSettings.scatteringMieGround = 0.006f;
    ptAppData->tAtmosphereSettings.extinctionMieGround = 0.00666f;
    ptAppData->tAtmosphereSettings.mieScatteringExponent = 0.76f;
    ptAppData->tAtmosphereSettings.tAerialInfo.x = 10.0f; // km
    ptAppData->tAtmosphereSettings.tAerialInfo.y = 2.0f; // quadratic depth distribution
    ptAppData->tAtmosphereSettings.tAerialInfo.z = 8.0f; // samples per slice
    ptAppData->tAtmosphereSettings.tAerialInfo.w = 3.0f; // sun intensity
    ptAppData->tAtmosphereSettings.tSunColorRadius = (plVec4){1.0f, 0.95f, 0.85f, 0.00465f};
    

    // retrieve extension registry
    const plExtensionRegistryI* ptExtensionRegistry = pl_get_api_latest(ptApiRegistry, plExtensionRegistryI);

    // load extensions
    ptExtensionRegistry->load("pl_unity_ext", NULL, NULL, true);
    ptExtensionRegistry->load("pl_platform_ext", "pl_load_platform_ext", "pl_unload_platform_ext", false);
    
    // load required apis
    pl__load_apis(ptApiRegistry);

    // use window API to create a window
    plWindowDesc tWindowDesc = {
        .pcTitle = "plSky",
        .iXPos   = 200,
        .iYPos   = 200,
        .uWidth  = 600,
        .uHeight = 600,
    };
    gptWindows->create(tWindowDesc, &ptAppData->ptWindow);
    gptWindows->show(ptAppData->ptWindow);
    ptAppData->tOffscreenSize = (plVec2){600.0f, 600.0f};

    plStarterInit tStarterInit = {
        .eFlags   = PL_STARTER_FLAGS_ALL_EXTENSIONS,
        .ptWindow = ptAppData->ptWindow
    };

    // from a graphics standpoint, the starter extension is handling device, swapchain, renderpass
    // etc. which we will get to in later examples
    gptStarter->initialize(tStarterInit);

    plDevice* ptDevice = gptStarter->get_device();

    // give starter extension chance to do its work now that we
    // setup the shader extension
    gptStarter->finalize();

    //~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~buffers~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

    size_t szFileSize = 0;
    gptFile->binary_read("../assets/terrain.stl", &szFileSize, NULL);
    uint8_t* pcBuffer = malloc(szFileSize + 1);
    memset(pcBuffer, 0, szFileSize + 1);
    gptFile->binary_read("../assets/terrain.stl", &szFileSize, pcBuffer);

    plStlInfo tInfo = {0};
    pl_load_stl((const char*)pcBuffer, szFileSize, NULL, NULL, NULL, &tInfo);
    ptAppData->uVertexCount = (uint32_t)tInfo.szPositionStreamSize / 3;

    plVec3* ptPositions = malloc(ptAppData->uVertexCount * sizeof(plVec3));
    plVec3* ptNormals = malloc(ptAppData->uVertexCount * sizeof(plVec3));
    float* pfVertexBuffer = malloc((ptAppData->uVertexCount) * sizeof(plVec3) * 2);

    pl_load_stl((const char*)pcBuffer, szFileSize, (float*)ptPositions, (float*)ptNormals, NULL, &tInfo);
    free(pcBuffer);

    for(uint32_t i = 0; i < ptAppData->uVertexCount; i++)
    {
        pfVertexBuffer[i * 6 + 0] = ptPositions[i].x;
        pfVertexBuffer[i * 6 + 1] = ptPositions[i].y;
        pfVertexBuffer[i * 6 + 2] = ptPositions[i].z;
        pfVertexBuffer[i * 6 + 3] = ptNormals[i].x;
        pfVertexBuffer[i * 6 + 4] = ptNormals[i].y;
        pfVertexBuffer[i * 6 + 5] = ptNormals[i].z;
    }
    free(ptPositions);
    free(ptNormals);
    

    // create vertex buffer
    const plBufferDesc tVertexBufferDesc = {
        .eUsage      = PL_BUFFER_USAGE_VERTEX | PL_BUFFER_USAGE_TRANSFER,
        .szByteSize  = ptAppData->uVertexCount * sizeof(plVec3) * 2,
        .pcDebugName = "vertex buffer"
    };
    gptStarter->create_buffer(&tVertexBufferDesc, pfVertexBuffer, &ptAppData->tVertexBuffer);
    free(pfVertexBuffer);

    for(uint32_t i = 0; i < gptGfx->get_frames_in_flight(); i++)
    {
        gptStarter->get_staging_buffer(sizeof(plAtmosphereSettings), &ptAppData->atAtmosphereSettingBuffer[i], "atmosphere settings");
    }

    // create bind group pool
    const plBindGroupPoolDesc tBindGroupPoolDesc = {
        .eFlags                   = PL_BIND_GROUP_POOL_FLAGS_INDIVIDUAL_RESET,
        .szUniformBufferBindings  = 10,
        .szStorageTextureBindings = 100,
        .szSamplerBindings        = 2,
        .szSampledTextureBindings = 100
    };
    ptAppData->ptBindGroupPool = gptGfx->create_bind_group_pool(ptDevice, &tBindGroupPoolDesc);

    pl__create_bind_group_layouts(ptAppData);
    pl__create_bind_groups(ptAppData);
    pl__create_offscreen_resources(ptAppData);
    pl__create_luts(ptAppData);
    pl__create_shadow_map(ptAppData);
    pl__create_samplers(ptAppData);
    pl__update_bind_groups(ptAppData);
    pl__update_shaders(ptAppData);

    // create camera
    gptCamera->init(&ptAppData->tCamera);
    plCameraPerspectiveDesc tCameraDesc = {
        .fNearZ       = 0.01f,
        .fFarZ        = 10000.0f,
        .fYFov        = PL_PI_3,
        .fAspectRatio = 1.0f,
        .eDepthMode   = PL_CAMERA_DEPTH_MODE_REVERSE_Z
    };
    gptCamera->set_perspective(&ptAppData->tCamera, &tCameraDesc);
    gptCamera->set_position(&ptAppData->tCamera, (plVec3d){101.422f, 1039.323f, -1991.962f});
    gptCamera->set_euler(&ptAppData->tCamera, -0.1f, -0.09f, 0.0f);
    gptCamera->update(&ptAppData->tCamera);

    gptCamera->init(&ptAppData->tShadowCamera);
    plCameraOrthographicDesc tShadowCameraDesc = {
        .fNearZ       = -5000.0f,
        .fFarZ        = 5000.0f,
        .fWidth       = 10000.0f,
        .fHeight      = 10000.0f,
        .eDepthMode   = PL_CAMERA_DEPTH_MODE_REVERSE_Z
    };
    gptCamera->set_orthographic(&ptAppData->tShadowCamera, &tShadowCameraDesc);
    gptCamera->set_euler(&ptAppData->tShadowCamera, -0.237f, PL_PI,  0.0f);
    gptCamera->update(&ptAppData->tShadowCamera);

    ptAppData->pt3dDrawlist = gptDraw->request_3d_drawlist();
    return ptAppData;
}

//-----------------------------------------------------------------------------
// [SECTION] pl_app_shutdown
//-----------------------------------------------------------------------------

PL_EXPORT void
pl_app_shutdown(plAppData* ptAppData)
{
    plDevice* ptDevice = gptStarter->get_device();

    // ensure the GPU is done with our resources
    gptGfx->flush_device(ptDevice);

    // cleanup our resources
    // gptGfx->destroy_texture(ptDevice, ptAppData->tTransmissionLut);
    // gptGfx->destroy_texture(ptDevice, ptAppData->tDepthTexture);
    // gptGfx->destroy_texture(ptDevice, ptAppData->tColorTexture);
    gptGfx->cleanup_bind_group_pool(ptAppData->ptBindGroupPool);

    gptStarter->cleanup();
    gptWindows->destroy(ptAppData->ptWindow);
    free(ptAppData);
}

//-----------------------------------------------------------------------------
// [SECTION] pl_app_resize
//-----------------------------------------------------------------------------

PL_EXPORT void
pl_app_resize(plWindow* ptWindow, plAppData* ptAppData)
{
    gptStarter->resize();

    // NOTE: you could recreate the offscreen resources here but we prefer
    //       not to do that since you could get several resize calls before
    //       you actually get a chance to render again, so we defer until the
    //       update.
    ptAppData->bResize = true;

    plIO* ptIO = gptIO->get_io();
    gptCamera->set_viewport(&ptAppData->tCamera, ptIO->tMainViewportSize.x, ptIO->tMainViewportSize.y);
}

//-----------------------------------------------------------------------------
// [SECTION] pl_app_update
//-----------------------------------------------------------------------------

PL_EXPORT void
pl_app_update(plAppData* ptAppData)
{
    if(!gptStarter->begin_frame())
        return;

    plDevice* ptDevice = gptStarter->get_device();
    ptAppData->tCurrentDynamicBufferBlock = gptGfx->allocate_dynamic_data_block(ptDevice);

    // for convience
    plIO* ptIO = gptIO->get_io();
    plDrawLayer2D* ptLayer = gptStarter->get_background_layer();
    plDrawLayer2D* ptFGLayer = gptStarter->get_foreground_layer();

    if(ptAppData->bResize)
    {
        ptAppData->tOffscreenSize.x = ptIO->tMainViewportSize.x;
        ptAppData->tOffscreenSize.y = ptIO->tMainViewportSize.y;
        pl__create_offscreen_resources(ptAppData);
        ptAppData->bResize = false;
    }

    static float fCameraTravelSpeed = 1000.0f;
    static const float fCameraRotationSpeed = 0.005f;
    static float fDepthBias = -0.5f;
    static float fDepthSlopeBias = -10.0f;

    plCamera* ptCamera = &ptAppData->tCamera;
    plCamera* ptShadowCamera = &ptAppData->tShadowCamera;

    if(!gptUI->wants_keyboard_capture() && !gptUI->wants_mouse_capture())
    {

        // camera space
        if(gptIO->is_key_down(PL_KEY_W)) gptCamera->translate_local(ptCamera, (plVec3d){ 0.0f,  0.0f,  fCameraTravelSpeed * ptIO->fDeltaTime});
        if(gptIO->is_key_down(PL_KEY_S)) gptCamera->translate_local(ptCamera, (plVec3d){ 0.0f,  0.0f, -fCameraTravelSpeed* ptIO->fDeltaTime});
        if(gptIO->is_key_down(PL_KEY_A)) gptCamera->translate_local(ptCamera, (plVec3d){ fCameraTravelSpeed * ptIO->fDeltaTime,  0.0f,  0.0f});
        if(gptIO->is_key_down(PL_KEY_D)) gptCamera->translate_local(ptCamera, (plVec3d){-fCameraTravelSpeed * ptIO->fDeltaTime,  0.0f,  0.0f});

        // world space
        if(gptIO->is_key_down(PL_KEY_F)) { gptCamera->translate(ptCamera, (plVec3d){ 0.0f, -fCameraTravelSpeed * ptIO->fDeltaTime,  0.0f }); }
        if(gptIO->is_key_down(PL_KEY_R)) { gptCamera->translate(ptCamera, (plVec3d){ 0.0f,  fCameraTravelSpeed * ptIO->fDeltaTime,  0.0f }); }

        if(gptIO->is_mouse_dragging(PL_MOUSE_BUTTON_LEFT, 1.0f))
        {
            const plVec2 tMouseDelta = gptIO->get_mouse_drag_delta(PL_MOUSE_BUTTON_LEFT, 1.0f);
            gptCamera->rotate_euler(ptCamera,  -tMouseDelta.y * fCameraRotationSpeed,  -tMouseDelta.x * fCameraRotationSpeed, 0.0f);
            gptIO->reset_mouse_drag_delta(PL_MOUSE_BUTTON_LEFT);
        }
    }

    char* pcString0 = pl_temp_allocator_sprintf(&ptAppData->tTempAllocator, "Camera Pos: %0.3f, %0.3f, %0.3f", ptAppData->tCamera.tPosition.x, ptAppData->tCamera.tPosition.y, ptAppData->tCamera.tPosition.z);
    char* pcString1 = pl_temp_allocator_sprintf(&ptAppData->tTempAllocator, "Camera Rot: %0.3f, %0.3f", ptAppData->tCamera.fPitch, ptAppData->tCamera.fYaw);
    char* pcString2 = pl_temp_allocator_sprintf(&ptAppData->tTempAllocator, "FPS: %0.0f (%0.3f ms)", ptIO->fFrameRate, ptIO->fDeltaTime * 100.0f);
    gptDraw->add_text(ptFGLayer, (plVec2){25.0f, 25.0f}, pcString0, (plDrawTextOptions){.ptFont = gptStarter->get_default_font(), .uColor = PL_COLOR_32_GREEN});
    gptDraw->add_text(ptFGLayer, (plVec2){25.0f, 40.0f}, pcString1, (plDrawTextOptions){.ptFont = gptStarter->get_default_font(), .uColor = PL_COLOR_32_GREEN});
    gptDraw->add_text(ptFGLayer, (plVec2){25.0f, 10.0f}, pcString2, (plDrawTextOptions){.ptFont = gptStarter->get_default_font(), .uColor = PL_COLOR_32_GREEN});

    pl_temp_allocator_reset(&ptAppData->tTempAllocator);

    const plMat4 tOrigin = pl_identity_mat4();
    gptDraw->add_3d_transform(ptAppData->pt3dDrawlist, &tOrigin, 10.0f, (plDrawLineOptions){.fThickness = 0.2f});

    static float fSunPitch = -0.237f;
    static float fSunYaw = 0.0f;

    if(gptUI->begin_window("Sky/Atmosphere Rendering", NULL, PL_UI_WINDOW_FLAGS_NONE))
    {
        gptUI->layout_dynamic(0.0f, 1);
        gptUI->text("Pilot Light %s", PILOT_LIGHT_VERSION_STRING);

        if(gptUI->begin_collapsing_header("Camera", 0))
        {

            gptUI->input_float("Speed", &fCameraTravelSpeed, "%0.3f", 0);

            float fYCameraHeight = ptCamera->tPositionF.y / 1000.0f;

            if(gptUI->slider_float("Camera Height (km)", &fYCameraHeight, 0.0f, 200.0f, 0))
                gptCamera->set_position(ptCamera, (plVec3d){ptCamera->tPosition.x, (double)fYCameraHeight * 1000.0, ptCamera->tPosition.z});
            
            gptUI->input_float("Near Z", &ptCamera->fNearZ, "%0.3f", 0);
            gptUI->input_float("Far Z", &ptCamera->fFarZ, "%0.3f", 0);

            gptCamera->set_clip_planes(ptCamera, ptCamera->fNearZ, ptCamera->fFarZ);

            gptUI->end_collapsing_header();
        }

        if(gptUI->begin_collapsing_header("Shadows", 0))
        {
            gptUI->checkbox("Shadows", &ptAppData->bShadows);
            gptUI->slider_float("Depth Bias", &fDepthBias, -10.0f, 10.0f, 0);
            gptUI->slider_float("Depth Slope Bias", &fDepthSlopeBias, -100.0f, 10.0f, 0);
            gptUI->input_float("Shadow nearZ", &ptShadowCamera->fNearZ, "%0.3f", 0);
            gptUI->input_float("Shadow farz", &ptShadowCamera->fFarZ, "%0.3f", 0);

            static int saiShadowMapRes[2] = {0};
            if(saiShadowMapRes[0] == 0) // first run
            {
                saiShadowMapRes[0] = (int)ptAppData->tShadowMapResolution.x;
                saiShadowMapRes[1] = (int)ptAppData->tShadowMapResolution.y;
            }
            gptUI->input_int2("Shadow Map Res", saiShadowMapRes, 0);

            gptUI->layout_static(0.0f, 150.0f, 1);
            if(gptUI->button("Update Shadow Map"))
            {
                if(ptAppData->tShadowMapResolution.x != (float)saiShadowMapRes[0] || ptAppData->tShadowMapResolution.y != (float)saiShadowMapRes[1])
                {
                    ptAppData->tShadowMapResolution.x = (float)saiShadowMapRes[0];
                    ptAppData->tShadowMapResolution.y = (float)saiShadowMapRes[1];
                    pl__create_shadow_map(ptAppData);
                }
                pl__update_bind_groups(ptAppData);
            }            
            gptUI->end_collapsing_header();
        }

        if(gptUI->begin_collapsing_header("Terrain", 0))
        {
            gptUI->checkbox("Show Terrain", &ptAppData->bShowTerrain);
            gptUI->end_collapsing_header();
        }
        if(gptUI->begin_collapsing_header("Atmosphere", 0))
        {
            gptUI->checkbox("Show LUTs", &ptAppData->bShowLuts);
            gptUI->checkbox("Show Sky", &ptAppData->bShowSky);
            gptUI->checkbox("Multiscatter", (bool*)&ptAppData->tAtmosphereSettings.bMultiScatter);
            gptUI->input_float("Atmosphere Thickness", &ptAppData->tAtmosphereSettings.atmosphereHeight, "%0.6f", 0);
            gptUI->input_float("Planet Radius", &ptAppData->tAtmosphereSettings.planetRadius, "%0.6f", 0);
            gptUI->input_float3("Rayleigh Scattering", ptAppData->tAtmosphereSettings.scatteringRayleighGround.d, "%0.6f", 0);
            gptUI->input_float3("Rayleigh Absorption", ptAppData->tAtmosphereSettings.extinctionRayleighGround.d, "%0.6f", 0);
            gptUI->input_float3("Ozone Absorption", ptAppData->tAtmosphereSettings.ozoneExtinction.d, "%0.6f", 0);
            gptUI->input_float("Mie Scattering", &ptAppData->tAtmosphereSettings.scatteringMieGround, "%0.6f", 0);
            gptUI->input_float("Mie Absorption", &ptAppData->tAtmosphereSettings.extinctionMieGround, "%0.6f", 0);
            gptUI->input_float("Mie Scatter Asymmetry", &ptAppData->tAtmosphereSettings.mieScatteringExponent, "%0.6f", 0);
            
            static int saiSkyLutRes[2] = {0};
            static int saiTransmissionLutRes[2] = {0};
            static int saiMultiscatterLutRes[2] = {0};
            static int saiAerialLutRes[3] = {0};
            if(saiSkyLutRes[0] == 0) // first run
            {
                saiSkyLutRes[0] = (int)ptAppData->tSkyLutResolution.x;
                saiSkyLutRes[1] = (int)ptAppData->tSkyLutResolution.y;

                saiTransmissionLutRes[0] = (int)ptAppData->tTransmissionLutResolution.x;
                saiTransmissionLutRes[1] = (int)ptAppData->tTransmissionLutResolution.y;

                saiMultiscatterLutRes[0] = (int)ptAppData->tMultiscatterLutResolution.x;
                saiMultiscatterLutRes[1] = (int)ptAppData->tMultiscatterLutResolution.y;

                saiAerialLutRes[0] = (int)ptAppData->tAerialLutResolution.x;
                saiAerialLutRes[1] = (int)ptAppData->tAerialLutResolution.y;
                saiAerialLutRes[2] = (int)ptAppData->tAerialLutResolution.z;
            }
            gptUI->input_int2("Sky LUT Res", saiSkyLutRes, 0);
            gptUI->input_int2("Transmission LUT Res", saiTransmissionLutRes, 0);
            gptUI->input_int2("Multiscatter LUT Res", saiMultiscatterLutRes, 0);

            gptUI->separator_text("Aerial LUT");
            gptUI->input_float("Max. Distance", &ptAppData->tAtmosphereSettings.tAerialInfo.x, NULL, 0);
            gptUI->input_float("Depth Exponent", &ptAppData->tAtmosphereSettings.tAerialInfo.y, NULL, 0);
            gptUI->input_float("Samples per Slice", &ptAppData->tAtmosphereSettings.tAerialInfo.z, NULL, 0);
            gptUI->input_int3("Aerial LUT Res", saiAerialLutRes, 0);

            gptUI->layout_static(0.0f, 120.0f, 1);
            if(gptUI->button("Update LUTS"))
            {
                ptAppData->tSkyLutResolution.x = (float)saiSkyLutRes[0];
                ptAppData->tSkyLutResolution.y = (float)saiSkyLutRes[1];
                ptAppData->tTransmissionLutResolution.x = (float)saiTransmissionLutRes[0];
                ptAppData->tTransmissionLutResolution.y = (float)saiTransmissionLutRes[1];
                ptAppData->tMultiscatterLutResolution.x = (float)saiMultiscatterLutRes[0];
                ptAppData->tMultiscatterLutResolution.y = (float)saiMultiscatterLutRes[1];
                ptAppData->tAerialLutResolution.x = (float)saiAerialLutRes[0];
                ptAppData->tAerialLutResolution.y = (float)saiAerialLutRes[1];
                ptAppData->tAerialLutResolution.z = (float)saiAerialLutRes[2];

                pl__create_luts(ptAppData);
                pl__update_bind_groups(ptAppData);
            }

            gptUI->end_collapsing_header();
        }

        if(gptUI->begin_collapsing_header("Sun", 0))
        {
            gptUI->slider_float("Sun Pitch", &fSunPitch, -PL_PI, 0.05f, 0);
            gptUI->slider_float("Sun Yaw", &fSunYaw, -PL_PI_2, PL_PI_2, 0);
            gptUI->input_float("Sun Intensity", &ptAppData->tAtmosphereSettings.tAerialInfo.w, "%0.0f", 0);
            gptUI->input_float("Sun Radius", &ptAppData->tAtmosphereSettings.tSunColorRadius.a, "%0.6f", 0);
            gptUI->input_float3("Sun Color", ptAppData->tAtmosphereSettings.tSunColorRadius.d, "%0.3f", 0);
            gptUI->end_collapsing_header();
        }

        gptUI->layout_static(0.0f, 120.0f, 1);
        if(gptUI->button("Reload Shaders"))
        {
            gptGfx->queue_compute_shader_for_deletion(ptDevice, ptAppData->tTransmissionLutShader);
            gptGfx->queue_compute_shader_for_deletion(ptDevice, ptAppData->tMultiscatterShader);
            gptGfx->queue_compute_shader_for_deletion(ptDevice, ptAppData->tSkyViewLutShader);
            gptGfx->queue_compute_shader_for_deletion(ptDevice, ptAppData->tAerialLutShader);
            gptGfx->queue_compute_shader_for_deletion(ptDevice, ptAppData->tPostProcessShader);
            gptGfx->queue_shader_for_deletion(ptDevice, ptAppData->tSkyShader);
            gptGfx->queue_shader_for_deletion(ptDevice, ptAppData->tSceneShader);
            gptGfx->queue_shader_for_deletion(ptDevice, ptAppData->tShadowShader);
            pl__update_shaders(ptAppData);
        }

        gptUI->end_window();
    }
    gptCamera->set_euler(&ptAppData->tShadowCamera, fSunPitch, -fSunYaw + PL_PI, 0.0f);
    gptCamera->set_clip_planes(&ptAppData->tShadowCamera, ptShadowCamera->fNearZ, ptShadowCamera->fFarZ);
    gptCamera->update(ptCamera);
    gptCamera->update(ptShadowCamera);

    ptAppData->tAtmosphereSettings.tSunDirection.x = cosf(fSunPitch) * sinf(fSunYaw);
    ptAppData->tAtmosphereSettings.tSunDirection.y = sinf(fSunPitch);
    ptAppData->tAtmosphereSettings.tSunDirection.z = -cosf(fSunPitch) * cosf(fSunYaw);
    ptAppData->tAtmosphereSettings.tSunDirection.xyz = pl_norm_vec3(ptAppData->tAtmosphereSettings.tSunDirection.xyz);
    ptAppData->tAtmosphereSettings.tCameraPos.rgb = ptCamera->tPositionF;
    ptAppData->tAtmosphereSettings.tCameraProjectionInv = ptCamera->tInvProjMat;
    ptAppData->tAtmosphereSettings.tInvViewMatNoTranslation = ptCamera->tInvViewMatNoTranslation;
    ptAppData->tAtmosphereSettings.tShadowViewProj = ptShadowCamera->tViewProjMat;
    ptAppData->tAtmosphereSettings.tCameraViewInv = ptCamera->tInvViewMat;

    const uint32_t uFrameIdx = gptGfx->get_current_frame_index();

    plBuffer* ptGlobalBuffer = gptGfx->get_buffer(ptDevice, ptAppData->atAtmosphereSettingBuffer[uFrameIdx]);
    ptAppData->tAtmosphereSettings.g_time = (float)gptIO->get_io()->dTime;
    memcpy(ptGlobalBuffer->tMemoryAllocation.pHostMapped, &ptAppData->tAtmosphereSettings, sizeof(plAtmosphereSettings));

    pl__update_luts(ptAppData);

    gptDraw->add_image(ptLayer, ptAppData->atColorTextureBg[uFrameIdx].uData, (plVec2){0}, ptIO->tMainViewportSize);

    if(ptAppData->bShowLuts)
    {
        gptDraw->add_image(ptLayer, ptAppData->atTransmissionLutHandle[uFrameIdx].uData,
            (plVec2){0.0f, 0.0f},
            (plVec2){500.0f, 500.0f}
        );

        gptDraw->add_image(ptLayer, ptAppData->atMultiscatterLutHandle[uFrameIdx].uData,
            (plVec2){510.0f, 0.0f},
            (plVec2){610.0f, 100.0f}
        );

        gptDraw->add_image(ptLayer, ptAppData->atSkyLutHandle[uFrameIdx].uData,
            (plVec2){0.0f, 500.0f},
            (plVec2){400.0f, 700.0f}
        );
    }
    plCommandBuffer* ptCmdBuffer = gptStarter->get_command_buffer();

    // shadow pass
    // ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
    plRenderInfo tShadowRenderInfo = {
        .tRenderArea = {
            .tMin = {0},
            .tMax = ptAppData->tShadowMapResolution
        },
        .tDepthAttachment = {
            .tTexture        = ptAppData->atShadowMap[uFrameIdx],
            .eLoadOp         = PL_LOAD_OP_CLEAR,
            .eStoreOp        = PL_STORE_OP_STORE,
            .eUsage          = PL_TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT,
            .fClearZ         = 0.0f
        }
    };

    gptGfx->begin_render_pass(ptCmdBuffer, &tShadowRenderInfo, NULL);
    gptGfx->set_depth_bias(ptCmdBuffer, fDepthBias, 0.0f, fDepthSlopeBias);

    if(ptAppData->bShowTerrain && ptAppData->bShadows)
    {
        plDynamicBinding tDynamicBinding1 = pl_allocate_dynamic_data(gptGfx, ptDevice, &ptAppData->tCurrentDynamicBufferBlock, sizeof(plMat4));

        plMat4* ptMVP = (plMat4*)tDynamicBinding1.pcData;
        *ptMVP = ptShadowCamera->tViewProjMat;

        gptGfx->bind_vertex_buffer(ptCmdBuffer, ptAppData->tVertexBuffer);
        gptGfx->bind_shader(ptCmdBuffer, ptAppData->tShadowShader);
        gptGfx->bind_graphics_bind_groups(ptCmdBuffer, ptAppData->tShadowShader, 0, 0, NULL, 1, &tDynamicBinding1);
        plDraw tDraw1 = {
            .uInstanceCount = 1,
            .uVertexCount = ptAppData->uVertexCount
        };
        gptGfx->draw(ptCmdBuffer, 1, &tDraw1);
    }

    gptGfx->end_render_pass(ptCmdBuffer);
    
    gptStarter->submit_command_buffer(ptCmdBuffer);

    // aerial lut pass
    // ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

    ptCmdBuffer = gptStarter->get_command_buffer();
    plPassResources tAerialPassResources = {
        .atTextures = {
            {
                .eUsage  = PL_TEXTURE_USAGE_SAMPLED,
                .eAccess = PL_PASS_RESOURCE_ACCESS_READ,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atTransmissionLut[uFrameIdx]
            },
            {
                .eUsage  = PL_TEXTURE_USAGE_SAMPLED,
                .eAccess = PL_PASS_RESOURCE_ACCESS_READ,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atMultiscatterLut[uFrameIdx]
            },
            {
                .eUsage  = PL_TEXTURE_USAGE_STORAGE,
                .eAccess = PL_PASS_RESOURCE_ACCESS_WRITE,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atAerialLut[uFrameIdx]
            },
            {
                .eUsage  = PL_TEXTURE_USAGE_SAMPLED,
                .eAccess = PL_PASS_RESOURCE_ACCESS_READ,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atShadowMap[uFrameIdx]
            }
        }
    };

    // begin compute pass
    gptGfx->begin_compute_pass(ptCmdBuffer, &tAerialPassResources);

    // aerial lut
    plDispatch tDispatch2 = {
        .uGroupCountX = (uint32_t)roundf(ptAppData->tAerialLutResolution.x / 8.0f),
        .uGroupCountY = (uint32_t)roundf(ptAppData->tAerialLutResolution.y / 8.0f),
        .uGroupCountZ = 1,
        .uThreadPerGroupX = 8,
        .uThreadPerGroupY = 8,
        .uThreadPerGroupZ = 1
    };

    // vertical blur
    gptGfx->bind_compute_shader(ptCmdBuffer, ptAppData->tAerialLutShader);
    plBindGroupHandle atAerialBGs[] = {ptAppData->atGlobalBindGroup[uFrameIdx], ptAppData->atAerialBG1[uFrameIdx] };
    gptGfx->bind_compute_bind_groups(ptCmdBuffer, ptAppData->tAerialLutShader, 0, PL_ARRAYSIZE(atAerialBGs), atAerialBGs, 0, NULL);
    gptGfx->dispatch(ptCmdBuffer, 1, &tDispatch2);

    // end compute pass
    gptGfx->end_compute_pass(ptCmdBuffer);

    // end recording, submit, & wait
    gptStarter->submit_command_buffer(ptCmdBuffer);

    // forward pass
    // ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
    ptCmdBuffer = gptStarter->get_command_buffer();

    plRenderInfo tRenderInfo = {
        .tRenderArea = {
            .tMin = {0},
            .tMax = ptAppData->tOffscreenSize
        },
        .atColorAttachments = {
            {
                .tTexture       = ptAppData->atColorTexture[uFrameIdx],
                .eLoadOp        = PL_LOAD_OP_CLEAR,
                .eStoreOp       = PL_STORE_OP_STORE,
                .eUsage         = PL_TEXTURE_USAGE_COLOR_ATTACHMENT,
                .tClearColor    = {0.0f, 0.0f, 0.0f, 0.0f}
            }
        },
        .tDepthAttachment = {
            .tTexture        = ptAppData->atDepthTexture[uFrameIdx],
            .eLoadOp         = PL_LOAD_OP_CLEAR,
            .eStoreOp        = PL_STORE_OP_STORE,
            .eUsage          = PL_TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT,
            .fClearZ         = 0.0f
        }
    };

    gptGfx->begin_render_pass(ptCmdBuffer, &tRenderInfo, NULL);
    gptGfx->set_depth_bias(ptCmdBuffer, 0.0f, 0.0f, 0.0f);

    if(ptAppData->bShowSky)
    {
        gptGfx->bind_shader(ptCmdBuffer, ptAppData->tSkyShader);
        plBindGroupHandle atSkyBGs[] = {ptAppData->atGlobalBindGroup[uFrameIdx], ptAppData->atSkyBG1[uFrameIdx] };
        gptGfx->bind_graphics_bind_groups(ptCmdBuffer, ptAppData->tSkyShader, 0, PL_ARRAYSIZE(atSkyBGs), atSkyBGs, 0, NULL);
        plDraw tDraw = {
            .uInstanceCount = 1,
            .uVertexCount = 3
        };
        gptGfx->draw(ptCmdBuffer, 1, &tDraw);
    }


    if(ptAppData->bShowTerrain)
    {
        plDynamicBinding tDynamicBinding0 = pl_allocate_dynamic_data(gptGfx, ptDevice, &ptAppData->tCurrentDynamicBufferBlock, sizeof(plMat4));

        plMat4* ptMVP0 = (plMat4*)tDynamicBinding0.pcData;
        *ptMVP0 = ptCamera->tViewProjMat;

        gptGfx->bind_vertex_buffer(ptCmdBuffer, ptAppData->tVertexBuffer);
        gptGfx->bind_shader(ptCmdBuffer, ptAppData->tSceneShader);
        plBindGroupHandle atSceneBGs[] = {ptAppData->atGlobalBindGroup[uFrameIdx], ptAppData->atSceneBG1[uFrameIdx] };
        gptGfx->bind_graphics_bind_groups(ptCmdBuffer, ptAppData->tSceneShader, 0, PL_ARRAYSIZE(atSceneBGs), atSceneBGs, 1, &tDynamicBinding0);
        plDraw tDraw0 = {
            .uInstanceCount = 1,
            .uVertexCount = ptAppData->uVertexCount
        };
        gptGfx->draw(ptCmdBuffer, 1, &tDraw0);
    }

    plRenderAttachmentInfo tRenderAttachmentInfo = {
        .aeColorFormats = {
            PL_FORMAT_R32G32B32A32_FLOAT
        },
        .eDepthFormat = PL_FORMAT_D32_FLOAT
    };
    gptDraw->submit_3d_drawlist(ptAppData->pt3dDrawlist,
        ptCmdBuffer,
        ptIO->tMainViewportSize.x,
        ptIO->tMainViewportSize.y,
        &ptAppData->tCamera.tViewProjMat,
        PL_DRAW_FLAG_DEPTH_TEST | PL_DRAW_FLAG_DEPTH_WRITE | PL_DRAW_FLAG_REVERSE_Z_DEPTH,
        1, &tRenderAttachmentInfo);


    // end offscreen render pass
    gptGfx->end_render_pass(ptCmdBuffer);

    // submit and return our command buffer
    gptStarter->submit_command_buffer(ptCmdBuffer);


    // post process pass
    // ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

    ptCmdBuffer = gptStarter->get_command_buffer();

    // must declare resources & how they are used
    plPassResources tPassResources0 = {
        .atTextures = {
            {
                .eUsage  = PL_TEXTURE_USAGE_STORAGE,
                .eAccess = PL_PASS_RESOURCE_ACCESS_READ_WRITE,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atColorTexture[uFrameIdx]
            },
            {
                .eUsage  = PL_TEXTURE_USAGE_SAMPLED,
                .eAccess = PL_PASS_RESOURCE_ACCESS_READ,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atDepthTexture[uFrameIdx]
            }
        }
    };

    // begin compute pass
    gptGfx->begin_compute_pass(ptCmdBuffer, &tPassResources0);

    // transmission lut
    plDispatch tDispatch0 = {
        .uGroupCountX = (uint32_t)roundf(ptAppData->tOffscreenSize.x / 8.0f),
        .uGroupCountY = (uint32_t)roundf(ptAppData->tOffscreenSize.y / 8.0f),
        .uGroupCountZ = 1,
        .uThreadPerGroupX = 8,
        .uThreadPerGroupY = 8,
        .uThreadPerGroupZ = 1
    };

    // vertical blur
    gptGfx->bind_compute_shader(ptCmdBuffer, ptAppData->tPostProcessShader);
    plBindGroupHandle atPostBGs[] = {ptAppData->atGlobalBindGroup[uFrameIdx], ptAppData->atPostBG1[uFrameIdx] };
    gptGfx->bind_compute_bind_groups(ptCmdBuffer, ptAppData->tPostProcessShader, 0, PL_ARRAYSIZE(atPostBGs), atPostBGs, 0, NULL);
    gptGfx->dispatch(ptCmdBuffer, 1, &tDispatch0);

    gptGfx->end_compute_pass(ptCmdBuffer);

    gptStarter->submit_command_buffer(ptCmdBuffer);

    gptStarter->end_frame(); 
}

void
pl__create_bind_group_layouts(plAppData* ptAppData)
{
    plDevice* ptDevice = gptStarter->get_device();

    const plBindGroupLayoutDesc tGlobalBindGroupLayout = {
        .atBufferBindings = {
            {.uSlot = 0, .eStages = PL_SHADER_STAGE_ALL, .eType = PL_BUFFER_BINDING_TYPE_UNIFORM}
        },
        .atSamplerBindings = {
            {.uSlot = 1, .eStages = PL_SHADER_STAGE_ALL},
            {.uSlot = 2, .eStages = PL_SHADER_STAGE_ALL},
        }
    };
    ptAppData->tGlobalBindGroupLayout = gptGfx->create_bind_group_layout(ptDevice, &tGlobalBindGroupLayout);

    // create bind group
    const plBindGroupLayoutDesc tTransmissionBGLayout1 = {
        .atTextureBindings = {
            {.uSlot = 0, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE}
        }
    };
    ptAppData->tTransmissionBGLayout1 = gptGfx->create_bind_group_layout(ptDevice, &tTransmissionBGLayout1);

    const plBindGroupLayoutDesc tMultiscatterBG1Layout = {
        .atTextureBindings = {
            {.uSlot = 0, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE},
            {.uSlot = 1, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED}
        }
    };
    ptAppData->tMultiscatterBG1Layout = gptGfx->create_bind_group_layout(ptDevice, &tMultiscatterBG1Layout);

    const plBindGroupLayoutDesc tSkyLutBG1Layout = {
        .atTextureBindings = {
            {.uSlot = 0, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE},
            {.uSlot = 1, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED},
            {.uSlot = 2, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED}
        }
    };
    ptAppData->tSkyLutBG1Layout = gptGfx->create_bind_group_layout(ptDevice, &tSkyLutBG1Layout);

    const plBindGroupLayoutDesc tSkyBG1Layout = {
        .atTextureBindings = {
            {.uSlot = 0, .eStages = PL_SHADER_STAGE_FRAGMENT, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED},
            {.uSlot = 1, .eStages = PL_SHADER_STAGE_FRAGMENT, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED}
        }
    };
    ptAppData->tSkyBG1Layout = gptGfx->create_bind_group_layout(ptDevice, &tSkyBG1Layout);

    const plBindGroupLayoutDesc tAerialBG1Layout = {
        .atTextureBindings = {
            {.uSlot = 0, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE},
            {.uSlot = 1, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED},
            {.uSlot = 2, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED},
            {.uSlot = 3, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED}
        }
    };
    ptAppData->tAerialBG1Layout = gptGfx->create_bind_group_layout(ptDevice, &tAerialBG1Layout);

    const plBindGroupLayoutDesc tSceneBG1Layout = {
        .atTextureBindings = {
            {.uSlot = 0, .eStages = PL_SHADER_STAGE_FRAGMENT, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED},
            {.uSlot = 1, .eStages = PL_SHADER_STAGE_FRAGMENT, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED}
        }
    };
    ptAppData->tSceneBG1Layout = gptGfx->create_bind_group_layout(ptDevice, &tSceneBG1Layout);

    const plBindGroupLayoutDesc tPostBG1Layout = {
        .atTextureBindings = {
            {.uSlot = 0, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE},
            {.uSlot = 1, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED},
            {.uSlot = 2, .eStages = PL_SHADER_STAGE_COMPUTE, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED},
        }
    };
    ptAppData->tPostBG1Layout = gptGfx->create_bind_group_layout(ptDevice, &tPostBG1Layout);
}

void
pl__create_bind_groups(plAppData* ptAppData)
{
    plDevice* ptDevice = gptStarter->get_device();
    const plBindGroupDesc tGlobalBindGroupDesc = {
        .tLayout     = ptAppData->tGlobalBindGroupLayout,
        .pcDebugName = "global bind group",
        .ptPool      = ptAppData->ptBindGroupPool
    };

    const plBindGroupDesc tTransmissionBG1Desc = {
        .tLayout     = ptAppData->tTransmissionBGLayout1,
        .pcDebugName = "tTransmissionBG1",
        .ptPool      = ptAppData->ptBindGroupPool
    };
    
    const plBindGroupDesc tMultiscatterBG1Desc = {
        .tLayout     = ptAppData->tMultiscatterBG1Layout,
        .pcDebugName = "tMultiscatterBG1",
        .ptPool      = ptAppData->ptBindGroupPool
    };
    
    const plBindGroupDesc tSkyLutBG1Desc = {
        .tLayout     = ptAppData->tSkyLutBG1Layout,
        .pcDebugName = "tSkyLutBG1",
        .ptPool      = ptAppData->ptBindGroupPool
    };

    const plBindGroupDesc tSkyBG1Desc = {
        .tLayout     = ptAppData->tSkyBG1Layout,
        .pcDebugName = "tSkyBG1",
        .ptPool      = ptAppData->ptBindGroupPool
    };

    const plBindGroupDesc atAerialBG1Desc = {
        .tLayout     = ptAppData->tAerialBG1Layout,
        .pcDebugName = "atAerialBG1",
        .ptPool      = ptAppData->ptBindGroupPool
    };

    const plBindGroupDesc tSceneBG1Desc = {
        .tLayout     = ptAppData->tSceneBG1Layout,
        .pcDebugName = "tSceneBG1",
        .ptPool      = ptAppData->ptBindGroupPool
    };

    const plBindGroupDesc tPostBG1Desc = {
        .tLayout     = ptAppData->tPostBG1Layout,
        .pcDebugName = "tPostBG1",
        .ptPool      = ptAppData->ptBindGroupPool
    };

    for(uint32_t i = 0; i < gptGfx->get_frames_in_flight(); i++)
    {
        ptAppData->atSkyLutBG1[i] = gptGfx->create_bind_group(ptDevice, &tSkyLutBG1Desc);
        ptAppData->atMultiscatterBG1[i] = gptGfx->create_bind_group(ptDevice, &tMultiscatterBG1Desc);
        ptAppData->atTransmissionBG1[i] = gptGfx->create_bind_group(ptDevice, &tTransmissionBG1Desc);
        ptAppData->atGlobalBindGroup[i] = gptGfx->create_bind_group(ptDevice, &tGlobalBindGroupDesc);
        ptAppData->atSkyBG1[i] = gptGfx->create_bind_group(ptDevice, &tSkyBG1Desc);
        ptAppData->atAerialBG1[i] = gptGfx->create_bind_group(ptDevice, &atAerialBG1Desc);
        ptAppData->atSceneBG1[i] = gptGfx->create_bind_group(ptDevice, &tSceneBG1Desc);
        ptAppData->atPostBG1[i] = gptGfx->create_bind_group(ptDevice, &tPostBG1Desc);
    }
}

void
pl__create_luts(plAppData* ptAppData)
{
    plDevice* ptDevice = gptStarter->get_device();

    // create textures
    const plTextureDesc tOriginalTextureDesc = {
        .tDimensions = { .xy = ptAppData->tTransmissionLutResolution, 1},
        .eFormat     = PL_FORMAT_R11G11B10_FLOAT,
        .uLayers     = 1,
        .uMips       = 1,
        .eType       = PL_TEXTURE_TYPE_2D,
        .eUsage      = PL_TEXTURE_USAGE_STORAGE | PL_TEXTURE_USAGE_SAMPLED,
        .pcDebugName = "tTransmissionLut"
    };

    const plTextureDesc tMultiscatterLutDesc = {
        .tDimensions = { .xy = ptAppData->tMultiscatterLutResolution, 1},
        .eFormat     = PL_FORMAT_R11G11B10_FLOAT,
        .uLayers     = 1,
        .uMips       = 1,
        .eType       = PL_TEXTURE_TYPE_2D,
        .eUsage      = PL_TEXTURE_USAGE_STORAGE | PL_TEXTURE_USAGE_SAMPLED,
        .pcDebugName = "tMultiscatterLut"
    };

    const plTextureDesc tSkyLutDesc = {
        .tDimensions = { .xy = ptAppData->tSkyLutResolution, 1},
        .eFormat     = PL_FORMAT_R11G11B10_FLOAT,
        .uLayers     = 1,
        .uMips       = 1,
        .eType       = PL_TEXTURE_TYPE_2D,
        .eUsage      = PL_TEXTURE_USAGE_STORAGE | PL_TEXTURE_USAGE_SAMPLED,
        .pcDebugName = "tSkyLut"
    };

    const plTextureDesc tAerialLutDesc = {
        .tDimensions = ptAppData->tAerialLutResolution,
        .eFormat     = PL_FORMAT_R16G16B16A16_FLOAT,
        .uLayers     = 1,
        .uMips       = 1,
        .eType       = PL_TEXTURE_TYPE_3D,
        .eUsage      = PL_TEXTURE_USAGE_STORAGE | PL_TEXTURE_USAGE_SAMPLED,
        .pcDebugName = "tAerialLut"
    };

    for(uint32_t i = 0; i < gptGfx->get_frames_in_flight(); i++)
    {
        bool bNewTransmissionLut = true;
        bool bNewMultiscatterLut = true;
        bool bNewSkyLut = true;
        bool bNewAerialLut = true;
        
        if(gptGfx->is_texture_valid(ptDevice, ptAppData->atTransmissionLut[i]))
        {
            bNewTransmissionLut = false;
            gptGfx->queue_texture_for_deletion(ptDevice, ptAppData->atTransmissionLut[i]);
        }

        if(gptGfx->is_texture_valid(ptDevice, ptAppData->atMultiscatterLut[i]))
        {
            bNewMultiscatterLut = false;
            gptGfx->queue_texture_for_deletion(ptDevice, ptAppData->atMultiscatterLut[i]);
        }

        if(gptGfx->is_texture_valid(ptDevice, ptAppData->atSkyLut[i]))
        {
            bNewSkyLut = false;
            gptGfx->queue_texture_for_deletion(ptDevice, ptAppData->atSkyLut[i]);
        }

        if(gptGfx->is_texture_valid(ptDevice, ptAppData->atAerialLut[i]))
        {
            gptGfx->queue_texture_for_deletion(ptDevice, ptAppData->atAerialLut[i]);
        }

        gptStarter->create_texture(&tOriginalTextureDesc, NULL, 0, &ptAppData->atTransmissionLut[i]);
        gptStarter->create_texture(&tMultiscatterLutDesc, NULL, 0, &ptAppData->atMultiscatterLut[i]);
        gptStarter->create_texture(&tSkyLutDesc, NULL, 0, &ptAppData->atSkyLut[i]);
        gptStarter->create_texture(&tAerialLutDesc, NULL, 0, &ptAppData->atAerialLut[i]);

        if(bNewSkyLut)
            ptAppData->atSkyLutHandle[i] = gptDraw->create_bind_group_for_texture(ptAppData->atSkyLut[i]);
        else
        {
            const plBindGroupUpdateData tBGData = {
                .atTextureBindings = {
                    {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atSkyLut[i]}
                }
            };
            gptGfx->update_bind_group(ptDevice, ptAppData->atSkyLutHandle[i], &tBGData);
        }

        if(bNewTransmissionLut)
            ptAppData->atTransmissionLutHandle[i] = gptDraw->create_bind_group_for_texture(ptAppData->atTransmissionLut[i]);
        else
        {
            const plBindGroupUpdateData tBGData = {
                .atTextureBindings = {
                    {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atTransmissionLut[i]}
                }
            };
            gptGfx->update_bind_group(ptDevice, ptAppData->atTransmissionLutHandle[i], &tBGData);
        }

        if(bNewMultiscatterLut)
            ptAppData->atMultiscatterLutHandle[i] = gptDraw->create_bind_group_for_texture(ptAppData->atMultiscatterLut[i]);
        else
        {
            const plBindGroupUpdateData tBGData = {
                .atTextureBindings = {
                    {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atMultiscatterLut[i]}
                }
            };
            gptGfx->update_bind_group(ptDevice, ptAppData->atMultiscatterLutHandle[i], &tBGData);
        }
        
    }
}

void
pl__create_shadow_map(plAppData* ptAppData)
{
    plDevice* ptDevice = gptStarter->get_device();

    const plTextureDesc tDepthDesc = {
        .tDimensions = { .xy = ptAppData->tShadowMapResolution, 1},
        .eFormat     = PL_FORMAT_D32_FLOAT,
        .uLayers     = 1,
        .uMips       = 1,
        .eType       = PL_TEXTURE_TYPE_2D,
        .eUsage      = PL_TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT | PL_TEXTURE_USAGE_SAMPLED,
        .pcDebugName = "shadow map"
    };

    for(uint32_t i = 0; i < gptGfx->get_frames_in_flight(); i++)
    {
        if(gptGfx->is_texture_valid(ptDevice, ptAppData->atShadowMap[i]))
            gptGfx->queue_texture_for_deletion(ptDevice, ptAppData->atShadowMap[i]);
        gptStarter->create_texture(&tDepthDesc, NULL, 0, &ptAppData->atShadowMap[i]);
    }
}

void
pl__create_samplers(plAppData* ptAppData)
{
    plDevice* ptDevice = gptStarter->get_device();

    const plSamplerDesc tSamplerDesc0 = {
        .eMagFilter    = PL_FILTER_LINEAR,
        .eMinFilter    = PL_FILTER_LINEAR,
        .fMinMip       = 0.0f,
        .fMaxMip       = 1.0f,
        .eVAddressMode = PL_ADDRESS_MODE_CLAMP_TO_EDGE,
        .eUAddressMode = PL_ADDRESS_MODE_CLAMP_TO_EDGE,
        .pcDebugName   = "sampler 0"
    };
    ptAppData->tSamplerLinearClamp = gptGfx->create_sampler(ptDevice, &tSamplerDesc0);

    const plSamplerDesc tSamplerDesc1 = {
        .eMagFilter    = PL_FILTER_LINEAR,
        .eMinFilter    = PL_FILTER_LINEAR,
        .fMinMip       = 0.0f,
        .fMaxMip       = 1.0f,
        .eVAddressMode = PL_ADDRESS_MODE_WRAP,
        .eUAddressMode = PL_ADDRESS_MODE_WRAP,
        .pcDebugName   = "sampler 1"
    };
    ptAppData->tSamplerNearestClamp = gptGfx->create_sampler(ptDevice, &tSamplerDesc1);
}

void
pl__update_bind_groups(plAppData* ptAppData)
{
    plDevice* ptDevice = gptStarter->get_device();

    for(uint32_t i = 0; i < gptGfx->get_frames_in_flight(); i++)
    {

        // update bind group (actually point bind groups to GPU resources)
        const plBindGroupUpdateData tGlobalBindGroupData = {
            .atBufferBindings = {
                {.uSlot = 0, .szBufferRange = sizeof(plAtmosphereSettings), .tBuffer = ptAppData->atAtmosphereSettingBuffer[i]}
            },

            .atSamplerBindings = {
                {.uSlot = 1, .tSampler = ptAppData->tSamplerLinearClamp },
                {.uSlot = 2, .tSampler = ptAppData->tSamplerNearestClamp },
            }
        };

        const plBindGroupUpdateData tBGData0 = {
            .atTextureBindings = {
                {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE, .tTexture = ptAppData->atTransmissionLut[i]}
            }
        };
        
        const plBindGroupUpdateData tBGData1 = {
            .atTextureBindings = {
                {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE, .tTexture = ptAppData->atMultiscatterLut[i]},
                {.uSlot = 1, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atTransmissionLut[i]}
            }
        };
        
        const plBindGroupUpdateData tBGData2 = {
            .atTextureBindings = {
                {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE, .tTexture = ptAppData->atSkyLut[i]},
                {.uSlot = 1, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atTransmissionLut[i]},
                {.uSlot = 2, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atMultiscatterLut[i]}
            }
        };
        
        const plBindGroupUpdateData tBGData3 = {
            .atTextureBindings = {
                {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atSkyLut[i]},
                {.uSlot = 1, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atTransmissionLut[i]}
            }
        };
        
        const plBindGroupUpdateData tBGData4 = {
            .atTextureBindings = {
                {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE, .tTexture = ptAppData->atAerialLut[i]},
                {.uSlot = 1, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atTransmissionLut[i]},
                {.uSlot = 2, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atMultiscatterLut[i]},
                {.uSlot = 3, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atShadowMap[i]},
            }
        };
        
        const plBindGroupUpdateData tBGData5 = {
            .atTextureBindings = {
                {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atAerialLut[i]},
                {.uSlot = 1, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atShadowMap[i]}
            }
        };

        const plBindGroupUpdateData tBGData6 = {
            .atTextureBindings = {
                {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE, .tTexture = ptAppData->atColorTexture[i]},
                {.uSlot = 1, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atDepthTexture[i]},
                {.uSlot = 2, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atAerialLut[i]}
            }
        };

        gptGfx->update_bind_group(ptDevice, ptAppData->atSkyBG1[i], &tBGData3);
        gptGfx->update_bind_group(ptDevice, ptAppData->atAerialBG1[i], &tBGData4);
        gptGfx->update_bind_group(ptDevice, ptAppData->atSceneBG1[i], &tBGData5);
        gptGfx->update_bind_group(ptDevice, ptAppData->atTransmissionBG1[i], &tBGData0);
        gptGfx->update_bind_group(ptDevice, ptAppData->atMultiscatterBG1[i], &tBGData1);
        gptGfx->update_bind_group(ptDevice, ptAppData->atSkyLutBG1[i], &tBGData2);
        gptGfx->update_bind_group(ptDevice, ptAppData->atGlobalBindGroup[i], &tGlobalBindGroupData);
        gptGfx->update_bind_group(ptDevice, ptAppData->atPostBG1[i], &tBGData6);
    }
}

void
pl__create_offscreen_resources(plAppData* ptAppData)
{
    plDevice* ptDevice = gptStarter->get_device();

    const plTextureDesc tColorTextureDesc = {
        .tDimensions   = {ptAppData->tOffscreenSize.x, ptAppData->tOffscreenSize.y, 1},
        .eFormat       = PL_FORMAT_R32G32B32A32_FLOAT,
        .uLayers       = 1,
        .uMips         = 1,
        .eType         = PL_TEXTURE_TYPE_2D,
        .eUsage        = PL_TEXTURE_USAGE_SAMPLED | PL_TEXTURE_USAGE_COLOR_ATTACHMENT | PL_TEXTURE_USAGE_STORAGE,
        .pcDebugName   = "offscreen color texture"
    };

    const plTextureDesc tDepthTextureDesc = {
        .tDimensions   = {ptAppData->tOffscreenSize.x, ptAppData->tOffscreenSize.y, 1},
        .eFormat       = PL_FORMAT_D32_FLOAT,
        .uLayers       = 1,
        .uMips         = 1,
        .eType         = PL_TEXTURE_TYPE_2D,
        .eUsage        = PL_TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT | PL_TEXTURE_USAGE_SAMPLED,
        .pcDebugName   = "offscreen depth texture"
    };

    for(uint32_t i = 0; i < gptGfx->get_frames_in_flight(); i++)
    {

        if(gptGfx->is_texture_valid(ptDevice, ptAppData->atColorTexture[i]))
        {
            // queue old resources for deletion
            gptGfx->queue_texture_for_deletion(ptDevice, ptAppData->atColorTexture[i]);
            gptGfx->queue_texture_for_deletion(ptDevice, ptAppData->atDepthTexture[i]);
        }
        else
            ptAppData->atColorTextureBg[i] = gptDraw->create_bind_group_for_texture(ptAppData->atColorTexture[i]);

        gptStarter->create_texture(&tColorTextureDesc, NULL, 0, &ptAppData->atColorTexture[i]);
        gptStarter->create_texture(&tDepthTextureDesc, NULL, 0, &ptAppData->atDepthTexture[i]);

        // update our previous allocated bind group
        const plBindGroupUpdateData tBGData = {
            .atTextureBindings = {
                { .tTexture = ptAppData->atColorTexture[i], .uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED}
            }
        };
        gptGfx->update_bind_group(ptDevice, ptAppData->atColorTextureBg[i], &tBGData);

        const plBindGroupUpdateData tBGData6 = {
            .atTextureBindings = {
                {.uSlot = 0, .eType = PL_TEXTURE_BINDING_TYPE_STORAGE, .tTexture = ptAppData->atColorTexture[i]},
                {.uSlot = 1, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atDepthTexture[i]},
                {.uSlot = 2, .eType = PL_TEXTURE_BINDING_TYPE_SAMPLED, .tTexture = ptAppData->atAerialLut[i]}
            }
        };
        gptGfx->update_bind_group(ptDevice, ptAppData->atPostBG1[i], &tBGData6);
    }
}

void
pl__update_shaders(plAppData* ptAppData)
{
    plDevice* ptDevice = gptStarter->get_device();

    plComputeShaderDesc tTransmissionLutShaderDesc = {
        .pcDebugName = "sky_transmission_lut",
        .tShader = gptShader->load_glsl("sky_transmission_lut.comp", "main", NULL, NULL),
        .atBindGroupLayouts = {
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tGlobalBindGroupLayout)->tDesc,
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tTransmissionBGLayout1)->tDesc
        }
    };

    ptAppData->tTransmissionLutShader = gptGfx->create_compute_shader(ptDevice, &tTransmissionLutShaderDesc);

    plComputeShaderDesc tMultiscatterLutShaderDesc = {
        .pcDebugName = "sky_multiscatter_lut",
        .tShader = gptShader->load_glsl("sky_multiscatter_lut.comp", "main", NULL, NULL),
        .atBindGroupLayouts = {
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tGlobalBindGroupLayout)->tDesc,
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tMultiscatterBG1Layout)->tDesc
        }
    };

    ptAppData->tMultiscatterShader = gptGfx->create_compute_shader(ptDevice, &tMultiscatterLutShaderDesc);

    plComputeShaderDesc tSkyViewLutShaderDesc = {
        .pcDebugName = "sky_lut",
        .tShader = gptShader->load_glsl("sky_lut.comp", "main", NULL, NULL),
        .atBindGroupLayouts = {
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tGlobalBindGroupLayout)->tDesc,
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tSkyLutBG1Layout)->tDesc
        }
    };
    ptAppData->tSkyViewLutShader = gptGfx->create_compute_shader(ptDevice, &tSkyViewLutShaderDesc);

    plComputeShaderDesc tAerialLutShaderDesc = {
        .pcDebugName = "sky_aerial_lut",
        .tShader = gptShader->load_glsl("sky_aerial_lut.comp", "main", NULL, NULL),
        .atBindGroupLayouts = {
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tGlobalBindGroupLayout)->tDesc,
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tAerialBG1Layout)->tDesc
        }
    };
    ptAppData->tAerialLutShader = gptGfx->create_compute_shader(ptDevice, &tAerialLutShaderDesc);

    plComputeShaderDesc tPostProcessShaderDesc = {
        .pcDebugName = "gaussian_blur",
        .tShader = gptShader->load_glsl("postprocess.comp", "main", NULL, NULL),
        .atBindGroupLayouts = {
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tGlobalBindGroupLayout)->tDesc,
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tPostBG1Layout)->tDesc
        }
    };
    ptAppData->tPostProcessShader = gptGfx->create_compute_shader(ptDevice, &tPostProcessShaderDesc);

    plShaderDesc tSkyShaderDesc = {
        .pcDebugName = "sky",
        .tVertexShader = gptShader->load_glsl("sky.vert", "main", NULL, NULL),
        .tFragmentShader = gptShader->load_glsl("sky.frag", "main", NULL, NULL),
        .tGraphicsState = {
            .bDepthWriteEnabled =  false,
            .eDepthMode =          PL_COMPARE_MODE_ALWAYS,
            .eCullMode =           PL_CULL_MODE_NONE,
            .bWireframe =          false,
            .bDepthClampEnabled =  false,
            .bStencilTestEnabled = false,
            .eStencilMode =        PL_COMPARE_MODE_ALWAYS,
            .uStencilRef =         255,
            .uStencilMask =        255,
            .eStencilOpFail =      PL_STENCIL_OP_KEEP,
            .eStencilOpDepthFail = PL_STENCIL_OP_KEEP,
            .eStencilOpPass =      PL_STENCIL_OP_KEEP
        },
        .atBlendStates = {
            {
                .bBlendEnabled =   false,
                .uColorWriteMask = PL_COLOR_WRITE_MASK_ALL
            }
        },
        .atBindGroupLayouts = {
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tGlobalBindGroupLayout)->tDesc,
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tSkyBG1Layout)->tDesc
        },
        .tRenderAttachmentInfo = {
            .aeColorFormats = {
                PL_FORMAT_R32G32B32A32_FLOAT
            },
            .eDepthFormat = PL_FORMAT_D32_FLOAT
        }
    };
    ptAppData->tSkyShader = gptGfx->create_shader(ptDevice, &tSkyShaderDesc);

    plShaderDesc tSceneDesc = {
        .pcDebugName = "scene",
        .tVertexShader = gptShader->load_glsl("scene.vert", "main", NULL, NULL),
        .tFragmentShader = gptShader->load_glsl("scene.frag", "main", NULL, NULL),
        .tGraphicsState = {
            .bDepthWriteEnabled =  true,
            .eDepthMode =          PL_COMPARE_MODE_GREATER_OR_EQUAL,
            .eCullMode =           PL_CULL_MODE_CULL_BACK,
            .bWireframe =          false,
            .bDepthClampEnabled =  false,
            .bStencilTestEnabled = false,
            .eStencilMode =        PL_COMPARE_MODE_ALWAYS,
            .uStencilRef =         255,
            .uStencilMask =        255,
            .eStencilOpFail =      PL_STENCIL_OP_KEEP,
            .eStencilOpDepthFail = PL_STENCIL_OP_KEEP,
            .eStencilOpPass =      PL_STENCIL_OP_KEEP
        },
        .atBlendStates = {
            {
                .bBlendEnabled =   true,
                .eSrcColorFactor = PL_BLEND_FACTOR_SRC_ALPHA,
                .eDstColorFactor = PL_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                .eColorOp =        PL_BLEND_OP_ADD,
                .eSrcAlphaFactor = PL_BLEND_FACTOR_SRC_ALPHA,
                .eDstAlphaFactor = PL_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                .eAlphaOp =        PL_BLEND_OP_ADD,
                .uColorWriteMask = PL_COLOR_WRITE_MASK_ALL
            }
        },
        .atVertexBufferLayouts = {
            {
                .atAttributes = {
                    {.eFormat = PL_VERTEX_FORMAT_FLOAT3},
                    {.eFormat = PL_VERTEX_FORMAT_FLOAT3},
                }
            }
        },
        .atBindGroupLayouts = {
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tGlobalBindGroupLayout)->tDesc,
            gptGfx->get_bind_group_layout(ptDevice, ptAppData->tSceneBG1Layout)->tDesc
        },
        .tRenderAttachmentInfo = {
            .aeColorFormats = {
                PL_FORMAT_R32G32B32A32_FLOAT
            },
            .eDepthFormat = PL_FORMAT_D32_FLOAT
        }
    };
    ptAppData->tSceneShader = gptGfx->create_shader(ptDevice, &tSceneDesc);

    plShaderDesc tShadowShaderDesc = {
        .pcDebugName = "shadow",
        .tVertexShader = gptShader->load_glsl("shadow.vert", "main", NULL, NULL),
        .tGraphicsState = {
            .bDepthWriteEnabled =  true,
            .eDepthMode =          PL_COMPARE_MODE_GREATER,
            .eCullMode =           PL_CULL_MODE_NONE,
            .bWireframe =          false,
            .bDepthClampEnabled =  false,
            .bStencilTestEnabled = false,
            .eStencilMode =        PL_COMPARE_MODE_ALWAYS,
            .uStencilRef =         255,
            .uStencilMask =        255,
            .eStencilOpFail =      PL_STENCIL_OP_KEEP,
            .eStencilOpDepthFail = PL_STENCIL_OP_KEEP,
            .eStencilOpPass =      PL_STENCIL_OP_KEEP
        },
        .atBlendStates = {
            {
                .bBlendEnabled =   false
            }
        },
        .atVertexBufferLayouts = {
            {
                .atAttributes = {
                    {.eFormat = PL_VERTEX_FORMAT_FLOAT3},
                    {.eFormat = PL_VERTEX_FORMAT_FLOAT3},
                }
            }
        },
        .tRenderAttachmentInfo = {
            .eDepthFormat = PL_FORMAT_D32_FLOAT
        }
    };
    ptAppData->tShadowShader = gptGfx->create_shader(ptDevice, &tShadowShaderDesc);
}

void
pl__update_luts(plAppData* ptAppData)
{

    plDevice* ptDevice = gptStarter->get_device();
    const uint32_t uFrameIdx = gptGfx->get_current_frame_index();

    // begin recording command buffer
    plCommandBuffer* ptCommandBuffer = gptStarter->get_command_buffer();

    // must declare resources & how they are used
    plPassResources tPassResources0 = {
        .atTextures = {
            {
                .eUsage  = PL_TEXTURE_USAGE_STORAGE,
                .eAccess = PL_PASS_RESOURCE_ACCESS_WRITE,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atTransmissionLut[uFrameIdx]
            },
            {
                .eUsage  = PL_TEXTURE_USAGE_STORAGE,
                .eAccess = PL_PASS_RESOURCE_ACCESS_WRITE,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atMultiscatterLut[uFrameIdx]
            },
            {
                .eUsage  = PL_TEXTURE_USAGE_STORAGE,
                .eAccess = PL_PASS_RESOURCE_ACCESS_WRITE,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atSkyLut[uFrameIdx]
            }
        }
    };

    // begin compute pass
    gptGfx->begin_compute_pass(ptCommandBuffer, &tPassResources0);

    // transmission lut
    plDispatch tDispatch0 = {
        .uGroupCountX = (uint32_t)ceilf(ptAppData->tTransmissionLutResolution.x / 8.0f),
        .uGroupCountY = (uint32_t)ceilf(ptAppData->tTransmissionLutResolution.y / 8.0f),
        .uGroupCountZ = 1,
        .uThreadPerGroupX = 8,
        .uThreadPerGroupY = 8,
        .uThreadPerGroupZ = 1
    };

    // vertical blur
    gptGfx->bind_compute_shader(ptCommandBuffer, ptAppData->tTransmissionLutShader);
    plBindGroupHandle atTransmissionBGs[] = {ptAppData->atGlobalBindGroup[uFrameIdx], ptAppData->atTransmissionBG1[uFrameIdx] };
    gptGfx->bind_compute_bind_groups(ptCommandBuffer, ptAppData->tTransmissionLutShader, 0, PL_ARRAYSIZE(atTransmissionBGs), atTransmissionBGs, 0, NULL);
    gptGfx->dispatch(ptCommandBuffer, 1, &tDispatch0);

    plPassResources tPassResources1 = {
        .atTextures = {
            {
                .eUsage  = PL_TEXTURE_USAGE_SAMPLED,
                .eAccess = PL_PASS_RESOURCE_ACCESS_READ,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atTransmissionLut[uFrameIdx]
            }
        }
    };

    gptGfx->intra_pass_barrier(ptCommandBuffer, PL_PIPELINE_STAGE_COMPUTE,  PL_PIPELINE_STAGE_COMPUTE, PL_BARRIER_SCOPE_ALL, &tPassResources1);

    // multiscatter lut
    plDispatch tDispatch1 = {
        .uGroupCountX = (uint32_t)ceilf(ptAppData->tMultiscatterLutResolution.x / 8.0f),
        .uGroupCountY = (uint32_t)ceilf(ptAppData->tMultiscatterLutResolution.y / 8.0f),
        .uGroupCountZ = 1,
        .uThreadPerGroupX = 8,
        .uThreadPerGroupY = 8,
        .uThreadPerGroupZ = 1
    };

    // vertical blur
    gptGfx->bind_compute_shader(ptCommandBuffer, ptAppData->tMultiscatterShader);
    plBindGroupHandle atMultiscatterBGs[] = {ptAppData->atGlobalBindGroup[uFrameIdx], ptAppData->atMultiscatterBG1[uFrameIdx] };
    gptGfx->bind_compute_bind_groups(ptCommandBuffer, ptAppData->tMultiscatterShader, 0, PL_ARRAYSIZE(atMultiscatterBGs), atMultiscatterBGs, 0, NULL);
    gptGfx->dispatch(ptCommandBuffer, 1, &tDispatch1);

    plPassResources tPassResources2 = {
        .atTextures = {
            {
                .eUsage  = PL_TEXTURE_USAGE_SAMPLED,
                .eAccess = PL_PASS_RESOURCE_ACCESS_READ,
                .eStages = PL_PIPELINE_STAGE_COMPUTE,
                .tHandle = ptAppData->atMultiscatterLut[uFrameIdx]
            }
        }
    };

    gptGfx->intra_pass_barrier(ptCommandBuffer, PL_PIPELINE_STAGE_COMPUTE,  PL_PIPELINE_STAGE_COMPUTE, PL_BARRIER_SCOPE_ALL, &tPassResources2);

    plDispatch tDispatch3 = {
        .uGroupCountX = (uint32_t)ceilf(ptAppData->tSkyLutResolution.x / 8.0f),
        .uGroupCountY = (uint32_t)ceilf(ptAppData->tSkyLutResolution.y / 8.0f),
        .uGroupCountZ = 1,
        .uThreadPerGroupX = 8,
        .uThreadPerGroupY = 8,
        .uThreadPerGroupZ = 1
    };

    // vertical blur
    gptGfx->bind_compute_shader(ptCommandBuffer, ptAppData->tSkyViewLutShader);
    plBindGroupHandle atSkyLutBGs[] = {ptAppData->atGlobalBindGroup[uFrameIdx], ptAppData->atSkyLutBG1[uFrameIdx] };
    gptGfx->bind_compute_bind_groups(ptCommandBuffer, ptAppData->tSkyViewLutShader, 0, PL_ARRAYSIZE(atSkyLutBGs), atSkyLutBGs, 0, NULL);

    gptGfx->dispatch(ptCommandBuffer, 1, &tDispatch3);
    // gptGfx->producer_barrier(ptCommandBuffer, PL_PIPELINE_STAGE_COMPUTE, PL_PIPELINE_STAGE_FRAGMENT, PL_BARRIER_SCOPE_ALL);

    // end compute pass
    gptGfx->end_compute_pass(ptCommandBuffer);

    // end recording, submit, & wait
    gptStarter->submit_command_buffer(ptCommandBuffer);
}

void
pl__load_apis(plApiRegistryI* ptApiRegistry)
{
    gptIO      = pl_get_api_latest(ptApiRegistry, plIOI);
    gptWindows = pl_get_api_latest(ptApiRegistry, plWindowI);
    gptGfx     = pl_get_api_latest(ptApiRegistry, plGraphicsI);
    gptShader  = pl_get_api_latest(ptApiRegistry, plShaderI);
    gptImage   = pl_get_api_latest(ptApiRegistry, plImageI);
    gptFile    = pl_get_api_latest(ptApiRegistry, plFileI);
    gptStarter = pl_get_api_latest(ptApiRegistry, plStarterI);
    gptDraw    = pl_get_api_latest(ptApiRegistry, plDrawI);
    gptUI      = pl_get_api_latest(ptApiRegistry, plUiI);
    gptCamera  = pl_get_api_latest(ptApiRegistry, plCameraI);
}

//-----------------------------------------------------------------------------
// [SECTION] unity build
//-----------------------------------------------------------------------------

#define PL_STL_IMPLEMENTATION
#include "pl_stl.h"

#define PL_MEMORY_IMPLEMENTATION
#include "pl_memory.h"

#define STB_SPRINTF_IMPLEMENTATION
#include "stb_sprintf.h"