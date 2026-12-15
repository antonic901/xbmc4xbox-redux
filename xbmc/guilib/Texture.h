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

class IImage;

/*!
\ingroup textures
\brief Xbox Direct3D 8 texture with separate image and surface dimensions.
*/
class CTexture
{
public:
  // CPU_PIXELS is for image processing only. It has no Direct3D texture object.
  enum Storage { GPU_TEXTURE, CPU_PIXELS };

  CTexture(unsigned int width = 0, unsigned int height = 0, unsigned int format = XB_FMT_A8R8G8B8,
           IDirect3DTexture8* texture = NULL, IDirect3DPalette8* palette = NULL, bool packed = false);
  virtual ~CTexture();

  static boost::movelib::unique_ptr<CTexture> CreateTexture(unsigned int width = 0,
                                                           unsigned int height = 0,
                                                           unsigned int format = XB_FMT_A8R8G8B8);

  /*! \brief Load a texture from a file
   Decoded images retain their aspect ratio within the requested bounds and GPU limits.
   \param texturePath the path of the texture to load.
   \param idealWidth the ideal width of the texture (defaults to 0, no ideal width).
   \param idealHeight the ideal height of the texture (defaults to 0, no ideal height).
   \param autoRotate whether the textures should be autorotated based on EXIF information (defaults to false).
   \param storage destination for decoded BGRA pixels.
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
   \return a CTexture pointer to the created texture - NULL if the texture failed to load.
   */
  static boost::movelib::unique_ptr<CTexture> LoadFromFileInMemory(unsigned char* buffer,
                                                                  size_t bufferSize,
                                                                  const std::string& mimeType,
                                                                  unsigned int idealWidth = 0,
                                                                  unsigned int idealHeight = 0);

  //! Copy raw BGRA pixels into an empty texture. A zero pitch means tightly packed rows.
  bool LoadFromMemory(unsigned int width, unsigned int height, unsigned int pitch,
                      unsigned int format, bool hasAlpha, const unsigned char* pixels);

  bool LoadPaletted(unsigned int width, unsigned int height, unsigned int pitch,
                    unsigned int format, const unsigned char* pixels, IDirect3DPalette8* palette);

  bool HasAlpha() const;

  IDirect3DTexture8* GetTextureObject() const { return m_texture; }
  IDirect3DPalette8* GetPaletteObject() const { return m_palette; }
  void SetPaletteObject(IDirect3DPalette8* palette) { m_palette = palette; }

  unsigned char* GetPixels() const { return m_pixels; }
  unsigned int GetPitch() const { return m_pitch; }
  unsigned int GetRows() const { return m_pitch ? m_size / m_pitch : m_textureHeight; }
  unsigned int GetSize() const { return m_size; }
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
  CTexture(const CTexture& copy);
  CTexture& operator=(const CTexture& copy);

  bool LockTexture();
  bool CreateAndLockLinearTexture(unsigned int width, unsigned int height);
  void FreeCpuPixels();
  bool LoadDDS(const std::string& path);
  bool LoadFromImage(IImage& image, bool autoRotate, Storage storage);

  unsigned int m_imageWidth;
  unsigned int m_imageHeight;
  unsigned int m_textureWidth;
  unsigned int m_textureHeight;
  unsigned int m_originalWidth;   ///< original image width before scaling or cropping
  unsigned int m_originalHeight;  ///< original image height before scaling or cropping

  IDirect3DTexture8* m_texture;
  IDirect3DPalette8* m_palette;

  // Xbox textures stay mapped after UnlockRect. Only CPU buffers are owned here.
  unsigned char* m_pixels;
  unsigned int m_format;
  unsigned int m_pitch;
  unsigned int m_size;
  int m_orientation;
  bool m_hasAlpha;
  bool m_ownsPixels;
  // Linear Xbox textures use pixel coordinates.
  bool m_texCoordsArePixels;
  // true if texture is loaded from .XPR
  bool m_packed;
};

#endif
