/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "WinSystemXbox.h"

#include "ServiceBroker.h"
#include "settings/DisplaySettings.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"

boost::movelib::unique_ptr<CWinSystemBase> CWinSystemXbox::CreateWinSystem()
{
  return boost::movelib::unique_ptr<CWinSystemBase>(new CWinSystemXbox());
}

void CWinSystemXbox::PresentRenderImpl(bool rendered)
{
  m_pd3dDevice->Present(NULL, NULL, NULL, NULL);
}

bool CWinSystemXbox::CreateNewWindow(const std::string& name, bool fullScreen, RESOLUTION_INFO& res)
{
  for (int i = 0; i < RES_AUTORES; ++i)
    m_gfxContext->ResetScreenParameters(static_cast<RESOLUTION>(i));

  return true;
}

bool CWinSystemXbox::SetFullScreen(RESOLUTION res, bool forceClear, bool& reset)
{
  if (!m_bRenderCreated)
    return false;

  bool fullScreenVideo = m_gfxContext->IsFullScreenVideo();
  reset = res != m_gfxContext->GetVideoResolution();
  if (reset)
  {
    D3DPRESENT_PARAMETERS params = m_d3dpp;
    const RESOLUTION_INFO& info = CDisplaySettings::GetInstance().GetResolutionInfo(res);
    params.BackBufferWidth = info.iWidth;
    params.BackBufferHeight = info.iHeight;
    params.Flags = info.dwFlags | D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
    params.BackBufferCount =
        (res == RES_HDTV_1080i || res == RES_HDTV_720p || fullScreenVideo) ? 1 : 2;
    params.FullScreen_RefreshRateInHz = (res == RES_PAL60_4x3 || res == RES_PAL60_16x9) ? 60 : 0;
    if (FAILED(m_pd3dDevice->Reset(&params)))
    {
      CLog::Log(LOGERROR, "Unable to set resolution %i", res);
      return false;
    }
    m_d3dpp = params;
  }

  // The flicker filter needs a cleared frame to take effect.
  if (reset || forceClear)
  {
    m_pd3dDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0x00010001, 1.0f, 0);
    PresentRenderImpl(true);
  }

  const boost::shared_ptr<CSettings> settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  m_pd3dDevice->SetSoftDisplayFilter(settings->GetBool(
      fullScreenVideo ? CSettings::SETTING_VIDEOPLAYER_SOFTEN : CSettings::SETTING_VIDEOSCREEN_SOFTEN));
  m_pd3dDevice->SetFlickerFilter(settings->GetInt(
      fullScreenVideo ? CSettings::SETTING_VIDEOPLAYER_FLICKER : CSettings::SETTING_VIDEOSCREEN_FLICKERFILTER));

  return true;
}
