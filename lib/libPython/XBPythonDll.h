/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

class LibraryLoader;

bool python_load_dll(LibraryLoader& dll);
void python_clear_dll();

// The DLL exports type objects and singletons by value, but exception
// variables hold pointers. Read both through their resolved addresses.
#define PYTHON_FUNCTION(name)
#define PYTHON_DATA(name) extern void* pointer_##name;
#include "XBPythonDllSymbols.inc"
#undef PYTHON_DATA
#undef PYTHON_FUNCTION

#define PyByteArray_Type (*static_cast<PyTypeObject*>(pointer_PyByteArray_Type))
#define PyFloat_Type (*static_cast<PyTypeObject*>(pointer_PyFloat_Type))
#define PyList_Type (*static_cast<PyTypeObject*>(pointer_PyList_Type))
#define PyTuple_Type (*static_cast<PyTypeObject*>(pointer_PyTuple_Type))

#define _Py_NoneStruct (*static_cast<PyObject*>(pointer__Py_NoneStruct))
#define _Py_NotImplementedStruct (*static_cast<PyObject*>(pointer__Py_NotImplementedStruct))
#define _Py_FalseStruct (*static_cast<PyLongObject*>(pointer__Py_FalseStruct))
#define _Py_TrueStruct (*static_cast<PyLongObject*>(pointer__Py_TrueStruct))
#define _Py_ZeroStruct (*static_cast<PyIntObject*>(pointer__Py_ZeroStruct))

#define PyExc_OSError (*static_cast<PyObject**>(pointer_PyExc_OSError))
#define PyExc_RuntimeError (*static_cast<PyObject**>(pointer_PyExc_RuntimeError))
#define PyExc_SystemExit (*static_cast<PyObject**>(pointer_PyExc_SystemExit))
#define PyExc_TypeError (*static_cast<PyObject**>(pointer_PyExc_TypeError))

#define _PyObject_NextNotImplemented (*reinterpret_cast<iternextfunc>(pointer__PyObject_NextNotImplemented))
