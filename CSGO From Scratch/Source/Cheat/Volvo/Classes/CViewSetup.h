#pragma once

#include "Matrix.h"

enum MotionBlurMode_t
{
    MOTION_BLUR_DISABLE = 1,
    MOTION_BLUR_GAME = 2,			// Game uses real-time inter-frame data
    MOTION_BLUR_SFM = 3				// Use SFM data passed in CViewSetup structure
};

class CViewSetup
{
public:
    // Viewport rect
    int x, m_nUnscaledX;
    int y, m_nUnscaledY;
    int width, m_nUnscaledWidth;
    int height, m_nUnscaledHeight;

    // Orthographic projection
    bool  m_bOrtho;
    float m_OrthoLeft, m_OrthoTop, m_OrthoRight, m_OrthoBottom;

    // Optional custom matrices
    bool         m_bCustomViewMatrix;
    matrix3x4_t  m_matCustomViewMatrix;
    bool         m_bCustomProjMatrix;
    VMatrix      m_matCustomProjMatrix;
    const void* m_pCSMVolumeCuller;

    // Camera / projection
    float  fov;              // horizontal FOV in degrees
    float  fovViewmodel;     // horizontal FOV for viewmodel
    Vector origin;           // camera world position
    Vector angles;           // camera pitch, yaw, roll
    float  zNear, zFar;
    float  zNearViewmodel, zFarViewmodel;
    float  m_flAspectRatio;  // 0.0f = derive from width/height

    // Depth of field
    float  m_flNearBlurDepth, m_flNearFocusDepth;
    float  m_flFarFocusDepth, m_flFarBlurDepth;
    float  m_flNearBlurRadius, m_flFarBlurRadius;
    int    m_nDoFQuality;

    // Motion blur
    MotionBlurMode_t m_nMotionBlurMode;
    float  m_flShutterTime;
    Vector m_vShutterOpenPosition;
    Vector m_shutterOpenAngles;
    Vector m_vShutterClosePosition;
    Vector m_shutterCloseAngles;

    // Off-center projection + bitfield flags
    float m_flOffCenterTop, m_flOffCenterBottom;
    float m_flOffCenterLeft, m_flOffCenterRight;
    bool  m_bOffCenter : 1;
    bool  m_bRenderToSubrectOfLargerScreen : 1;
    bool  m_bDoBloomAndToneMapping : 1;
    bool  m_bDoDepthOfField : 1;
    bool  m_bHDRTarget : 1;
    bool  m_bDrawWorldNormal : 1;
    bool  m_bCullFrontFaces : 1;
    bool  m_bCacheFullSceneState : 1;
    bool  m_bCSMView : 1;
};