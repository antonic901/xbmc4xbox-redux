/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "RenderSystemXbox.h"

#include "Util.h"
#include "XBVideoConfig.h"
#include "utils/MathUtils.h"
#include "utils/log.h"

static void WaitCallback(DWORD flags)
{
#ifndef PROFILE
  // if cpu is far ahead of gpu, sleep instead of yield
  if (flags & D3DWAIT_PRESENT)
    while (D3DDevice::GetPushDistance(D3DDISTANCE_FENCES_TOWAIT) > 0)
      Sleep(1);
  else if (flags & (D3DWAIT_OBJECTLOCK | D3DWAIT_BLOCKONFENCE | D3DWAIT_BLOCKUNTILIDLE))
    while (D3DDevice::GetPushDistance(D3DDISTANCE_FENCES_TOWAIT) > 1)
      Sleep(1);
#endif
}

CRenderSystemXbox::CRenderSystemXbox() : CRenderSystemBase(), m_stateBlock(0xffffffff)
{
  m_maxTextureSize = 4096;
  ZeroMemory(&m_d3dpp, sizeof(m_d3dpp));
  m_d3dpp.BackBufferWidth = 720;
  m_d3dpp.BackBufferHeight = 576;
  m_d3dpp.BackBufferFormat = D3DFMT_LIN_A8R8G8B8;
  m_d3dpp.BackBufferCount = 2;
  m_d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
#ifdef PROFILE
  m_d3dpp.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
#else
  m_d3dpp.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_ONE;
#endif

  m_pD3D = NULL;
  m_pd3dDevice = NULL;
  m_pBackBuffer = NULL;
}

CRenderSystemXbox::~CRenderSystemXbox()
{
  DestroyRenderSystem();
}

bool CRenderSystemXbox::InitRenderSystem()
{
  // Create the Direct3D object
  if ((m_pD3D = Direct3DCreate8(D3D_SDK_VERSION)) == NULL)
  {
    CLog::Log(LOGFATAL, "%s: Unable to create Direct3D!", __FUNCTION__);
    return false;
  }

  // List available video modes
  g_videoConfig.GetModes(m_pD3D);

  // Init the present parameters with values that are supported
  g_videoConfig.GetInitialMode(m_pD3D, &m_d3dpp);
  m_d3dpp.Flags |= D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
  m_d3dpp.FullScreen_RefreshRateInHz = 0;

  #define D3DCREATE_MULTITHREADED 0

  if (FAILED(m_pD3D->CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_MULTITHREADED | D3DCREATE_HARDWARE_VERTEXPROCESSING, &m_d3dpp, &m_pd3dDevice)))
  {
    // try software vertex processing
    if (FAILED(m_pD3D->CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_MULTITHREADED | D3DCREATE_SOFTWARE_VERTEXPROCESSING, &m_d3dpp, &m_pd3dDevice)))
    {
      // and slow as arse reference processing
      if (FAILED(m_pD3D->CreateDevice(0, D3DDEVTYPE_REF, NULL, D3DCREATE_MULTITHREADED | D3DCREATE_SOFTWARE_VERTEXPROCESSING, &m_d3dpp, &m_pd3dDevice)))
      {
        CLog::Log(LOGFATAL, "%s: Could not create D3D device!", __FUNCTION__);
        CLog::Log(LOGFATAL, " width/height:(%ix%i)" , m_d3dpp.BackBufferWidth, m_d3dpp.BackBufferHeight);
        CLog::Log(LOGFATAL, " refreshrate:%i" , m_d3dpp.FullScreen_RefreshRateInHz);

        if (m_d3dpp.Flags & D3DPRESENTFLAG_WIDESCREEN)
          CLog::Log(LOGFATAL, " 16:9 widescreen");
        else
          CLog::Log(LOGFATAL, " 4:3");

        if (m_d3dpp.Flags & D3DPRESENTFLAG_INTERLACED)
          CLog::Log(LOGFATAL, " interlaced");
        if (m_d3dpp.Flags & D3DPRESENTFLAG_PROGRESSIVE)
          CLog::Log(LOGFATAL, " progressive");

        return false;
      }
    }
  }

  CaptureStateBlock();
  SetScissors(CRect(0, 0, m_d3dpp.BackBufferWidth, m_d3dpp.BackBufferHeight));

  m_pd3dDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
  m_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
  CUtil::InitGamma();

  m_pd3dDevice->SetWaitCallback(WaitCallback);

  m_bRenderCreated = true;
  return true;
}

bool CRenderSystemXbox::DestroyRenderSystem()
{
  if (m_stateBlock != 0xffffffff)
  {
    m_pd3dDevice->DeleteStateBlock(m_stateBlock);
    m_stateBlock = 0xffffffff;
  }
  m_bRenderCreated = false;

  return true;
}

bool CRenderSystemXbox::BeginRender()
{
  if (!m_bRenderCreated)
    return false;

  m_pd3dDevice->BeginScene();

  return true;
}

bool CRenderSystemXbox::EndRender()
{
  if (!m_bRenderCreated)
    return false;

  m_pd3dDevice->EndScene();

  return true;
}

void CRenderSystemXbox::PresentRender(bool rendered, bool videoLayer)
{
  if (m_bRenderCreated)
    PresentRenderImpl(rendered);
}

bool CRenderSystemXbox::ClearBuffers(UTILS::COLOR::Color color)
{
  if (!m_bRenderCreated)
    return false;

  // Xbox Clear ignores SetScissors, so pass the dirty region explicitly.
  return SUCCEEDED(m_pd3dDevice->Clear(1, &m_scissors, D3DCLEAR_TARGET, color, 1.0f, 0));
}

void CRenderSystemXbox::SetViewPort(const CRect& viewPort)
{
  D3DVIEWPORT8 viewport;
  viewport.X = static_cast<DWORD>(viewPort.x1);
  viewport.Y = static_cast<DWORD>(viewPort.y1);
  viewport.Width = static_cast<DWORD>(viewPort.Width());
  viewport.Height = static_cast<DWORD>(viewPort.Height());
  viewport.MinZ = 0.0f;
  viewport.MaxZ = 1.0f;
  m_pd3dDevice->SetViewport(&viewport);
}

void CRenderSystemXbox::SetScissors(const CRect& rect)
{
  if (!m_pd3dDevice)
    return;

  m_scissors.x1 = MathUtils::round_int(rect.x1);
  m_scissors.y1 = MathUtils::round_int(rect.y1);
  m_scissors.x2 = MathUtils::round_int(rect.x2);
  m_scissors.y2 = MathUtils::round_int(rect.y2);

  // Xbox exclusive scissors mask the four regions outside the dirty rectangle.
  // See https://github.com/antonic901/xbmc4xbox-redux/issues/161
  const LONG width = m_d3dpp.BackBufferWidth;
  const LONG height = m_d3dpp.BackBufferHeight;
  D3DRECT scissors[] = {
      {0, 0, width, m_scissors.y1},
      {0, m_scissors.y2, width, height},
      {0, m_scissors.y1, m_scissors.x1, m_scissors.y2},
      {m_scissors.x2, m_scissors.y1, width, m_scissors.y2}};

  DWORD count = 0;
  for (size_t i = 0; i < sizeof(scissors) / sizeof(scissors[0]); ++i)
  {
    if (scissors[i].x1 < scissors[i].x2 && scissors[i].y1 < scissors[i].y2)
      scissors[count++] = scissors[i];
  }

  if (count > 0)
    m_pd3dDevice->SetScissors(count, TRUE, scissors);
  else
    m_pd3dDevice->SetScissors(0, FALSE, NULL);
}

void CRenderSystemXbox::CaptureStateBlock()
{
  if (m_stateBlock != 0xffffffff)
    m_pd3dDevice->DeleteStateBlock(m_stateBlock);

  if (D3D_OK != m_pd3dDevice->CreateStateBlock(D3DSBT_PIXELSTATE, &m_stateBlock))
    m_stateBlock = 0xffffffff;
}

void CRenderSystemXbox::ApplyStateBlock()
{
  if (m_stateBlock != 0xffffffff)
    m_pd3dDevice->ApplyStateBlock(m_stateBlock);
}

void CRenderSystemXbox::SetCameraPosition(const CPoint& camera, int screenWidth, int screenHeight)
{
  const CPoint offset = camera - CPoint(screenWidth * 0.5f, screenHeight * 0.5f);
  D3DVIEWPORT8 viewport;
  m_pd3dDevice->GetViewport(&viewport);
  const float w = viewport.Width * 0.5f;
  const float h = viewport.Height * 0.5f;

  D3DXMATRIX world;
  D3DXMatrixIdentity(&world);
  m_pd3dDevice->SetTransform(D3DTS_WORLD, &world);

  D3DXMATRIX flipY, translate, view;
  D3DXMatrixScaling(&flipY, 1.0f, -1.0f, 1.0f);
  D3DXMatrixTranslation(&translate, -(viewport.X + w + offset.x), -(viewport.Y + h + offset.y),
                        2 * h);
  D3DXMatrixMultiply(&view, &translate, &flipY);
  m_pd3dDevice->SetTransform(D3DTS_VIEW, &view);

  D3DXMATRIX projection;
  D3DXMatrixPerspectiveOffCenterLH(&projection, (-w - offset.x) * 0.5f, (w - offset.x) * 0.5f,
                                   (-h + offset.y) * 0.5f, (h + offset.y) * 0.5f, h, 100 * h);
  m_pd3dDevice->SetTransform(D3DTS_PROJECTION, &projection);
}

void CRenderSystemXbox::Project(float& x, float& y, float& z)
{
  // The GUI camera maps the z = 0 plane directly to screen coordinates.
  if (z == 0.0f)
    return;

  D3DVIEWPORT8 viewport;
  D3DXMATRIX world, view, projection;
  m_pd3dDevice->GetViewport(&viewport);
  m_pd3dDevice->GetTransform(D3DTS_WORLD, &world);
  m_pd3dDevice->GetTransform(D3DTS_VIEW, &view);
  m_pd3dDevice->GetTransform(D3DTS_PROJECTION, &projection);

  const D3DXVECTOR3 point(x, y, z);
  D3DXVECTOR3 projected;
  D3DXVec3Project(&projected, &point, &viewport, &projection, &view, &world);
  x = projected.x;
  y = projected.y;
  z = 0.0f;
}
