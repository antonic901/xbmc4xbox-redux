/*
*      Copyright (C) 2005-2013 Team XBMC
*      http://xbmc.org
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
*  along with XBMC; see the file COPYING.  If not, see
*  <http://www.gnu.org/licenses/>.
*
*  Parts of this code taken from Guido Vollbeding <http://sylvana.net/jpegcrop/exif_orientation.html>
*
*/

#include "ServiceBroker.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "settings/AdvancedSettings.h"
#include "filesystem/File.h"
#include "JpegIO.h"
#include "XBTF.h"
#include "utils/log.h"

#include <math.h>
#include <new>
#include <setjmp.h>
#include <string.h>

#define EXIF_TAG_ORIENTATION    0x0112

struct my_error_mgr
{
  struct jpeg_error_mgr pub;    // "public" fields
  jmp_buf setjmp_buffer;        // for return to caller
};

// Keep file I/O bounded while libjpeg decodes or encodes a scanline at a time.
// Use the VFS even for non-seekable sources, such as remote artwork.
static const size_t JPEG_BUFFER_SIZE = 16 * 1024;

struct CJpegIO::FileSource : jpeg_source_mgr
{
  XFILE::CFile file;
  JOCTET buffer[JPEG_BUFFER_SIZE];
  bool atEnd;

  FileSource() : atEnd(false)
  {
    init_source = term_source = NoOp;
    fill_input_buffer = Fill;
    skip_input_data = Skip;
    resync_to_restart = tb_jpeg_resync_to_restart;
    bytes_in_buffer = 0;
    next_input_byte = NULL;
  }

  static void NoOp(j_decompress_ptr) {}

  static boolean Fill(j_decompress_ptr cinfo)
  {
    FileSource* source = static_cast<FileSource*>(cinfo->src);
    if (source->atEnd)
      return FALSE;
    ssize_t count = source->file.Read(source->buffer, sizeof(source->buffer));
    source->atEnd = count <= 0;
    if (count < 0)
      return FALSE;
    if (!count)
    {
      // Match jpeg_mem_src's handling of a missing end marker.
      source->buffer[0] = 0xff;
      source->buffer[1] = JPEG_EOI;
      count = 2;
    }
    source->next_input_byte = source->buffer;
    source->bytes_in_buffer = count;
    return TRUE;
  }

  static void Skip(j_decompress_ptr cinfo, long bytes)
  {
    if (bytes <= 0)
      return;
    jpeg_source_mgr* source = cinfo->src;
    while (static_cast<size_t>(bytes) > source->bytes_in_buffer)
    {
      bytes -= source->bytes_in_buffer;
      source->bytes_in_buffer = 0;
      if (!Fill(cinfo))
        return;
    }
    source->next_input_byte += bytes;
    source->bytes_in_buffer -= bytes;
  }
};

namespace
{
struct FileDestination : jpeg_destination_mgr
{
  XFILE::CFile file;
  jpeg_compress_struct compressor;
  JOCTET buffer[JPEG_BUFFER_SIZE];
  bool success;

  FileDestination() : success(false)
  {
    init_destination = Init;
    empty_output_buffer = Write;
    term_destination = Finish;
  }

  static void Init(j_compress_ptr cinfo)
  {
    FileDestination* dest = static_cast<FileDestination*>(cinfo->dest);
    dest->next_output_byte = dest->buffer;
    dest->free_in_buffer = sizeof(dest->buffer);
  }

  static boolean Write(j_compress_ptr cinfo)
  {
    FileDestination* dest = static_cast<FileDestination*>(cinfo->dest);
    if (dest->file.Write(dest->buffer, sizeof(dest->buffer)) != sizeof(dest->buffer))
      return FALSE;
    Init(cinfo);
    return TRUE;
  }

  static void Finish(j_compress_ptr cinfo)
  {
    FileDestination* dest = static_cast<FileDestination*>(cinfo->dest);
    const size_t size = sizeof(dest->buffer) - dest->free_in_buffer;
    dest->success = !size || dest->file.Write(dest->buffer, size) == static_cast<ssize_t>(size);
  }
};
}

CJpegIO::CJpegIO()
{
  m_cinfo.mem = NULL;
  m_cinfo.client_data = NULL;
  m_width = m_height = 0;
  m_originalwidth = m_originalheight = 0;
  m_orientation = 0;
}

CJpegIO::~CJpegIO()
{
  Close();
}

void CJpegIO::Close()
{
  if (m_cinfo.mem)
    tb_jpeg_destroy_decompress(&m_cinfo);
  m_source.reset();
}

bool CJpegIO::Open(const std::string& texturePath, unsigned int minx, unsigned int miny)
{
  Close();
  m_source.reset(new (std::nothrow) FileSource);
  if (!m_source || !m_source->file.Open(texturePath))
  {
    m_source.reset();
    return false;
  }
  return ReadHeader(NULL, 0, minx, miny);
}

bool CJpegIO::Read(unsigned char* buffer, unsigned int bufSize, unsigned int minx, unsigned int miny)
{
  Close();
  return buffer && bufSize && ReadHeader(buffer, bufSize, minx, miny);
}

bool CJpegIO::ReadHeader(unsigned char* buffer, unsigned int bufSize, unsigned int minx, unsigned int miny)
{
  m_orientation = 0;
  struct my_error_mgr jerr;
  m_cinfo.err = tb_jpeg_std_error(&jerr.pub);
  jerr.pub.error_exit = jpeg_error_exit;

  if (setjmp(jerr.setjmp_buffer))
  {
    Close();
    return false;
  }

  jpeg_create_decompress(&m_cinfo);
  if (m_source)
    m_cinfo.src = m_source.get();
  else
    tb_jpeg_mem_src(&m_cinfo, buffer, bufSize);

  tb_jpeg_save_markers(&m_cinfo, JPEG_APP0 + 1, 0xFFFF);
  if (tb_jpeg_read_header(&m_cinfo, TRUE) != JPEG_HEADER_OK ||
      (m_cinfo.jpeg_color_space != JCS_YCbCr && m_cinfo.jpeg_color_space != JCS_GRAYSCALE &&
       m_cinfo.jpeg_color_space != JCS_RGB))
  {
    Close();
    return false;
  }

  if (m_cinfo.marker_list)
    m_orientation = GetExifOrientation(m_cinfo.marker_list->data, m_cinfo.marker_list->data_length);

  // fail on images with orientation (fall back to cximage)
  if (m_orientation > 1 &&
      CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool("pictures.useexifrotation"))
  {
    CLog::Log(LOGDEBUG, "JpegIO::Read - Exif orientation > 1 so falling back to CXImage");
    Close();
    return false;
  }

  m_originalwidth = m_cinfo.image_width;
  m_originalheight = m_cinfo.image_height;

  if (!SelectScale(minx, miny))
  {
    Close();
    return false;
  }
  return true;
}

bool CJpegIO::SelectScale(unsigned int minx, unsigned int miny)
{
  if (!minx || !miny)
  {
    miny = CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_imageRes;
    const unsigned int fanart = CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_fanartRes;
    if (fanart > miny && m_originalwidth == fanart * 16 / 9 && m_originalheight == fanart)
      miny = fanart;
    minx = miny * 16 / 9;
  }

  // Preserve the requested area for tall and wide images.
  const unsigned int area = minx * miny;
  const float aspect = static_cast<float>(m_originalwidth) / m_originalheight;
  const unsigned int targetWidth = static_cast<unsigned int>(sqrt(area * aspect));
  const unsigned int targetHeight = static_cast<unsigned int>(sqrt(area / aspect));

  // Use the smallest IDCT scale that reaches the target without exceeding
  // the Xbox texture limit. Turbo supports scales in eighths.
  const unsigned int maxTextureSize = 4096;
  m_cinfo.scale_denom = 8;
  m_cinfo.out_color_space = JCS_RGB;
  for (unsigned int scale = 1; scale <= 8; ++scale)
  {
    m_cinfo.scale_num = scale;
    tb_jpeg_calc_output_dimensions(&m_cinfo);
    if (m_cinfo.output_width > maxTextureSize || m_cinfo.output_height > maxTextureSize)
    {
      if (scale == 1)
        return false;
      --m_cinfo.scale_num;
      tb_jpeg_calc_output_dimensions(&m_cinfo);
      break;
    }
    if (m_cinfo.output_width >= targetWidth || m_cinfo.output_height >= targetHeight)
      break;
  }

  m_width = m_cinfo.output_width;
  m_height = m_cinfo.output_height;
  CLog::Log(LOGDEBUG, "JpegIO: requested %ux%u, decoding %ux%u at %u/8",
            minx, miny, m_width, m_height, m_cinfo.scale_num);
  return true;
}

bool CJpegIO::Decode(unsigned char* pixels, unsigned int pitch, unsigned int format)
{
  if (!m_cinfo.mem || !pixels || (format != XB_FMT_RGB8 && format != XB_FMT_A8R8G8B8) ||
      pitch < m_width * (format == XB_FMT_RGB8 ? 3 : 4))
    return false;

  struct my_error_mgr jerr;
  m_cinfo.err = tb_jpeg_std_error(&jerr.pub);
  jerr.pub.error_exit = jpeg_error_exit;
  if (setjmp(jerr.setjmp_buffer))
  {
    Close();
    return false;
  }

  // Turbo 1.2 can emit opaque BGRA directly for YCbCr and grayscale. JPEGs
  // encoded as RGB only support RGB output, so expand just those by hand.
  const bool expandRGB = format == XB_FMT_A8R8G8B8 && m_cinfo.jpeg_color_space == JCS_RGB;
  m_cinfo.out_color_space = format == XB_FMT_RGB8 || expandRGB ? JCS_RGB : JCS_EXT_BGRA;
  if (!tb_jpeg_start_decompress(&m_cinfo))
  {
    Close();
    return false;
  }

  JSAMPROW rgb = NULL;
  if (expandRGB)
    rgb = *m_cinfo.mem->alloc_sarray(reinterpret_cast<j_common_ptr>(&m_cinfo), JPOOL_IMAGE,
                                     m_width * 3, 1);
  while (m_cinfo.output_scanline < m_height)
  {
    unsigned char* dst = pixels + m_cinfo.output_scanline * pitch;
    JSAMPROW row = rgb ? rgb : dst;
    if (tb_jpeg_read_scanlines(&m_cinfo, &row, 1) != 1)
    {
      Close();
      return false;
    }
    if (rgb)
    {
      for (unsigned int x = 0; x < m_width; ++x)
      {
        *dst++ = rgb[x * 3 + 2];
        *dst++ = rgb[x * 3 + 1];
        *dst++ = rgb[x * 3];
        *dst++ = 0xff;
      }
    }
  }
  const bool success = tb_jpeg_finish_decompress(&m_cinfo) != FALSE;
  Close();
  return success;
}

bool CJpegIO::CreateThumbnail(const std::string& sourceFile, const std::string& destFile, int minx, int miny)
{
  return Open(sourceFile, minx, miny) && EncodeThumbnail(destFile);
}

bool CJpegIO::CreateThumbnailFromMemory(unsigned char* buffer, unsigned int bufSize, const std::string& destFile, unsigned int minx, unsigned int miny)
{
  return Read(buffer, bufSize, minx, miny) && EncodeThumbnail(destFile);
}

bool CJpegIO::EncodeThumbnail(const std::string& destFile)
{
  const unsigned int pitch = Width() * 3;
  boost::movelib::unique_ptr<unsigned char[]> pixels(new (std::nothrow) unsigned char[Height() * pitch]);
  return pixels && Decode(pixels.get(), pitch, XB_FMT_RGB8) &&
         CreateThumbnailFromSurface(pixels.get(), Width(), Height(), XB_FMT_RGB8, pitch, destFile);
}

bool CJpegIO::CreateThumbnailFromSurface(unsigned char* buffer, unsigned int width, unsigned int height, unsigned int format, unsigned int pitch, const std::string& destFile)
{
  if (!buffer || !width || !height || (format != XB_FMT_RGB8 && format != XB_FMT_A8R8G8B8) ||
      width > pitch / (format == XB_FMT_RGB8 ? 3 : 4))
    return false;

  boost::movelib::unique_ptr<FileDestination> dest(new (std::nothrow) FileDestination);
  if (!dest || !dest->file.OpenForWrite(destFile, true))
    return false;

  // Keep the mutable compressor off the stack across libjpeg's longjmp.
  jpeg_compress_struct& cinfo = dest->compressor;
  struct my_error_mgr jerr;
  cinfo.err = tb_jpeg_std_error(&jerr.pub);
  jerr.pub.error_exit = jpeg_error_exit;
  cinfo.client_data = NULL;
  if (!setjmp(jerr.setjmp_buffer))
  {
    jpeg_create_compress(&cinfo);
    cinfo.dest = dest.get();
    cinfo.image_width = width;
    cinfo.image_height = height;
    cinfo.input_components = format == XB_FMT_RGB8 ? 3 : 4;
    cinfo.in_color_space = format == XB_FMT_RGB8 ? JCS_RGB : JCS_EXT_BGRA;
    tb_jpeg_set_defaults(&cinfo);
    tb_jpeg_set_quality(&cinfo, 75, TRUE);
    tb_jpeg_start_compress(&cinfo, TRUE);

    while (cinfo.next_scanline < height)
    {
      JSAMPROW row = buffer + cinfo.next_scanline * pitch;
      if (tb_jpeg_write_scanlines(&cinfo, &row, 1) != 1)
        break;
    }
    if (cinfo.next_scanline == height)
      tb_jpeg_finish_compress(&cinfo);
  }
  tb_jpeg_destroy_compress(&cinfo);
  dest->file.Close();
  if (!dest->success)
    XFILE::CFile::Delete(destFile);
  return dest->success;
}

// Do not leave objects requiring destruction on the stack across longjmp.
void CJpegIO::jpeg_error_exit(j_common_ptr cinfo)
{
  char message[JMSG_LENGTH_MAX];
  cinfo->err->format_message(cinfo, message);
  CLog::Log(LOGWARNING, "JpegIO: %s", message);

  my_error_mgr *myerr = (my_error_mgr*)cinfo->err;
  longjmp(myerr->setjmp_buffer, 1);
}

unsigned int CJpegIO::GetExifOrientation(unsigned char* exif_data, unsigned int exif_data_size)
{
  unsigned int offset = 0;
  unsigned int numberOfTags = 0;
  unsigned int tagNumber = 0;
  bool isMotorola = false;
  unsigned const char ExifHeader[] = "Exif\0\0";
  unsigned int orientation = 0;

  // read exif head, check for "Exif"
  //   next we want to read to current offset + length
  //   check if buffer is big enough
  if (exif_data_size >= 14 && memcmp(exif_data, ExifHeader, 6) == 0)
  {
    //read exif body
    exif_data += 6;
    exif_data_size -= 6;
  }
  else
  {
    return 0;
  }

  // Discover byte order
  if (exif_data[0] == 'I' && exif_data[1] == 'I')
    isMotorola = false;
  else if (exif_data[0] == 'M' && exif_data[1] == 'M')
    isMotorola = true;
  else
    return 0;

  // Check Tag Mark
  if (isMotorola)
  {
    if (exif_data[2] != 0 || exif_data[3] != 0x2A)
      return 0;
  }
  else
  {
    if (exif_data[3] != 0 || exif_data[2] != 0x2A)
      return 0;
  }

  // Get first IFD offset (offset to IFD0)
  if (isMotorola)
  {
    if (exif_data[4] != 0 || exif_data[5] != 0)
      return 0;
    offset = exif_data[6];
    offset <<= 8;
    offset += exif_data[7];
  }
  else
  {
    if (exif_data[7] != 0 || exif_data[6] != 0)
      return 0;
    offset = exif_data[5];
    offset <<= 8;
    offset += exif_data[4];
  }

  if (offset > exif_data_size - 2)
    return 0; // check end of data segment

  // Get the number of directory entries contained in this IFD
  if (isMotorola)
  {
    numberOfTags = exif_data[offset];
    numberOfTags <<= 8;
    numberOfTags += exif_data[offset+1];
  }
  else
  {
    numberOfTags = exif_data[offset+1];
    numberOfTags <<= 8;
    numberOfTags += exif_data[offset];
  }

  if (numberOfTags == 0)
    return 0;
  offset += 2;

  // Search for Orientation Tag in IFD0 - hey almost there! :D
  while(1)//hopefully this jpeg has correct exif data...
  {
    if (offset + 12 > exif_data_size)
      return 0; // check end of data segment

    // Get Tag number
    if (isMotorola)
    {
      tagNumber = exif_data[offset];
      tagNumber <<= 8;
      tagNumber += exif_data[offset+1];
    }
    else
    {
      tagNumber = exif_data[offset+1];
      tagNumber <<= 8;
      tagNumber += exif_data[offset];
    }

    if (tagNumber == EXIF_TAG_ORIENTATION)
      break; //found orientation tag

    if ( --numberOfTags == 0)
      return 0;//no orientation found
    offset += 12;//jump to next tag
  }

  // Get the Orientation value
  if (isMotorola)
  {
    if (exif_data[offset+8] != 0)
      return 0;
    orientation = exif_data[offset+9];
  }
  else
  {
    if (exif_data[offset+9] != 0)
      return 0;
    orientation = exif_data[offset+8];
  }
  if (orientation > 8)
  {
    orientation = 0;
    return 0;
  }

  return orientation;//done
}
