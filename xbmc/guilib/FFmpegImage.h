/*
 *  Copyright (C) 2012-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "iimage.h"

#include <stdint.h>
#include <boost/shared_ptr.hpp>

extern "C"
{
#include <libavutil/pixfmt.h>
}

class Frame
{
public:
  friend class CFFmpegImage;

  Frame() : m_pImage(NULL), m_delay(0), m_pitch(0), m_imageSize(0), m_height(0), m_width(0) {}
  virtual ~Frame();

  int GetPitch() const { return m_pitch; }

  unsigned char* m_pImage;
  unsigned int m_delay;

private:
  Frame(const Frame& src);

  int m_pitch;
  unsigned int m_imageSize;
  unsigned int m_height;
  unsigned int m_width;
};


struct MemBuffer
{
  MemBuffer() : data(NULL), size(0), pos(0) {}

  uint8_t* data;
  size_t size;
  size_t pos;
};

struct AVFrame;
struct AVIOContext;
struct AVFormatContext;
struct AVCodecContext;
struct AVPacket;

class CFFmpegImage : public IImage
{
public:
  explicit CFFmpegImage(const std::string& strMimeType);
  virtual ~CFFmpegImage();

  virtual bool LoadImageFromMemory(unsigned char* buffer, unsigned int bufSize,
                                   unsigned int width, unsigned int height);
  virtual bool Decode(unsigned char * const pixels, unsigned int width, unsigned int height,
                      unsigned int pitch, unsigned int format);
  virtual bool CreateThumbnailFromSurface(unsigned char* bufferin, unsigned int width,
                                          unsigned int height, unsigned int format,
                                          unsigned int pitch, const std::string& destFile,
                                          unsigned char* &bufferout,
                                          unsigned int &bufferoutSize);
  virtual void ReleaseThumbnailBuffer();

  bool Initialize(unsigned char* buffer, size_t bufSize);

  boost::shared_ptr<Frame> ReadFrame();

private:
  static void FreeIOCtx(AVIOContext** ioctx);
  AVFrame* ExtractFrame();
  bool DecodeFrame(AVFrame* m_pFrame, unsigned int width, unsigned int height, unsigned int pitch, unsigned char * const pixels);
  static int EncodeFFmpegFrame(AVCodecContext *avctx, AVPacket *pkt, int *got_packet, AVFrame *frame);
  static int DecodeFFmpegFrame(AVCodecContext *avctx, AVFrame *frame, int *got_frame, AVPacket *pkt);
  static AVPixelFormat ConvertFormats(AVFrame* frame);
  std::string m_strMimeType;
  void CleanupLocalOutputBuffer();


  MemBuffer m_buf;

  AVIOContext* m_ioctx;
  AVFormatContext* m_fctx;
  AVCodecContext* m_codec_ctx;

  AVFrame* m_pFrame;
  uint8_t* m_outputBuffer;
};
