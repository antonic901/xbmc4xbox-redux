/*
 *  Copyright (C) 2012-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "iimage.h"
#include "cores/dvdplayer/Codecs/DllAvFormat.h"
#include "cores/dvdplayer/Codecs/DllSwScale.h"

#include <stdint.h>
#include <boost/shared_ptr.hpp>

class Frame
{
public:
  friend class CFFmpegImage;

  Frame() : m_pImage(NULL), m_delay(0), m_pitch(0) {}
  virtual ~Frame();

  int GetPitch() const { return m_pitch; }

  unsigned char* m_pImage;
  unsigned int m_delay;

private:
  Frame(const Frame& src);
  Frame& operator=(const Frame& src);

  int m_pitch;
};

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

  // Keep the input buffer alive while reading animated GIF frames.
  bool Initialize(unsigned char* buffer, size_t bufSize,
                  unsigned int width = 0, unsigned int height = 0);

  boost::shared_ptr<Frame> ReadFrame();

private:
  CFFmpegImage(const CFFmpegImage&);
  CFFmpegImage& operator=(const CFFmpegImage&);

  bool LoadLibraries();
  bool OpenGif(unsigned char* buffer, int size);
  void CloseInput();
  bool ExtractFrame();
  bool DecodeFrame(unsigned int width, unsigned int height, unsigned int pitch, unsigned char* pixels);
  bool Scale(AVPixelFormat srcFormat, int srcWidth, int srcHeight, uint8_t** src, int* srcStride,
             AVPixelFormat dstFormat, int dstWidth, int dstHeight, uint8_t** dst, int* dstStride);

  std::string m_strMimeType;
  DllAvUtil m_dllAvUtil;
  DllAvCodec m_dllAvCodec;
  DllAvFormat m_dllAvFormat;
  DllSwScale m_dllSwScale;

  AVIOContext* m_ioctx;
  AVFormatContext* m_fctx;
  AVCodecContext* m_codec_ctx;

  AVFrame* m_pFrame;
  AVPacket m_inputPacket;
  AVPacket m_outputPacket;
};
