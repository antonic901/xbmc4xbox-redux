/*
*      Copyright (C) 2005-2008 Team XBMC
*      http://www.xbmc.org
*
*  This Program is free software; you can redistribute it and/or modify
*  it under the terms of the GNU General Public License as published by
*  the Free Software Foundation; either version 2, or (at your option)
*  any later version.
*
*  This Program is distributed in the hope that it will be useful,
*  but WITHOUT ANY WARRANTY; without even the implied warranty of
*  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
*  GNU General Public License for more details.
*
*  You should have received a copy of the GNU General Public License
*  along with XBMC; see the file COPYING.  If not, write to
*  the Free Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.
*  http://www.gnu.org/copyleft/gpl.html
*
*/

#include "Texture.h"

#include "DDSImage.h"
#include "ServiceBroker.h"
#include "filesystem/File.h"
#include "imagefactory.h"
#include "settings/AdvancedSettings.h"
#include "settings/SettingsComponent.h"
#include "utils/URIUtils.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"

#include <algorithm>
#include <boost/move/make_unique.hpp>
#include <climits>
#include <cstring>
#include <malloc.h>

namespace
{
void LimitImageSize(unsigned int& width, unsigned int& height)
{
  const unsigned int limit = CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize();
  width = width ? std::min(width, limit) : limit;
  height = height ? std::min(height, limit) : limit;
}
}

CTexture::CTexture(unsigned int width, unsigned int height, unsigned int format,
                   IDirect3DTexture8* texture, IDirect3DPalette8* palette, bool packed)
  : m_texture(texture), m_palette(palette), m_hasAlpha(true), m_ownsPixels(false), m_packed(packed)
{
  Allocate(width, height, format);
  if (m_texture)
    GetTextureInfo();
}

CTexture::~CTexture()
{
  FreeCpuPixels();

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
}

boost::movelib::unique_ptr<CTexture> CTexture::CreateTexture(unsigned int width,
                                                             unsigned int height,
                                                             unsigned int format)
{
  return boost::movelib::make_unique<CTexture>(width, height, format);
}

void CTexture::FreeCpuPixels()
{
  if (m_ownsPixels)
  {
    _aligned_free(m_pixels);
    m_ownsPixels = false;
  }
  m_pixels = NULL;
}

void CTexture::Allocate(unsigned int width, unsigned int height, unsigned int format)
{
  FreeCpuPixels();
  m_imageWidth = m_originalWidth = width;
  m_imageHeight = m_originalHeight = height;
  m_format = format;
  m_pitch = 0;
  m_size = 0;
  m_orientation = 0;

  m_textureWidth = m_imageWidth;
  m_textureHeight = m_imageHeight;
  m_texCoordsArePixels = false;
}

bool CTexture::LockTexture()
{
  D3DSURFACE_DESC desc;
  D3DLOCKED_RECT rect;
  if (!m_texture || m_texture->GetLevelDesc(0, &desc) != D3D_OK ||
      m_texture->LockRect(0, &rect, NULL, 0) != D3D_OK)
    return false;

  m_textureWidth = desc.Width;
  m_textureHeight = desc.Height;
  m_size = desc.Size;
  m_texCoordsArePixels = desc.Format == D3DFMT_LIN_A8R8G8B8;
  m_pitch = rect.Pitch;
  m_pixels = static_cast<unsigned char*>(rect.pBits);
  return true;
}

bool CTexture::GetTextureInfo()
{
  if (!LockTexture())
    return false;

  m_texture->UnlockRect(0);
  return true;
}

bool CTexture::CreateAndLockLinearTexture(unsigned int width, unsigned int height)
{
  CGraphicContext& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  const unsigned int limit = gfx.GetMaxTextureSize();
  if (m_texture || m_packed || !width || !height || width > limit || height > limit)
    return false;

  if (gfx.Get3DDevice()->CreateTexture(width, height, 1, 0, D3DFMT_LIN_A8R8G8B8,
                                       D3DPOOL_MANAGED, &m_texture) != D3D_OK)
    return false;

  Allocate(width, height, XB_FMT_A8R8G8B8);
  if (LockTexture())
  {
    if (m_pixels && m_pitch >= width * 4 && m_size / m_pitch >= height)
      return true;
    m_texture->UnlockRect(0);
  }
  SAFE_RELEASE(m_texture);
  Allocate(0, 0, XB_FMT_A8R8G8B8);
  return false;
}

boost::movelib::unique_ptr<CTexture> CTexture::LoadFromFile(const std::string& texturePath,
                                                            unsigned int idealWidth,
                                                            unsigned int idealHeight,
                                                            bool autoRotate,
                                                            Storage storage)
{
  // Image processing needs BGRA pixels and cannot consume a DXT1 sidecar.
  if (storage == GPU_TEXTURE &&
      CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_useDDSFanart)
  {
    const std::string ddsPath = URIUtils::ReplaceExtension(texturePath, ".dds");
    if (XFILE::CFile::Exists(ddsPath))
    {
      boost::movelib::unique_ptr<CTexture> texture = CreateTexture();
      if (texture->LoadDDS(ddsPath))
        return boost::move(texture);

      CLog::Log(LOGDEBUG, "Could not load DDS fanart %s", CURL::GetRedacted(ddsPath).c_str());
    }
  }

  LimitImageSize(idealWidth, idealHeight);
  boost::movelib::unique_ptr<IImage> image(ImageFactory::CreateLoader(texturePath));
  boost::movelib::unique_ptr<CTexture> texture = CreateTexture();
  if (image && image->LoadImageFromFile(texturePath, idealWidth, idealHeight) &&
      texture->LoadFromImage(*image, autoRotate, storage))
    return boost::move(texture);

  CLog::Log(LOGDEBUG, "Could not load texture %s", CURL::GetRedacted(texturePath).c_str());
  return boost::movelib::unique_ptr<CTexture>();
}

boost::movelib::unique_ptr<CTexture> CTexture::LoadFromFileInMemory(unsigned char* buffer,
                                                                    size_t bufferSize,
                                                                    const std::string& mimeType,
                                                                    unsigned int idealWidth,
                                                                    unsigned int idealHeight)
{
  if (!buffer || !bufferSize || bufferSize > INT_MAX)
    return boost::movelib::unique_ptr<CTexture>();

  LimitImageSize(idealWidth, idealHeight);
  boost::movelib::unique_ptr<IImage> image(ImageFactory::CreateLoaderFromMimeType(mimeType));
  boost::movelib::unique_ptr<CTexture> texture = CreateTexture();
  if (image && image->LoadImageFromMemory(buffer, bufferSize, idealWidth, idealHeight) &&
      texture->LoadFromImage(*image, false, GPU_TEXTURE))
    return boost::move(texture);

  return boost::movelib::unique_ptr<CTexture>();
}

bool CTexture::LoadFromImage(IImage& image, bool autoRotate, Storage storage)
{
  if (storage == CPU_PIXELS)
  {
    // The thumbnail encoder reads these pixels on the CPU. Xbox texture memory
    // is write-combined, so decode into cacheable RAM with swscale's alignment.
    if (!image.Width() || !image.Height() || image.Width() > (INT_MAX - 31) / 4)
      return false;
    Allocate(image.Width(), image.Height(), XB_FMT_A8R8G8B8);
    m_pitch = (m_imageWidth * 4 + 31) & ~31U;
    if (m_imageHeight > (INT_MAX - 32) / m_pitch)
      return false;
    m_size = m_pitch * m_imageHeight;
    m_pixels = static_cast<unsigned char*>(_aligned_malloc(m_size + 32, 32));
    if (!m_pixels)
      return false;
    m_ownsPixels = true;
  }
  else if (!CreateAndLockLinearTexture(image.Width(), image.Height()))
    return false;

  // The Xbox linear surface can have padding at the end of each scanline.
  const bool decoded = image.Decode(m_pixels, m_imageWidth, m_imageHeight, m_pitch, m_format);
  if (m_texture)
    m_texture->UnlockRect(0);
  if (!decoded)
    return false;

  m_originalWidth = image.originalWidth();
  m_originalHeight = image.originalHeight();
  m_hasAlpha = image.hasAlpha();
  if (autoRotate && image.Orientation())
    m_orientation = image.Orientation() - 1;
  return true;
}

bool CTexture::LoadFromMemory(unsigned int width, unsigned int height, unsigned int pitch,
                              unsigned int format, bool hasAlpha, const unsigned char* pixels)
{
  if (!pixels || format != XB_FMT_A8R8G8B8 || !height || width > UINT_MAX / 4)
    return false;

  const unsigned int rowBytes = width * 4;
  if (!pitch)
    pitch = rowBytes;
  if (pitch < rowBytes || pitch > UINT_MAX / height || !CreateAndLockLinearTexture(width, height))
    return false;

  for (unsigned int y = 0; y < height; ++y)
    memcpy(m_pixels + y * m_pitch, pixels + y * pitch, rowBytes);

  m_texture->UnlockRect(0);
  m_hasAlpha = hasAlpha;
  return true;
}

bool CTexture::LoadDDS(const std::string& path)
{
  // Xbox fanart is already padded to power-of-two dimensions and encoded as DXT1.
  CDDSImage image;
  if (!image.ReadFile(path))
    return false;

  Allocate(image.GetWidth(), image.GetHeight(), image.GetFormat());
  m_originalWidth = image.GetOrgWidth();
  m_originalHeight = image.GetOrgHeight();

  CGraphicContext& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  if (gfx.Get3DDevice()->CreateTexture(m_imageWidth, m_imageHeight, 1, 0, D3DFMT_DXT1,
                                       D3DPOOL_MANAGED, &m_texture) != D3D_OK || !LockTexture())
    return false;

  const bool fits = image.GetSize() > 0 && image.GetSize() <= m_size;
  if (fits)
    memcpy(m_pixels, image.GetData(), image.GetSize());
  m_texture->UnlockRect(0);
  return fits;
}

bool CTexture::LoadPaletted(unsigned int width, unsigned int height, unsigned int pitch,
                            unsigned int format, const unsigned char* pixels,
                            IDirect3DPalette8* palette)
{
  Allocate(width, height, format);
  m_palette = palette;

  CGraphicContext& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  if (D3DXCreateTexture(gfx.Get3DDevice(), PadPow2(width), PadPow2(height), 1, 0, D3DFMT_P8,
                        D3DPOOL_MANAGED, &m_texture) != D3D_OK || !LockTexture())
    return false;

  RECT rc = {0, 0, width, height};
  POINT pt = {0, 0};
  XGSwizzleRect(pixels, pitch, &rc, m_pixels, m_textureWidth, m_textureHeight, &pt, 1);
  m_texture->UnlockRect(0);
  return true;
}

unsigned int CTexture::PadPow2(unsigned int x)
{
  --x;
  x |= x >> 1;
  x |= x >> 2;
  x |= x >> 4;
  x |= x >> 8;
  x |= x >> 16;
  return ++x;
}

bool CTexture::HasAlpha() const
{
  return m_hasAlpha;
}
