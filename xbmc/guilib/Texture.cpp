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
#include "utils/log.h"
#include "utils/URIUtils.h"
#include "pictures/DllImageLib.h"
#include "DDSImage.h"
#include "utils/JpegIO.h"
#include "settings/AdvancedSettings.h"
#include "settings/SettingsComponent.h"
#include "windowing/GraphicContext.h"
#include "filesystem/File.h"

#include <algorithm>
#include <boost/move/make_unique.hpp>
#include <new>

/************************************************************************/
/*                                                                      */
/************************************************************************/
CTexture::CTexture(unsigned int width, unsigned int height, unsigned int format, IDirect3DTexture8* texture /* = NULL */, IDirect3DPalette8* palette /* = NULL */, bool packed /* = false */)
 : m_hasAlpha( true ),
   m_packed( packed )
{
  m_pixels = NULL;
  m_texture = texture;
  m_palette = palette;
  Allocate(width, height, format);
  if (m_texture)
    GetTextureInfo();
}

CTexture::~CTexture()
{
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

void CTexture::Allocate(unsigned int width, unsigned int height, unsigned int format)
{
  m_imageWidth = m_originalWidth = width;
  m_imageHeight = m_originalHeight = height;
  m_format = format;
  m_pitch = 0;
  m_orientation = 0;

  m_textureWidth = m_imageWidth;
  m_textureHeight = m_imageHeight;
  m_texCoordsArePixels = false;
}

bool CTexture::GetTextureInfo()
{
  if (!m_texture)
    return false;

  D3DSURFACE_DESC desc;
  if (m_texture->GetLevelDesc(0, &desc) != D3D_OK)
    return false;

  m_textureWidth = desc.Width;
  m_textureHeight = desc.Height;
  m_texCoordsArePixels = desc.Format == D3DFMT_LIN_A8R8G8B8;

  // XPR resources are registered after construction. Only their size is
  // needed for memory accounting, and their texels need no CPU access.
  if (m_packed && desc.Size && desc.Height)
  {
    if (desc.Format == D3DFMT_DXT1)
      m_format = XB_FMT_DXT1;
    else if (desc.Format == D3DFMT_DXT3)
      m_format = XB_FMT_DXT3;
    else if (desc.Format == D3DFMT_DXT5)
      m_format = XB_FMT_DXT5;
    m_pitch = desc.Size / GetRows();
    return true;
  }

  if (!LockTexture())
    return false;
  m_texture->UnlockRect(0);
  return true;
}

bool CTexture::LockTexture()
{
  D3DLOCKED_RECT lr;
  if (m_texture->LockRect(0, &lr, NULL, 0) != D3D_OK)
    return false;

  m_pitch = lr.Pitch;
  m_pixels = static_cast<unsigned char*>(lr.pBits);
  return true;
}

boost::movelib::unique_ptr<CTexture> CTexture::CreatePixels(unsigned int width, unsigned int height)
{
  boost::movelib::unique_ptr<CTexture> image = boost::movelib::make_unique<CTexture>();
  if (!image->BeginPixels(width, height, CPU_PIXELS))
    return boost::movelib::unique_ptr<CTexture>();

  memset(image->GetPixels(), 0, image->GetPitch() * height);
  return boost::move(image);
}

boost::movelib::unique_ptr<CTexture> CTexture::LoadFromFile(const std::string& texturePath,
                                                          unsigned int idealWidth,
                                                          unsigned int idealHeight,
                                                          bool autoRotate,
                                                          Storage storage)
{
  boost::movelib::unique_ptr<CTexture> texture = boost::movelib::make_unique<CTexture>();
  if (texture->LoadFromFileInternal(texturePath, idealWidth, idealHeight, autoRotate, storage))
    return boost::move(texture);
  return boost::movelib::unique_ptr<CTexture>();
}

boost::movelib::unique_ptr<CTexture> CTexture::LoadFromFileInMemory(unsigned char* buffer,
                                                                  size_t bufferSize,
                                                                  const std::string& mimeType,
                                                                  unsigned int idealWidth,
                                                                  unsigned int idealHeight,
                                                                  Storage storage)
{
  boost::movelib::unique_ptr<CTexture> texture = boost::movelib::make_unique<CTexture>();
  if (texture->LoadFromFileInMem(buffer, bufferSize, mimeType, idealWidth, idealHeight, storage))
    return boost::move(texture);
  return boost::movelib::unique_ptr<CTexture>();
}

bool CTexture::LoadFromFileInternal(const std::string& texturePath, unsigned int maxWidth,
                                    unsigned int maxHeight, bool autoRotate, Storage storage)
{
  const unsigned int limit = CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize();
  const unsigned int width = maxWidth ? std::min(maxWidth, limit) : limit;
  const unsigned int height = maxHeight ? std::min(maxHeight, limit) : limit;

  // The CPU scaler and encoder require BGRA, so only renderers may use DXT1.
  if (storage == GPU_TEXTURE && CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_useDDSFanart)
  {
    const std::string ddsPath = URIUtils::ReplaceExtension(texturePath, ".dds");
    XFILE::CFile file;
    if (XFILE::CFile::Exists(ddsPath) && file.Open(ddsPath))
    {
      CDDSImage image;
      if (image.ReadHeader(file, limit))
      {
        Allocate(image.GetWidth(), image.GetHeight(), XB_FMT_DXT1);
        m_originalWidth = image.GetOrgWidth();
        m_originalHeight = image.GetOrgHeight();

        if (CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->CreateTexture(
                m_textureWidth, m_textureHeight, 1, 0, D3DFMT_DXT1, D3DPOOL_MANAGED, &m_texture) == D3D_OK &&
            m_texture && LockTexture())
        {
          const bool success =
              file.Read(m_pixels, image.GetSize()) == static_cast<ssize_t>(image.GetSize());
          m_texture->UnlockRect(0);
          if (success)
            return true;
          m_pixels = NULL;
        }
        SAFE_RELEASE(m_texture);
      }
      CLog::Log(LOGERROR, "%s - could not load DDS texture %s", __FUNCTION__, ddsPath.c_str());
    }
  }

  if (URIUtils::HasExtension(texturePath, ".jpg|.jpeg|.tbn"))
  {
    CJpegIO jpeg;
    if (jpeg.Open(texturePath, width, height))
      return LoadFromJpeg(jpeg, autoRotate, storage);
  }

  DllImageLib dll;
  if (!dll.Load())
    return false;

  ImageInfo image;
  memset(&image, 0, sizeof(image));

  if(!dll.LoadImage(texturePath.c_str(), width, height, &image))
  {
    CLog::Log(LOGERROR, "Texture manager unable to load file: %s", texturePath.c_str());
    return false;
  }

  const bool success = LoadFromImage(image, autoRotate, storage);
  dll.ReleaseImage(&image);
  return success;
}

bool CTexture::LoadFromFileInMem(unsigned char* buffer, size_t size, const std::string& mimeType,
                                 unsigned int maxWidth, unsigned int maxHeight, Storage storage)
{
  if (!buffer || !size)
    return false;

  const unsigned int limit = CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize();
  const unsigned int width = maxWidth ? std::min(maxWidth, limit) : limit;
  const unsigned int height = maxHeight ? std::min(maxHeight, limit) : limit;

  if (mimeType == "image/jpeg")
  {
    // Preserve zero hints so embedded art uses CJpegIO's configured defaults.
    CJpegIO jpeg;
    if (jpeg.Read(buffer, size, std::min(maxWidth, limit), std::min(maxHeight, limit)))
      return LoadFromJpeg(jpeg, false, storage);
  }

  DllImageLib dll;
  if (!dll.Load())
    return false;

  ImageInfo image;
  memset(&image, 0, sizeof(image));

  std::string ext = mimeType;
  const size_t nPos = ext.find('/');
  if (nPos != std::string::npos)
    ext.erase(0, nPos + 1);

  if(!dll.LoadImageFromMemory(buffer, size, ext.c_str(), width, height, &image))
  {
    CLog::Log(LOGERROR, "Texture manager unable to load image from memory");
    return false;
  }
  const bool success = LoadFromImage(image, false, storage);
  dll.ReleaseImage(&image);
  return success;
}

bool CTexture::BeginPixels(unsigned int width, unsigned int height, Storage storage)
{
  const unsigned int limit = CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize();
  if (!width || !height || width > limit || height > limit)
    return false;

  Allocate(width, height, XB_FMT_A8R8G8B8);
  if (storage == CPU_PIXELS)
  {
    // The scaler and encoder read these rows repeatedly. Keep them in cached
    // memory with aligned rows and padding for the scaler's final vector load.
    m_pitch = (width * 4 + 63) & ~63U;
    m_pixelBuffer.reset(new (std::nothrow) unsigned char[m_pitch * height + 32]);
    m_pixels = m_pixelBuffer.get();
    return m_pixels != NULL;
  }

  // Linear textures can be the exact image size. D3D supplies the row pitch.
  m_texCoordsArePixels = true;
  if (CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice()->CreateTexture(
          width, height, 1, 0, D3DFMT_LIN_A8R8G8B8, D3DPOOL_MANAGED, &m_texture) != D3D_OK ||
      !m_texture || !LockTexture())
  {
    CLog::Log(LOGERROR, "%s - unable to create or lock %ux%u texture", __FUNCTION__, width, height);
    return false;
  }
  return true;
}

bool CTexture::LoadFromJpeg(CJpegIO& jpeg, bool autoRotate, Storage storage)
{
  if (!BeginPixels(jpeg.Width(), jpeg.Height(), storage))
    return false;

  m_originalWidth = jpeg.OrgWidth();
  m_originalHeight = jpeg.OrgHeight();
  m_hasAlpha = false;
  if (autoRotate && jpeg.Orientation())
    m_orientation = jpeg.Orientation() - 1;

  const bool success = jpeg.Decode(m_pixels, m_pitch, XB_FMT_A8R8G8B8);
  if (m_texture)
    m_texture->UnlockRect(0);
  return success;
}

static inline DWORD PackBGR(const BYTE* src)
{
  return src[0] | (src[1] << 8) | (src[2] << 16);
}

bool CTexture::LoadFromImage(const ImageInfo& image, bool autoRotate, Storage storage)
{
  if (!image.texture || !BeginPixels(image.width, image.height, storage))
    return false;

  m_originalWidth = image.originalwidth;
  m_originalHeight = image.originalheight;
  m_hasAlpha = image.alpha != NULL;
  if (autoRotate && image.exifInfo.Orientation)
    m_orientation = image.exifInfo.Orientation - 1;

  // CxImage stores bottom-up padded BGR and a separate, tightly packed alpha
  // plane. Write each BGRA pixel once, in increasing destination address order.
  const unsigned int srcPitch = (image.width * 3 + 3) & ~3U;
  for (unsigned int y = 0; y < image.height; ++y)
  {
    const unsigned int row = image.height - 1 - y;
    const BYTE* src = image.texture + row * srcPitch;
    DWORD* dst = reinterpret_cast<DWORD*>(m_pixels + y * m_pitch);
    if (image.alpha)
    {
      const BYTE* alpha = image.alpha + row * image.width;
      for (unsigned int x = 0; x < image.width; ++x, src += 3)
        dst[x] = PackBGR(src) | (static_cast<DWORD>(alpha[x]) << 24);
    }
    else
    {
      for (unsigned int x = 0; x < image.width; ++x, src += 3)
        dst[x] = PackBGR(src) | 0xff000000;
    }
  }

  if (m_texture)
    m_texture->UnlockRect(0);
  return true;
}

bool CTexture::LoadPaletted(unsigned int width, unsigned int height, unsigned int pitch, unsigned int format, const unsigned char *pixels, IDirect3DPalette8 *palette)
{
  m_imageWidth = width;
  m_imageHeight = height;
  m_format = format;
  m_palette = palette;

  int w = PadPow2(width);
  int h = PadPow2(height);

  if (D3DXCreateTexture(CServiceBroker::GetWinSystem()->GetGfxContext().Get3DDevice(), w, h, 1, 0, D3DFMT_P8, D3DPOOL_MANAGED, &m_texture) == D3D_OK)
  {
    D3DLOCKED_RECT lr;
    RECT rc = { 0, 0, width, height };
    if ( D3D_OK == m_texture->LockRect( 0, &lr, &rc, 0 ))
    {
      POINT pt = { 0, 0 };
      XGSwizzleRect(pixels, pitch, &rc, lr.pBits, w, h, &pt, 1);

      m_texture->UnlockRect( 0 );
      return GetTextureInfo();
    }
  }
  return false;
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

unsigned int CTexture::GetRows(unsigned int height) const
{
  switch (m_format)
  {
  case XB_FMT_DXT1:
  case XB_FMT_DXT3:
  case XB_FMT_DXT5:
  case XB_FMT_DXT5_YCoCg:
    return (height + 3) / 4;
  default:
    return height;
  }
}

bool CTexture::HasAlpha() const
{
  return m_hasAlpha;
}
