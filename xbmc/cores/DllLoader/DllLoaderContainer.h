/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "LibraryLoader.h"

class DllLoaderContainer
{
public:
  static LibraryLoader* LoadModule(const char* sName, const char* sCurrentDir = nullptr, bool bLoadSymbols = false);
  static void ReleaseModule(LibraryLoader*& pDll);

  static void UnloadPythonDlls();

private:
  static LibraryLoader* LoadDll(const char* sName, bool bLoadSymbols);
};
