/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "GUIFontTTF.h"

class CGUIFontTTFDX8 : public CGUIFontTTF
{
public:
  explicit CGUIFontTTFDX8(const std::string& fontIdent);

  virtual bool FirstBegin();
  virtual void Draw(const float* x,
                    const float* y,
                    const float* z,
                    const CRect& texture,
                    UTILS::COLOR::Color color);
  virtual void LastEnd();

protected:
  virtual boost::movelib::unique_ptr<CTexture> ReallocTexture(unsigned int& newHeight);
  virtual bool CopyCharToTexture(FT_BitmapGlyph bitGlyph,
                                 unsigned int x1,
                                 unsigned int y1,
                                 unsigned int x2,
                                 unsigned int y2);

private:
  int m_numCharactersRendered;
};
