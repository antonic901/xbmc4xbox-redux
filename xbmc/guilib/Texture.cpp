/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Texture.h"

#include "DDSImage.h"
#include "ServiceBroker.h"
#include "filesystem/File.h"
#include "pictures/DllImageLib.h"
#include "settings/AdvancedSettings.h"
#include "settings/SettingsComponent.h"
#include "utils/JpegIO.h"
#include "utils/URIUtils.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"

#include <algorithm>
#include <cstring>
#include <exception>
#include <utility>

/************************************************************************/
/*                                                                      */
/************************************************************************/
CTexture::CTexture(unsigned int width, unsigned int height, XB_FMT format)
  : m_hasAlpha(true), m_mipmapping(false), m_scalingMethod(LINEAR), m_bCacheMemory(false)
{
  m_pixels = NULL;
  m_loadedToGPU = false;
  Allocate(width, height, format);
}

CTexture::~CTexture()
{
}

void CTexture::Allocate(unsigned int width, unsigned int height, XB_FMT format)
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

void CTexture::Update(unsigned int width,
                      unsigned int height,
                      unsigned int pitch,
                      XB_FMT format,
                      const unsigned char* pixels,
                      bool loadToGPU)
{
  if (pixels == NULL)
    return;

  if (format & XB_FMT_DXT_MASK)
    return;

  Allocate(width, height, format);

  if (m_pixels == NULL)
    return;

  unsigned int srcPitch = pitch ? pitch : GetPitch(width);
  unsigned int srcRows = GetRows(height);
  unsigned int dstPitch = GetPitch();
  unsigned int dstRows = GetRows(m_textureHeight);

  if (m_format == XB_FMT_RGB8)
  {
    for (unsigned int y = 0; y < srcRows && y < dstRows; y++)
    {
      unsigned char *dst2 = m_pixels + y * dstPitch;
      const unsigned char *src2 = pixels + y * srcPitch;
      for (unsigned int x = 0; x < m_imageWidth; x++, dst2 += 4, src2 += 3)
      {
        dst2[0] = src2[2];
        dst2[1] = src2[1];
        dst2[2] = src2[0];
        dst2[3] = 0xff;
      }
    }
    m_format = XB_FMT_A8R8G8B8;
  }
  else if (srcPitch == dstPitch)
    memcpy(m_pixels, pixels, srcPitch * std::min(srcRows, dstRows));
  else
  {
    const unsigned char *src = pixels;
    unsigned char* dst = m_pixels;
    for (unsigned int y = 0; y < srcRows && y < dstRows; y++)
    {
      memcpy(dst, src, std::min(srcPitch, dstPitch));
      src += srcPitch;
      dst += dstPitch;
    }
  }
  ClampToEdge();

  if (loadToGPU)
    LoadToGPU();
}

void CTexture::ClampToEdge()
{
  if (m_pixels == NULL)
    return;

  unsigned int imagePitch = GetPitch(m_imageWidth);
  unsigned int imageRows = GetRows(m_imageHeight);
  unsigned int texturePitch = GetPitch(m_textureWidth);
  unsigned int textureRows = GetRows(m_textureHeight);
  if (imagePitch < texturePitch)
  {
    unsigned int blockSize = GetBlockSize();
    unsigned char *src = m_pixels + imagePitch - blockSize;
    unsigned char *dst = m_pixels;
    for (unsigned int y = 0; y < imageRows; y++)
    {
      for (unsigned int x = imagePitch; x < texturePitch; x += blockSize)
        memcpy(dst + x, src, blockSize);
      src += GetPitch();
      dst += GetPitch();
    }
  }

  if (imageRows < textureRows)
  {
    unsigned char *dst = m_pixels + imageRows * GetPitch();
    for (unsigned int y = imageRows; y < textureRows; y++)
    {
      memcpy(dst, dst - GetPitch(), texturePitch);
      dst += GetPitch();
    }
  }
}

boost::movelib::unique_ptr<CTexture> CTexture::LoadFromFile(const std::string& texturePath,
                                                            unsigned int idealWidth,
                                                            unsigned int idealHeight,
                                                            bool requirePixels,
                                                            bool autoRotate)
{
  boost::movelib::unique_ptr<CTexture> texture = CTexture::CreateTexture();
  if (texture->LoadFromFileInternal(texturePath, idealWidth, idealHeight, requirePixels, autoRotate))
    return boost::move(texture);
  return boost::movelib::unique_ptr<CTexture>();
}

boost::movelib::unique_ptr<CTexture> CTexture::LoadFromFileInMemory(unsigned char* buffer,
                                                                    size_t bufferSize,
                                                                    const std::string& mimeType,
                                                                    unsigned int idealWidth,
                                                                    unsigned int idealHeight)
{
  boost::movelib::unique_ptr<CTexture> texture = CTexture::CreateTexture();
  if (texture->LoadFromFileInMem(buffer, bufferSize, mimeType, idealWidth, idealHeight))
    return boost::move(texture);
  return boost::movelib::unique_ptr<CTexture>();
}

bool CTexture::LoadFromFileInternal(const std::string& texturePath,
                                    unsigned int maxWidth,
                                    unsigned int maxHeight,
                                    bool requirePixels,
                                    bool autoRotate)
{
  unsigned int width = maxWidth ? std::min(maxWidth, (unsigned int)CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize()) : (unsigned int)CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize();
  unsigned int height = maxHeight ? std::min(maxHeight, (unsigned int)CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize()) : (unsigned int)CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize();

  /*
    DDS files are not yet generated by xbmc. This setting simply enables support required
    to render them properly. They must be created offline currently. We are currently only
    supporting DXT1 format with no mipmaps that are generated by a utility that marks them
    correctly for use by xbmc. These DDS files are pre-padded to POT to simplify/speedup
    handling.
  */
  if (!requirePixels && CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_useDDSFanart)
  {
    //If a .dds version of the image exists we load it instead.
    std::string ddsPath = URIUtils::ReplaceExtension(texturePath, ".dds");
    if (XFILE::CFile::Exists(ddsPath))
    {
      CDDSImage img;
      if (img.ReadFile(ddsPath))
      {
        /*
          GetOrgWidth() and GetOrgHeight() return the actual size of the image stored in the dds file,
          as opposed to the texture size (which is always POT)
        */
        Allocate(img.GetWidth(), img.GetHeight(), XB_FMT_DXT1);
        m_originalWidth = img.GetOrgWidth();
        m_originalHeight = img.GetOrgHeight();

        //Texture is created using GetWidth and GetHeight, which return texture size (always POT)
        if (m_pixels)
        {
          //DDS Textures are always POT and don't need decoding, just memcpy into the texture.
          memcpy(m_pixels, img.GetData(), img.GetSize());
          return true;
        }
        else
        {
          CLog::Log(LOGERROR, "%s - failed to create texture from dds image %s", __FUNCTION__, ddsPath.c_str());
          //fall through to default image loading code
        }
      }
      else
      {
        CLog::Log(LOGERROR, "%s - could not read dds image %s", __FUNCTION__, ddsPath.c_str());
        //fall through to default image loading code
      }
    }
  }

  //ImageLib is sooo sloow for jpegs. Try our own decoder first. If it fails, fall back to ImageLib.
  if (URIUtils::HasExtension(texturePath, ".jpg|.jpeg|.tbn"))
  {
    CJpegIO jpegfile;
    if (jpegfile.Open(texturePath, width, height) && jpegfile.Width() > 0 && jpegfile.Height() > 0)
      return LoadFromJpeg(jpegfile, requirePixels, autoRotate);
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

  bool success = LoadFromImage(image, autoRotate);
  dll.ReleaseImage(&image);

  return success;
}

bool CTexture::LoadFromFileInMem(unsigned char* buffer,
                                 size_t size,
                                 const std::string& mimeType,
                                 unsigned int maxWidth,
                                 unsigned int maxHeight)
{
  if (!buffer || !size)
    return false;

  unsigned int width = maxWidth ? std::min(maxWidth, (unsigned int)CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize()) : (unsigned int)CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize();
  unsigned int height = maxHeight ? std::min(maxHeight, (unsigned int)CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize()) : (unsigned int)CServiceBroker::GetWinSystem()->GetGfxContext().GetMaxTextureSize();

  //ImageLib is sooo sloow for jpegs. Try our own decoder first. If it fails, fall back to ImageLib.
  if (mimeType == "image/jpeg")
  {
    CJpegIO jpegfile;
    if (jpegfile.Read(buffer, size, maxWidth, maxHeight) && jpegfile.Width() > 0 && jpegfile.Height() > 0)
      return LoadFromJpeg(jpegfile, true, false);
  }
  DllImageLib dll;
  if (!dll.Load())
    return false;

  ImageInfo image;
  memset(&image, 0, sizeof(image));

  std::string ext = mimeType;
  int nPos = ext.find('/');
  if (nPos > -1)
    ext.erase(0, nPos + 1);

  if(!dll.LoadImageFromMemory(buffer, size, ext.c_str(), width, height, &image))
  {
    CLog::Log(LOGERROR, "Texture manager unable to load image from memory");
    return false;
  }
  bool success = LoadFromImage(image);
  dll.ReleaseImage(&image);

  return success;
}

bool CTexture::LoadFromJpeg(CJpegIO& jpegfile, bool requirePixels, bool autoRotate)
{
  const bool useL8 = !requirePixels && jpegfile.IsGrayscale();
  Allocate(((jpegfile.Width() + 3) / 4) * 4, ((jpegfile.Height() + 3) / 4) * 4,
           useL8 ? XB_FMT_L8 : XB_FMT_A8R8G8B8);
  if (m_pixels == NULL || !jpegfile.Decode(m_pixels, GetPitch(), m_format))
    return false;

  if (autoRotate && jpegfile.Orientation())
    m_orientation = jpegfile.Orientation() - 1;
  m_hasAlpha = false;
  m_originalWidth = jpegfile.OrgWidth();
  m_originalHeight = jpegfile.OrgHeight();
  m_imageWidth = jpegfile.Width();
  m_imageHeight = jpegfile.Height();
  ClampToEdge();
  return true;
}

bool CTexture::LoadFromImage(ImageInfo &image, bool autoRotate)
{
  m_hasAlpha = NULL != image.alpha;

  Allocate(image.width, image.height, XB_FMT_A8R8G8B8);
  if (m_pixels == NULL)
    return false;

  if (autoRotate && image.exifInfo.Orientation)
    m_orientation = image.exifInfo.Orientation - 1;

  m_originalWidth = image.originalwidth;
  m_originalHeight = image.originalheight;

  // CxImage aligns rows to 4 byte boundaries
  unsigned int srcPitch = ((image.width + 1)* 3 / 4) * 4;
  for (unsigned int y = 0; y < image.height; y++)
  {
    unsigned char *dst = m_pixels + y * GetPitch();
    unsigned char *src = image.texture + (image.height - 1 - y) * srcPitch;
    unsigned char *alpha = image.alpha ? image.alpha + (image.height - 1 - y) * image.width : NULL;
    for (unsigned int x = 0; x < image.width; x++)
    {
      *dst++ = *src++;
      *dst++ = *src++;
      *dst++ = *src++;
      *dst++ = (image.alpha) ? *alpha++ : 0xff;  // alpha
    }
  }
  ClampToEdge();
  return true;
}

bool CTexture::LoadFromMemory(unsigned int width,
                              unsigned int height,
                              unsigned int pitch,
                              XB_FMT format,
                              bool hasAlpha,
                              const unsigned char* pixels)
{
  if (!pixels || (format & XB_FMT_DXT_MASK))
    return false;

  m_hasAlpha = hasAlpha;
  Update(width, height, pitch, format, pixels, false);
  return m_pixels != NULL;
}

bool CTexture::LoadPaletted(unsigned int width,
                            unsigned int height,
                            unsigned int pitch,
                            XB_FMT format,
                            const unsigned char* pixels,
                            const COLOR* palette)
{
  if (pixels == NULL || palette == NULL || format != XB_FMT_A8R8G8B8)
    return false;

  Allocate(width, height, format);
  if (m_pixels == NULL)
    return false;

  for (unsigned int y = 0; y < m_imageHeight; y++)
  {
    unsigned char *dest = m_pixels + y * GetPitch();
    const unsigned char *src = pixels + y * pitch;
    for (unsigned int x = 0; x < m_imageWidth; x++)
    {
      COLOR col = palette[*src++];
      *dest++ = col.b;
      *dest++ = col.g;
      *dest++ = col.r;
      *dest++ = col.x;
    }
  }
  ClampToEdge();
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

bool CTexture::SwapBlueRed(unsigned char* pixels,
                           unsigned int height,
                           unsigned int pitch,
                           unsigned int elements,
                           unsigned int offset)
{
  if (!pixels) return false;
  unsigned char *dst = pixels;
  for (unsigned int y = 0; y < height; y++)
  {
    dst = pixels + (y * pitch);
    for (unsigned int x = 0; x < pitch; x+=elements)
      std::swap(dst[x+offset], dst[x+2+offset]);
  }
  return true;
}

unsigned int CTexture::GetPitch(unsigned int width) const
{
  switch (m_format)
  {
  case XB_FMT_DXT1:
    return ((width + 3) / 4) * 8;
  case XB_FMT_DXT3:
  case XB_FMT_DXT5:
  case XB_FMT_DXT5_YCoCg:
    return ((width + 3) / 4) * 16;
  case XB_FMT_A8:
  case XB_FMT_L8:
    return width;
  case XB_FMT_RGB8:
    return (((width + 1)* 3 / 4) * 4);
  case XB_FMT_RGBA8:
  case XB_FMT_A8R8G8B8:
  default:
    return width*4;
  }
}

unsigned int CTexture::GetRows(unsigned int height) const
{
  switch (m_format)
  {
  case XB_FMT_DXT1:
    return (height + 3) / 4;
  case XB_FMT_DXT3:
  case XB_FMT_DXT5:
  case XB_FMT_DXT5_YCoCg:
    return (height + 3) / 4;
  default:
    return height;
  }
}

unsigned int CTexture::GetBlockSize() const
{
  switch (m_format)
  {
  case XB_FMT_DXT1:
    return 8;
  case XB_FMT_DXT3:
  case XB_FMT_DXT5:
  case XB_FMT_DXT5_YCoCg:
    return 16;
  case XB_FMT_A8:
  case XB_FMT_L8:
    return 1;
  default:
    return 4;
  }
}

bool CTexture::HasAlpha() const
{
  return m_hasAlpha;
}

void CTexture::SetMipmapping()
{
  m_mipmapping = true;
}

bool CTexture::IsMipmapped() const
{
  return m_mipmapping;
}
