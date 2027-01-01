/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "TextureDX8.h"

#include "ServiceBroker.h"
#include "utils/log.h"
#include "windowing/WinSystem.h"

#include <xgraphics.h>

boost::movelib::unique_ptr<CTexture> CTexture::CreateTexture(unsigned int width,
                                                             unsigned int height,
                                                             XB_FMT format)
{
  return boost::movelib::unique_ptr<CTexture>(new CDX8Texture(width, height, format));
}

CDX8Texture::CDX8Texture(unsigned int width, unsigned int height, XB_FMT format)
  : CTexture(width, height, format), m_texture(NULL), m_palette(NULL), m_packed(false)
{
  CreateTextureObject();
}

CDX8Texture::CDX8Texture(unsigned int width, unsigned int height, IDirect3DTexture8* texture, IDirect3DPalette8* palette)
  : CTexture(width, height), m_texture(texture), m_palette(palette), m_packed(true)
{
  GetTextureInfo();
  LoadToGPU();
}

CDX8Texture::~CDX8Texture()
{
  DestroyTextureObject();
}

void CDX8Texture::Allocate(unsigned int width, unsigned int height, XB_FMT format)
{
  DestroyTextureObject();
  CTexture::Allocate(width, height, format);
  CreateTextureObject();
}

bool CDX8Texture::LoadPaletted(unsigned int width, unsigned int height, unsigned int pitch, XB_FMT format, const unsigned char *pixels, IDirect3DPalette8 *palette)
{
  if (!pixels || !palette)
    return false;

  DestroyTextureObject();
  CTexture::Allocate(width, height, format);
  m_palette = palette;
  m_textureWidth = PadPow2(width);
  m_textureHeight = PadPow2(height);
  CreateTextureObject();
  if (!m_pixels)
    return false;

  RECT rc = { 0, 0, width, height };
  POINT pt = { 0, 0 };
  XGSwizzleRect(pixels, pitch, &rc, m_pixels, m_textureWidth, m_textureHeight, &pt, 1);
  LoadToGPU();
  return true;
}

void CDX8Texture::CreateTextureObject()
{
  if (m_texture || !m_textureWidth || !m_textureHeight)
    return;

  LPDIRECT3DDEVICE8 device =
      static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
  if (device->CreateTexture(
          m_textureWidth, m_textureHeight, 1, 0, GetFormat(), D3DPOOL_MANAGED, &m_texture) != D3D_OK ||
      !GetTextureInfo())
  {
    CLog::Log(LOGERROR, "%s - failed to create texture for size %u x %u", __FUNCTION__, m_textureWidth, m_textureHeight);
    DestroyTextureObject();
  }
}

D3DFORMAT CDX8Texture::GetFormat()
{
  if (m_palette)
    return D3DFMT_P8;

  switch (m_format)
  {
  case XB_FMT_DXT1:
    return D3DFMT_DXT1;
  case XB_FMT_DXT3:
    return D3DFMT_DXT3;
  case XB_FMT_DXT5:
  case XB_FMT_DXT5_YCoCg:
    return D3DFMT_DXT5;
  case XB_FMT_RGB8:
  case XB_FMT_A8R8G8B8:
    return D3DFMT_LIN_A8R8G8B8;
  case XB_FMT_RGBA8:
    return D3DFMT_LIN_A8B8G8R8;
  case XB_FMT_A8:
    return D3DFMT_LIN_A8;
  case XB_FMT_L8:
    return D3DFMT_LIN_L8;
  default:
    return D3DFMT_UNKNOWN;
  }
}

bool CDX8Texture::GetTextureInfo()
{
  if (!m_texture)
    return false;

  D3DSURFACE_DESC desc;
  if (!(D3D_OK == m_texture->GetLevelDesc(0, &desc)))
    return false;

  // GetLevelDesc(...) will automatically round texture to nearest power of 2, so no need to manually call PadPow2
  m_textureWidth = (unsigned int)desc.Width;
  m_textureHeight = (unsigned int)desc.Height;
  m_texCoordsArePixels = desc.Format == D3DFMT_LIN_A8R8G8B8 || desc.Format == D3DFMT_LIN_L8 ||
                         desc.Format == D3DFMT_LIN_A8 || desc.Format == D3DFMT_LIN_A8B8G8R8;

  D3DLOCKED_RECT lr;
  if (!(D3D_OK == m_texture->LockRect(0, &lr, NULL, 0)))
    return false;

  m_pitch = (unsigned int)lr.Pitch;
  m_pixels = (unsigned char *)lr.pBits;

  return true;
}

void CDX8Texture::DestroyTextureObject()
{
  LoadToGPU();

  if (m_packed)
  {
    if (m_texture)
    {
      m_texture->BlockUntilNotBusy();
      void* Data = (void*)(*(DWORD*)(((char*)m_texture) + sizeof(D3DTexture)));
      if (Data)
        XPhysicalFree(Data);
      SAFE_DELETE_ARRAY(m_texture);
    }
    if (m_palette)
    {
      if ((m_palette->Common & D3DCOMMON_REFCOUNT_MASK) > 1)
      {
        SAFE_RELEASE(m_palette);
      }
      else
      {
        SAFE_DELETE(m_palette);
      }
    }
  }
  else
  {
    SAFE_RELEASE(m_texture);
    SAFE_RELEASE(m_palette);
  }

  m_packed = false;
  m_pixels = NULL;
  m_pitch = 0;
  m_loadedToGPU = false;
}

void CDX8Texture::LoadToGPU()
{
  if (!m_pixels || m_loadedToGPU)
    return;

  // The decoder writes directly into the locked Xbox texture.
  m_texture->UnlockRect(0);
  if (!m_bCacheMemory)
    m_pixels = NULL;

  m_loadedToGPU = true;
}

void CDX8Texture::BindToUnit(unsigned int unit)
{
  LoadToGPU();
  LPDIRECT3DDEVICE8 device =
      static_cast<LPDIRECT3DDEVICE8>(CServiceBroker::GetWinSystem()->GetHWContext());
  device->SetTexture(unit, m_texture);
}
