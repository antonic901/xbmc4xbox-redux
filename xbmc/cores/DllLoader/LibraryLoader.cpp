/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "LibraryLoader.h"

#include <string.h>
#include <stdlib.h>

LibraryLoader::LibraryLoader(const char* libraryFile)
{
  m_sPath = nullptr;
  m_sFileName = strdup(libraryFile);
  m_iRefCount = 1;

  char* sPath = strrchr(m_sFileName, '\\');
  if (!sPath)
    sPath = strrchr(m_sFileName, '/');

  if (sPath)
  {
    sPath++;
    m_sPath=(char*)malloc(sPath - m_sFileName+1);
    strncpy(m_sPath, m_sFileName, sPath - m_sFileName);
    m_sPath[sPath - m_sFileName] = 0;
  }
}

LibraryLoader::~LibraryLoader()
{
  free(m_sFileName);
  free(m_sPath);
}

const char* LibraryLoader::GetName()
{
  if (m_sFileName)
  {
    char* sName = strrchr(m_sFileName, '/');
    if (!sName)
      sName = strrchr(m_sFileName, '\\');
    if (sName)
      return sName + 1;

    return m_sFileName;
  }

  return "";
}

const char* LibraryLoader::GetFileName()
{
  if (m_sFileName)
    return m_sFileName;

  return "";
}

const char* LibraryLoader::GetPath()
{
  if (m_sPath)
    return m_sPath;

  return "";
}
