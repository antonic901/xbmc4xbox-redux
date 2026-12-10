/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "DllLoaderContainer.h"

LibraryLoader* DllLoaderContainer::LoadModule(const char* sName, const char* sCurrentDir /* = nullptr */, bool bLoadSymbols /* = false */)
{
  return nullptr;
}

void DllLoaderContainer::ReleaseModule(LibraryLoader*& pDll)
{
}

LibraryLoader* DllLoaderContainer::LoadDll(const char* sName, bool bLoadSymbols)
{
  return nullptr;
}

void DllLoaderContainer::UnloadPythonDlls()
{
}
