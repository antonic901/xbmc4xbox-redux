/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "rendering/ogxbox/RenderSystemDX.h"
#include "windowing/WinSystem.h"

class CWinSystemDX : public CWinSystemBase, public CRenderSystemDX
{
public:
  CWinSystemDX() {};
  virtual ~CWinSystemDX() {};

  // Implementation of CWinSystemBase
  virtual CRenderSystemBase *GetRenderSystem() { return this; }
  virtual bool CreateNewWindow(const std::string& name, bool fullScreen, RESOLUTION_INFO& res);
  virtual bool SetFullScreen(RESOLUTION res, bool forceClear, bool& reset);
  virtual void* GetHWContext() { return m_pd3dDevice; }

protected:
  // Implementation of CRenderSystemDX
  virtual void PresentRenderImpl(bool rendered);
};
