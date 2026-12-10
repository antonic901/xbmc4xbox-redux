/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

class LibraryLoader
{
public:
  LibraryLoader(const char* libraryFile);
  virtual ~LibraryLoader();

  virtual bool Load() = 0;
  virtual void Unload() = 0;

  virtual int ResolveExport(const char* symbol, void** ptr, bool logging = true) = 0;
  virtual int ResolveExport(unsigned long ordinal, void** ptr, bool logging = true) = 0;

  const char* GetName(); // eg "python27.dll"
  const char* GetFileName(); // "special://xbmc/system/python/python27.dll"
  const char* GetPath(); // "special://xbmc/system/python/"

private:
  char* m_sFileName;
  char* m_sPath;
  int m_iRefCount;
};
