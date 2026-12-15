/*
 *  Copyright (C) 2012-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "FFmpegImage.h"

#include "filesystem/File.h"
#include "guilib/XBTF.h"
#include "pictures/ExifParse.h"
#include "utils/log.h"

#include <climits>
#include <cstdlib>
#include <cstring>
#include <new>

namespace
{
AVCodecID ImageCodec(const uint8_t* data, size_t size, const std::string& mime)
{
  // Prefer the file signature when a server supplies an incorrect MIME type.
  if (size >= 3 && !memcmp(data, "\xff\xd8\xff", 3))
    return AV_CODEC_ID_MJPEG;
  if (size >= 8 && !memcmp(data, "\x89PNG\r\n\x1a\n", 8))
    return AV_CODEC_ID_PNG;
  if (size >= 6 && (!memcmp(data, "GIF87a", 6) || !memcmp(data, "GIF89a", 6)))
    return AV_CODEC_ID_GIF;
  if (size >= 4 && (!memcmp(data, "II\x2a\0", 4) || !memcmp(data, "MM\0\x2a", 4)))
    return AV_CODEC_ID_TIFF;
  if (size >= 2 && !memcmp(data, "BM", 2))
    return AV_CODEC_ID_BMP;
  if (size >= 12 && !memcmp(data, "\0\0\0\x0cjP  \r\n\x87\n", 12))
    return AV_CODEC_ID_JPEG2000;

  if (mime == "image/jpeg" || mime == "image/jpg")
    return AV_CODEC_ID_MJPEG;
  if (mime == "image/png" || mime == "image/apng")
    return AV_CODEC_ID_PNG;
  if (mime == "image/gif")
    return AV_CODEC_ID_GIF;
  if (mime == "image/tif" || mime == "image/tiff")
    return AV_CODEC_ID_TIFF;
  if (mime == "image/bmp")
    return AV_CODEC_ID_BMP;
  if (mime == "image/jp2")
    return AV_CODEC_ID_JPEG2000;
  if (mime == "image/pcx" || mime == "image/x-pcx")
    return AV_CODEC_ID_PCX;
  if (mime == "image/tga" || mime == "image/x-tga")
    return AV_CODEC_ID_TARGA;
  return AV_CODEC_ID_NONE;
}

void FitToBounds(unsigned int& width, unsigned int& height,
                 unsigned int maxWidth, unsigned int maxHeight)
{
  const double ratio = static_cast<double>(width) / height;
  if (maxHeight && height > maxHeight)
  {
    height = maxHeight;
    width = static_cast<unsigned int>(height * ratio + 0.5);
  }
  if (maxWidth && width > maxWidth)
  {
    width = maxWidth;
    height = static_cast<unsigned int>(width / ratio + 0.5);
  }
  if (!width)
    width = 1;
  if (!height)
    height = 1;
}

void ReadJpegHeader(const uint8_t* data, size_t size, unsigned int maxWidth, unsigned int maxHeight,
                    AVCodecContext& context, unsigned int& orientation)
{
  if (size < 2 || data[0] != 0xff || data[1] != M_SOI)
    return;

  size_t pos = 2;
  while (pos < size && data[pos] == 0xff)
  {
    while (pos < size && data[pos] == 0xff)
      ++pos;
    if (size - pos < 3)
      break;
    const uint8_t marker = data[pos++];
    if (marker == M_SOS || marker == M_EOI)
      break;
    const uint8_t* segment = data + pos;
    const unsigned int length = CExifParse::Get16(segment);
    if (length < 2 || length > size - pos)
      break;

    // FFmpeg 1.2 does not expose JPEG EXIF metadata.
    if (marker == M_EXIF && length >= 8 && !memcmp(segment + 2, "Exif\0\0", 6))
      orientation = CExifParse::GetOrientation(segment + 8, length - 8);

    // Decode large JPEGs at 1/2, 1/4 or 1/8 resolution to save Xbox RAM.
    // The MJPEG decoder only supports lowres with standard subsampling.
    if ((marker == M_SOF0 || marker == M_SOF2) && length >= 17 && segment[2] == 8 &&
        segment[7] == 3 && segment[12] == 0x11 && segment[15] == 0x11)
    {
      const unsigned int height = CExifParse::Get16(segment + 3);
      const unsigned int width = CExifParse::Get16(segment + 5);
      // Standard 4:2:0 stills (including our cached JPEGs) need no motion
      // compensation border. Keep FFmpeg's padding for other sampling layouts.
      if (segment[9] == 0x22)
        context.flags |= CODEC_FLAG_EMU_EDGE;

      while (context.lowres < 3 &&
             ((maxWidth && (width >> (context.lowres + 1)) >= maxWidth) ||
              (maxHeight && (height >> (context.lowres + 1)) >= maxHeight)))
        ++context.lowres;
    }
    pos += length;
  }
}

bool ValidSurface(unsigned int width, unsigned int height, unsigned int pitch)
{
  return width && height && width <= pitch / 4 && pitch <= INT_MAX / height;
}

struct Thumbnail
{
  Thumbnail(DllAvCodec& codec, DllAvUtil& util, AVCodec* encoder)
    : dllCodec(codec), dllUtil(util), context(codec.avcodec_alloc_context3(encoder)), frame(NULL)
  {
  }

  ~Thumbnail()
  {
    if (frame)
    {
      dllUtil.av_free(frame->data[0]);
      dllCodec.avcodec_free_frame(&frame);
    }
    if (context)
    {
      dllCodec.avcodec_close(context);
      dllUtil.av_free(context);
    }
  }

  DllAvCodec& dllCodec;
  DllAvUtil& dllUtil;
  AVCodecContext* context;
  AVFrame* frame;
};
}

Frame::~Frame()
{
  delete[] m_pImage;
}

CFFmpegImage::CFFmpegImage(const std::string& strMimeType)
  : m_strMimeType(strMimeType),
    m_ioctx(NULL),
    m_fctx(NULL),
    m_codec_ctx(NULL),
    m_pFrame(NULL)
{
  m_inputPacket.data = NULL;
  m_outputPacket.data = NULL;
}

CFFmpegImage::~CFFmpegImage()
{
  CloseInput();
  ReleaseThumbnailBuffer();
}

bool CFFmpegImage::LoadLibraries()
{
  if (!m_dllAvUtil.Load() || !m_dllAvCodec.Load() || !m_dllSwScale.Load())
  {
    CLog::Log(LOGERROR, "CFFmpegImage: Failed to load FFmpeg libraries");
    return false;
  }

  m_dllAvCodec.avcodec_register_all();
  return true;
}

void CFFmpegImage::CloseInput()
{
  if (m_inputPacket.data)
    m_dllAvCodec.av_free_packet(&m_inputPacket);
  if (m_pFrame)
    m_dllAvCodec.avcodec_free_frame(&m_pFrame);
  if (m_codec_ctx)
  {
    m_dllAvCodec.avcodec_close(m_codec_ctx);
    // The demuxer owns AVStream::codec. Still images have a standalone context.
    if (!m_fctx)
      m_dllAvUtil.av_free(m_codec_ctx);
    m_codec_ctx = NULL;
  }
  if (m_fctx)
    m_dllAvFormat.avformat_close_input(&m_fctx);
  if (m_ioctx)
    m_dllAvUtil.av_freep(&m_ioctx);
  std::vector<uint8_t>().swap(m_fileBuffer);

  m_width = m_height = m_originalWidth = m_originalHeight = m_orientation = 0;
  m_hasAlpha = false;
}

bool CFFmpegImage::LoadImageFromFile(const std::string& path, unsigned int width, unsigned int height)
{
  CloseInput();
  const ssize_t size = XFILE::CFile().LoadFile(path, m_fileBuffer, FF_INPUT_BUFFER_PADDING_SIZE);
  if (size <= 0 || !OpenInput(&m_fileBuffer[0], size, width, height, true))
  {
    CloseInput();
    return false;
  }
  return LoadFirstFrame(width, height);
}

bool CFFmpegImage::LoadImageFromMemory(unsigned char* buffer, unsigned int bufSize,
                                      unsigned int width, unsigned int height)
{
  return Initialize(buffer, bufSize, width, height) && LoadFirstFrame(width, height);
}

bool CFFmpegImage::LoadFirstFrame(unsigned int width, unsigned int height)
{
  if (!ExtractFrame())
  {
    CloseInput();
    return false;
  }

  // Only the GIF demuxer keeps reading from the file after the first frame.
  if (!m_fctx)
    std::vector<uint8_t>().swap(m_fileBuffer);

  // The texture is allocated before Decode, so report the fitted size now.
  FitToBounds(m_width, m_height, width, height);
  return true;
}

bool CFFmpegImage::OpenGif(unsigned char* buffer, int size)
{
  if (!m_dllAvFormat.Load())
    return false;
  m_dllAvFormat.av_register_all();
  AVInputFormat* gif = m_dllAvFormat.av_find_input_format("gif");
  if (!gif)
    return false;

  // FFmpeg 1.2 treats a read-only AVIOContext without callbacks as a complete
  // memory file. The caller retains the buffer for the duration of playback.
  m_ioctx = m_dllAvFormat.avio_alloc_context(buffer, size, 0, NULL, NULL, NULL, NULL);
  if (!m_ioctx)
    return false;
  m_fctx = m_dllAvFormat.avformat_alloc_context();
  if (!m_fctx)
    return false;

  m_fctx->pb = m_ioctx;
  m_fctx->flags |= AVFMT_FLAG_CUSTOM_IO;
  if (m_dllAvFormat.avformat_open_input(&m_fctx, "", gif, NULL) < 0 || !m_fctx->nb_streams)
    return false;

  m_codec_ctx = m_fctx->streams[0]->codec;
  return m_codec_ctx != NULL;
}

bool CFFmpegImage::Initialize(unsigned char* buffer, size_t bufSize,
                              unsigned int width, unsigned int height)
{
  CloseInput();
  return OpenInput(buffer, bufSize, width, height, false);
}

bool CFFmpegImage::OpenInput(unsigned char* buffer, size_t bufSize, unsigned int width,
                            unsigned int height, bool padded)
{
  if (!buffer || !bufSize || bufSize > INT_MAX - FF_INPUT_BUFFER_PADDING_SIZE)
    return false;

  const AVCodecID id = ImageCodec(buffer, bufSize, m_strMimeType);
  if (id == AV_CODEC_ID_NONE || !LoadLibraries())
    return false;
  AVCodec* codec = m_dllAvCodec.avcodec_find_decoder(id);
  if (!codec)
  {
    CLog::Log(LOGERROR, "CFFmpegImage: No decoder for %s", m_strMimeType.c_str());
    return false;
  }

  if (id == AV_CODEC_ID_GIF)
  {
    if (!OpenGif(buffer, (int)bufSize))
    {
      CloseInput();
      return false;
    }
  }
  else
  {
    if (padded)
    {
      // Borrow the padded file until avcodec_decode_video2 returns.
      m_dllAvCodec.av_init_packet(&m_inputPacket);
      m_inputPacket.data = buffer;
      m_inputPacket.size = (int)bufSize;
    }
    else
    {
      // External buffers need not have FF_INPUT_BUFFER_PADDING_SIZE trailing zeros.
      if (m_dllAvCodec.av_new_packet(&m_inputPacket, (int)bufSize) < 0)
        return false;
      memcpy(m_inputPacket.data, buffer, bufSize);
    }
    m_codec_ctx = m_dllAvCodec.avcodec_alloc_context3(codec);
    if (m_codec_ctx && id == AV_CODEC_ID_MJPEG)
      ReadJpegHeader(buffer, bufSize, width, height, *m_codec_ctx, m_orientation);
    // FFmpeg 1.2 marks its native JPEG 2000 decoder as experimental.
    if (m_codec_ctx && id == AV_CODEC_ID_JPEG2000)
      m_codec_ctx->strict_std_compliance = FF_COMPLIANCE_EXPERIMENTAL;
  }

  if (!m_codec_ctx || m_dllAvCodec.avcodec_open2(m_codec_ctx, codec, NULL) < 0)
  {
    CloseInput();
    return false;
  }

  m_pFrame = m_dllAvCodec.avcodec_alloc_frame();
  if (!m_pFrame)
  {
    CloseInput();
    return false;
  }
  return true;
}

bool CFFmpegImage::ExtractFrame()
{
  if (!m_codec_ctx)
    return false;

  if (m_fctx && m_dllAvFormat.av_read_frame(m_fctx, &m_inputPacket) < 0)
    return false;
  if (!m_inputPacket.data)
    return false;

  int decoded = 0;
  int result = m_dllAvCodec.avcodec_decode_video2(m_codec_ctx, m_pFrame, &decoded, &m_inputPacket);
  m_dllAvCodec.av_free_packet(&m_inputPacket);
  if (result < 0 || !decoded || !m_pFrame->data[0] || m_pFrame->width <= 0 || m_pFrame->height <= 0)
  {
    CLog::Log(LOGDEBUG, "CFFmpegImage: Failed to decode image (%d)", result);
    CloseInput();
    return false;
  }

  m_originalWidth = m_width = m_codec_ctx->lowres ? m_codec_ctx->coded_width : m_pFrame->width;
  m_originalHeight = m_height = m_codec_ctx->lowres ? m_codec_ctx->coded_height : m_pFrame->height;
  const AVPixFmtDescriptor* desc =
      m_dllAvUtil.av_pix_fmt_desc_get(static_cast<AVPixelFormat>(m_pFrame->format));
  m_hasAlpha = desc && (desc->flags & (PIX_FMT_ALPHA | PIX_FMT_PAL));

  AVDictionary* metadata = m_dllAvCodec.av_frame_get_metadata(m_pFrame);
  if (metadata)
  {
    AVDictionaryEntry* entry =
        m_dllAvUtil.av_dict_get(metadata, "Orientation", NULL, AV_DICT_MATCH_CASE);
    if (entry && entry->value)
    {
      int orientation = atoi(entry->value);
      if (orientation >= 1 && orientation <= 8)
        m_orientation = orientation;
    }
  }
  return true;
}

bool CFFmpegImage::Scale(AVPixelFormat srcFormat, int srcWidth, int srcHeight,
                         uint8_t** src, int* srcStride, AVPixelFormat dstFormat,
                         int dstWidth, int dstHeight, uint8_t** dst, int* dstStride)
{
  // With odd RGB widths, swscale 2 otherwise pairs the last pixel with row padding.
  int flags = SWS_BICUBIC | ((srcWidth & 1) ? SWS_FULL_CHR_H_INP : 0);
  // swscale 2's unscaled YUV-to-RGB shortcut skips the last odd pixel.
  if ((dstWidth & 1) && !(dstHeight & 1) && dstFormat == AV_PIX_FMT_BGRA &&
      dstWidth == srcWidth && dstHeight == srcHeight)
    flags |= SWS_ACCURATE_RND;
  SwsContext* context = m_dllSwScale.sws_getContext(srcWidth, srcHeight, srcFormat,
                                                   dstWidth, dstHeight, dstFormat,
                                                   flags, NULL, NULL, NULL);
  if (!context)
    return false;

  int rows = m_dllSwScale.sws_scale(context, src, srcStride, 0, srcHeight, dst, dstStride);
  m_dllSwScale.sws_freeContext(context);
  return rows == dstHeight;
}

bool CFFmpegImage::Decode(unsigned char* const pixels, unsigned int width, unsigned int height,
                          unsigned int pitch, unsigned int format)
{
  if (!m_pFrame || !m_pFrame->data[0] || !pixels || format != XB_FMT_A8R8G8B8 ||
      !ValidSurface(width, height, pitch))
    return false;

  return DecodeFrame(width, height, pitch, pixels);
}

bool CFFmpegImage::DecodeFrame(unsigned int width, unsigned int height, unsigned int pitch,
                               unsigned char* pixels)
{
  unsigned int w = m_width;
  unsigned int h = m_height;
  if (w != width || h != height)
  {
    w = m_originalWidth;
    h = m_originalHeight;
    FitToBounds(w, h, width, height);
  }

  uint8_t* dst[4] = {pixels, NULL, NULL, NULL};
  int stride[4] = {(int)pitch, 0, 0, 0};
  // swscale can write whole blocks of eight BGRA pixels. A padded Xbox
  // surface already provides that space when we use the full image width.
  const bool needsCopy = (reinterpret_cast<uintptr_t>(pixels) % 16) || (pitch % 32) || w != width;
  if (needsCopy && m_dllAvUtil.av_image_alloc(dst, stride, w, h, AV_PIX_FMT_BGRA, 32) < 0)
    return false;

  bool success = Scale(static_cast<AVPixelFormat>(m_pFrame->format), m_pFrame->width,
                       m_pFrame->height, m_pFrame->data, m_pFrame->linesize,
                       AV_PIX_FMT_BGRA, w, h, dst, stride);
  if (needsCopy)
  {
    if (success)
    {
      for (unsigned int y = 0; y < h; ++y)
        memcpy(pixels + y * pitch, dst[0] + y * stride[0], w * 4);
    }
    m_dllAvUtil.av_free(dst[0]);
  }

  if (success)
  {
    m_width = w;
    m_height = h;
  }
  return success;
}

bool CFFmpegImage::CreateThumbnailFromSurface(unsigned char* bufferin, unsigned int width,
                                             unsigned int height, unsigned int format,
                                             unsigned int pitch, const std::string& destFile,
                                             unsigned char*& bufferout, unsigned int& bufferoutSize)
{
  ReleaseThumbnailBuffer();
  bufferout = NULL;
  bufferoutSize = 0;
  if (!bufferin || format != XB_FMT_A8R8G8B8 || !ValidSurface(width, height, pitch))
    return false;

  const bool jpeg = m_strMimeType == "image/jpeg" || m_strMimeType == "image/jpg";
  if ((!jpeg && m_strMimeType != "image/png") || !LoadLibraries())
    return false;

  AVCodec* encoder = m_dllAvCodec.avcodec_find_encoder(jpeg ? AV_CODEC_ID_MJPEG : AV_CODEC_ID_PNG);
  if (!encoder)
  {
    CLog::Log(LOGERROR, "CFFmpegImage: No encoder for %s", m_strMimeType.c_str());
    return false;
  }

  Thumbnail thumb(m_dllAvCodec, m_dllAvUtil, encoder);
  AVCodecContext* context = thumb.context;
  if (!context)
    return false;

  context->width = width;
  context->height = height;
  context->time_base.num = 1;
  context->time_base.den = 1;
  context->pix_fmt = jpeg ? AV_PIX_FMT_YUVJ420P : AV_PIX_FMT_RGBA;
  if (jpeg)
  {
    context->flags |= CODEC_FLAG_QSCALE;
    context->global_quality = context->qmin * FF_QP2LAMBDA;
  }
  if (m_dllAvCodec.avcodec_open2(context, encoder, NULL) < 0)
    return false;

  thumb.frame = m_dllAvCodec.avcodec_alloc_frame();
  if (!thumb.frame)
    return false;
  AVFrame* frame = thumb.frame;
  frame->width = width;
  frame->height = height;
  frame->format = context->pix_fmt;
  frame->quality = context->global_quality;
  frame->pts = 0;
  if (m_dllAvUtil.av_image_alloc(frame->data, frame->linesize, width, height,
                                 context->pix_fmt, 32) < 0)
    return false;

  uint8_t* src[4] = {bufferin, NULL, NULL, NULL};
  int stride[4] = {(int)pitch, 0, 0, 0};
  if (!Scale(AV_PIX_FMT_BGRA, width, height, src, stride, context->pix_fmt,
             width, height, frame->data, frame->linesize))
    return false;

  // Keep the encoded packet alive until the caller releases the thumbnail.
  m_dllAvCodec.av_init_packet(&m_outputPacket);
  m_outputPacket.size = 0;
  int encoded = 0;
  if (m_dllAvCodec.avcodec_encode_video2(context, &m_outputPacket, frame, &encoded) < 0 ||
      !encoded || !m_outputPacket.data || m_outputPacket.size <= 0)
  {
    CLog::Log(LOGERROR, "CFFmpegImage: Could not encode thumbnail %s", destFile.c_str());
    m_dllAvCodec.av_free_packet(&m_outputPacket);
    return false;
  }
  bufferout = m_outputPacket.data;
  bufferoutSize = m_outputPacket.size;
  return true;
}

void CFFmpegImage::ReleaseThumbnailBuffer()
{
  if (m_outputPacket.data)
    m_dllAvCodec.av_free_packet(&m_outputPacket);
}

boost::shared_ptr<Frame> CFFmpegImage::ReadFrame()
{
  if (!ExtractFrame() || m_width > INT_MAX / 4 / m_height)
    return boost::shared_ptr<Frame>();

  boost::shared_ptr<Frame> frame(new Frame());
  if (m_fctx)
  {
    const AVRational milliseconds = {1, 1000};
    frame->m_delay = (unsigned int)m_dllAvUtil.av_rescale_q(
        m_dllAvCodec.av_frame_get_pkt_duration(m_pFrame), m_fctx->streams[0]->time_base, milliseconds);
  }

  // Returned frames can outlive the image and its loaded DLLs.
  frame->m_pitch = m_width * 4;
  frame->m_pImage = new (std::nothrow) unsigned char[frame->m_pitch * m_height];
  if (!frame->m_pImage || !DecodeFrame(m_width, m_height, frame->m_pitch, frame->m_pImage))
    return boost::shared_ptr<Frame>();
  return frame;
}
