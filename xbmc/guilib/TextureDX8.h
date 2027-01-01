/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "system.h"
#include "Texture.h"

/************************************************************************/
/*    CDX8Texture                                                       */
/************************************************************************/
class CDX8Texture : public CTexture
{
public:
  CDX8Texture(unsigned int width = 0, unsigned int height = 0, XB_FMT format = XB_FMT_UNKNOWN);
  CDX8Texture(unsigned int width, unsigned int height, IDirect3DTexture8* texture, IDirect3DPalette8* palette);
  virtual ~CDX8Texture();

  void Allocate(unsigned int width, unsigned int height, XB_FMT format);
  using CTexture::LoadPaletted;
  bool LoadPaletted(unsigned int width, unsigned int height, unsigned int pitch, XB_FMT format, const unsigned char *pixels, IDirect3DPalette8 *palette);

  void CreateTextureObject();
  void DestroyTextureObject();
  virtual void LoadToGPU();
  void BindToUnit(unsigned int unit);

  IDirect3DTexture8* GetTextureObject() const { return m_texture; }
  IDirect3DPalette8* GetPaletteObject() const { return m_palette; }

private:
  IDirect3DTexture8* m_texture;
  /* NOTICE for future:
    Note that in SDL and Win32 we already convert the paletted textures into normal textures,
    so there's no chance of having m_palette as a real palette */
  IDirect3DPalette8* m_palette;
  // true if texture is loaded from .XPR
  bool m_packed;
  D3DFORMAT GetFormat();
  // populates some general info about loaded texture (width, height, pitch etc.)
  bool GetTextureInfo();
};
