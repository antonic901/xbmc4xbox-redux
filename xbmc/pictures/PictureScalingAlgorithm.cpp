/*
 *  Copyright (C) 2015-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include <algorithm>

#include "PictureScalingAlgorithm.h"
#include "cores/dvdplayer/Codecs/DllSwScale.h"
#include "utils/StringUtils.h"

CPictureScalingAlgorithm::Algorithm CPictureScalingAlgorithm::Default = CPictureScalingAlgorithm::Bicubic;

CPictureScalingAlgorithm::AlgorithmMap CPictureScalingAlgorithm::m_algorithms = CreateAlgorithms();

CPictureScalingAlgorithm::AlgorithmMap CPictureScalingAlgorithm::CreateAlgorithms()
{
  const struct
  {
    Algorithm algorithm;
    ScalingAlgorithm scaling;
  } entries[] = {
  { FastBilinear,     { "fast_bilinear",    SWS_FAST_BILINEAR } },
  { Bilinear,         { "bilinear",         SWS_BILINEAR } },
  { Bicubic,          { "bicubic",          SWS_BICUBIC } },
  { Experimental,     { "experimental",     SWS_X } },
  { NearestNeighbor,  { "nearest_neighbor", SWS_POINT } },
  { AveragingArea,    { "averaging_area",   SWS_AREA } },
  { Bicublin,         { "bicublin",         SWS_BICUBLIN } },
  { Gaussian,         { "gaussian",         SWS_GAUSS } },
  { Sinc,             { "sinc",             SWS_SINC } },
  { Lanczos,          { "lanczos",          SWS_LANCZOS } },
  { BicubicSpline,    { "bicubic_spline",   SWS_SPLINE } },
  };

  AlgorithmMap algorithms;
  for (size_t i = 0; i < sizeof(entries) / sizeof(entries[0]); ++i)
    algorithms[entries[i].algorithm] = entries[i].scaling;
  return algorithms;
}

CPictureScalingAlgorithm::Algorithm CPictureScalingAlgorithm::FromString(const std::string& scalingAlgorithm)
{
  for (AlgorithmMap::const_iterator algorithm = m_algorithms.begin(); algorithm != m_algorithms.end(); ++algorithm)
  {
    if (StringUtils::EqualsNoCase(algorithm->second.name, scalingAlgorithm))
      return algorithm->first;
  }

  return NoAlgorithm;
}

std::string CPictureScalingAlgorithm::ToString(Algorithm scalingAlgorithm)
{
  AlgorithmMap::const_iterator algorithm = m_algorithms.find(scalingAlgorithm);
  if (algorithm != m_algorithms.end())
    return algorithm->second.name;

  return "";
}

int CPictureScalingAlgorithm::ToSwscale(const std::string& scalingAlgorithm)
{
  return ToSwscale(FromString(scalingAlgorithm));
}

int CPictureScalingAlgorithm::ToSwscale(Algorithm scalingAlgorithm)
{
  AlgorithmMap::const_iterator algorithm = m_algorithms.find(scalingAlgorithm);
  if (algorithm != m_algorithms.end())
    return algorithm->second.swscale;

  return ToSwscale(Default);
}
