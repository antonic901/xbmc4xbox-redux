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

/*!
\file Texture.h
\brief
*/

#ifndef GUILIB_TEXTURE_H
#define GUILIB_TEXTURE_H

#include "system.h" // <xtl.h>, SAFE_RELEASE
#include "XBTF.h"

#include <boost/move/unique_ptr.hpp>

#include <string>

struct ImageInfo;
class CJpegIO;

/*!
\ingroup textures
\brief Base texture class, subclasses of which depend on the render spec (DX, GL etc.)
This class is not real backport from Kodi/XBMC. This class is abstraction of current way how textures are loaded by XBMC4Xbox
and it's DirectX dependant. This class export same methods just like the one from Kodi. For example CTexture::LoadFromFile
before was known as CPicture::Load.
*/
class CTexture
{

public:
  CTexture(unsigned int width = 0, unsigned int height = 0, unsigned int format = XB_FMT_A8R8G8B8,
               IDirect3DTexture8* texture = NULL, IDirect3DPalette8* palette = NULL, bool packed = false);
  virtual ~CTexture();

  // CPU_PIXELS provides linear BGRA for scaling/encoding without a D3D resource.
  enum Storage { GPU_TEXTURE, CPU_PIXELS };

  /*! \brief Create a transparent BGRA image for composing thumbnails on the CPU. */
  static boost::movelib::unique_ptr<CTexture> CreatePixels(unsigned int width, unsigned int height);

  /*! \brief Load a texture from a file
   Loads a texture from a file, restricting in size if needed based on maxHeight and maxWidth.
   Note that these are the ideal size to load at - the returned texture may be smaller or larger than these.
   \param texturePath the path of the texture to load.
   \param idealWidth the ideal width of the texture (defaults to 0, no ideal width).
   \param idealHeight the ideal height of the texture (defaults to 0, no ideal height).
   \param autoRotate whether the textures should be autorotated based on EXIF information (defaults to false).
   \param storage where to decode the image.
   \return a CTexture pointer to the created texture - NULL if the texture failed to load.
   */
  static boost::movelib::unique_ptr<CTexture> LoadFromFile(const std::string& texturePath,
                                                          unsigned int idealWidth = 0,
                                                          unsigned int idealHeight = 0,
                                                          bool autoRotate = false,
                                                          Storage storage = GPU_TEXTURE);

  /*! \brief Load a texture from a file in memory
   Loads a texture from a file in memory, restricting in size if needed based on maxHeight and maxWidth.
   Note that these are the ideal size to load at - the returned texture may be smaller or larger than these.
   \param buffer the memory buffer holding the file.
   \param bufferSize the size of buffer.
   \param mimeType the mime type of the file in buffer.
   \param idealWidth the ideal width of the texture (defaults to 0, no ideal width).
   \param idealHeight the ideal height of the texture (defaults to 0, no ideal height).
   \param storage where to decode the image.
   \return a CTexture pointer to the created texture - NULL if the texture failed to load.
   */
  static boost::movelib::unique_ptr<CTexture> LoadFromFileInMemory(unsigned char* buffer,
                                                                  size_t bufferSize,
                                                                  const std::string& mimeType,
                                                                  unsigned int idealWidth = 0,
                                                                  unsigned int idealHeight = 0,
                                                                  Storage storage = CPU_PIXELS);

  bool LoadPaletted(unsigned int width, unsigned int height, unsigned int pitch, unsigned int format, const unsigned char *pixels, IDirect3DPalette8 *palette);

  bool HasAlpha() const;

  IDirect3DTexture8* GetTextureObject() const { return m_texture; }
  IDirect3DPalette8* GetPaletteObject() const { return m_palette; }
  void SetPaletteObject(IDirect3DPalette8* palette) { m_palette = palette; }

  unsigned char* GetPixels() const { return m_pixels; }
  unsigned int GetPitch() const { return m_pitch; }
  unsigned int GetRows() const { return GetRows(m_textureHeight); }
  unsigned int GetTextureWidth() const { return m_textureWidth; }
  unsigned int GetTextureHeight() const { return m_textureHeight; }
  unsigned int GetWidth() const { return m_imageWidth; }
  unsigned int GetHeight() const { return m_imageHeight; }
  /*! \brief return the original width of the image, before scaling/cropping */
  unsigned int GetOriginalWidth() const { return m_originalWidth; }
  /*! \brief return the original height of the image, before scaling/cropping */
  unsigned int GetOriginalHeight() const { return m_originalHeight; }

  bool GetTexCoordsArePixels() const { return m_texCoordsArePixels; }
  int GetOrientation() const { return m_orientation; }
  void SetOrientation(int orientation) { m_orientation = orientation; }

  void Allocate(unsigned int width, unsigned int height, unsigned int format);
  // populates some general info about loaded texture (width, height, pitch etc.)
  bool GetTextureInfo();

  static unsigned int PadPow2(unsigned int x);

private:
  // no copy constructor
  CTexture(const CTexture &copy);

protected:
  bool LoadFromFileInMem(unsigned char* buffer, size_t size, const std::string& mimeType,
                         unsigned int maxWidth, unsigned int maxHeight, Storage storage);
  bool LoadFromFileInternal(const std::string& texturePath, unsigned int maxWidth,
                            unsigned int maxHeight, bool autoRotate, Storage storage);
  bool LoadFromJpeg(CJpegIO& jpeg, bool autoRotate, Storage storage);
  bool LoadFromImage(const ImageInfo& image, bool autoRotate, Storage storage);
  bool BeginPixels(unsigned int width, unsigned int height, Storage storage);
  bool LockTexture();
  // helpers for computation of texture parameters for compressed textures
  unsigned int GetRows(unsigned int height) const;

  unsigned int m_imageWidth;
  unsigned int m_imageHeight;
  unsigned int m_textureWidth;
  unsigned int m_textureHeight;
  unsigned int m_originalWidth;   ///< original image width before scaling or cropping
  unsigned int m_originalHeight;  ///< original image height before scaling or cropping

  IDirect3DTexture8* m_texture;
  /* NOTICE for future:
    Note that in SDL and Win32 we already convert the paletted textures into normal textures,
    so there's no chance of having m_palette as a real palette */
  IDirect3DPalette8* m_palette;

  // Only CPU_PIXELS owns a heap buffer. Rendered images point into the D3D allocation.
  boost::movelib::unique_ptr<unsigned char[]> m_pixelBuffer;
  unsigned char* m_pixels;
  unsigned int m_format;
  unsigned int m_pitch;
  int m_orientation;
  bool m_hasAlpha;
  // Xbox linear textures use pixel coordinates. Swizzled and DXT textures use normalized coordinates.
  bool m_texCoordsArePixels;
  // true if texture is loaded from .XPR
  bool m_packed;
};

#endif
