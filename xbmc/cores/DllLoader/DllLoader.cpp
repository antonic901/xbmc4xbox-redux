/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "DllLoader.h"

DllLoader::DllLoader(const char *sDll, bool bTrack, bool bSystemDll, bool bLoadSymbols, Export* exports)
  : LibraryLoader(sDll)
{
}

DllLoader::~DllLoader()
{
}

int DllLoader::ResolveExport(const char *sName, void **pAddr, bool logging)
{
  return 0;
}

int DllLoader::ResolveExport(unsigned long ordinal, void **pAddr, bool logging)
{
  return 0;
}

bool DllLoader::Load()
{
  return false;
}

void DllLoader::Unload()
{
}

void DllLoader::LoadSymbols()
{
}

void DllLoader::UnloadSymbols()
{
}
