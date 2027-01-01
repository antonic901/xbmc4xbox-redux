/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "SlideShowPicture.h"

class CTexture;

class CSlideShowPicDX8 : public CSlideShowPic
{
public:
  CSlideShowPicDX8() {}
  virtual ~CSlideShowPicDX8() {}

protected:
  virtual void Render(float* x, float* y, CTexture* pTexture, UTILS::COLOR::Color color);
};
