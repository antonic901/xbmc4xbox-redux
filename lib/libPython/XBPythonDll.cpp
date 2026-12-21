/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "XBPythonDll.h"

#include "cores/DllLoader/LibraryLoader.h"

// Callers compile against Python.h. A tail jump leaves their argument list,
// return address and result registers intact for varargs, doubles and
// 64-bit integers.
#define PYTHON_FUNCTION(name) \
  static void* target_##name; \
  extern "C" __declspec(naked) void __cdecl name() { __asm { jmp dword ptr [target_##name] } }
#define PYTHON_DATA(name) void* pointer_##name;
#include "XBPythonDllSymbols.inc"
#undef PYTHON_DATA
#undef PYTHON_FUNCTION

namespace
{
struct PythonSymbol
{
  const char* name;
  void** target;
};

const PythonSymbol symbols[] =
{
#define PYTHON_FUNCTION(name) { #name, &target_##name },
#define PYTHON_DATA(name) { #name, &pointer_##name },
#include "XBPythonDllSymbols.inc"
#undef PYTHON_DATA
#undef PYTHON_FUNCTION
};

}

bool python_load_dll(LibraryLoader& dll)
{
  // Resolve all DLL exports
  void* addresses[sizeof(symbols) / sizeof(PythonSymbol)];
  for (unsigned int i = 0; i < sizeof(symbols) / sizeof(PythonSymbol); ++i)
  {
    if (!dll.ResolveExport(symbols[i].name, &addresses[i]))
      return false;
  }

  // Store addresses only after all exports have been resolved
  for (unsigned int i = 0; i < sizeof(symbols) / sizeof(PythonSymbol); ++i)
    *symbols[i].target = addresses[i];

  return true;
}

void python_clear_dll()
{
  for (unsigned int i = 0; i < sizeof(symbols) / sizeof(PythonSymbol); ++i)
    *symbols[i].target = NULL;
}
