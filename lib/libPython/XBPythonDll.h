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

#define PyByteArrayIter_Type (*static_cast<PyTypeObject*>(pointer_PyByteArrayIter_Type))
#define PyByteArray_Type (*static_cast<PyTypeObject*>(pointer_PyByteArray_Type))
#define PyDict_Type (*static_cast<PyTypeObject*>(pointer_PyDict_Type))
#define PyFloat_Type (*static_cast<PyTypeObject*>(pointer_PyFloat_Type))
#define PyList_Type (*static_cast<PyTypeObject*>(pointer_PyList_Type))
#define PyLong_Type (*static_cast<PyTypeObject*>(pointer_PyLong_Type))
#define PyTuple_Type (*static_cast<PyTypeObject*>(pointer_PyTuple_Type))
#define PyUnicode_Type (*static_cast<PyTypeObject*>(pointer_PyUnicode_Type))
#define _Py_FalseStruct (*static_cast<PyLongObject*>(pointer__Py_FalseStruct))
#define _Py_NoneStruct (*static_cast<PyObject*>(pointer__Py_NoneStruct))
#define _Py_NotImplementedStruct (*static_cast<PyObject*>(pointer__Py_NotImplementedStruct))
#define _Py_TrueStruct (*static_cast<PyLongObject*>(pointer__Py_TrueStruct))

#define PyExc_Exception (*static_cast<PyObject**>(pointer_PyExc_Exception))
#define PyExc_KeyboardInterrupt (*static_cast<PyObject**>(pointer_PyExc_KeyboardInterrupt))
#define PyExc_OSError (*static_cast<PyObject**>(pointer_PyExc_OSError))
#define PyExc_ReferenceError (*static_cast<PyObject**>(pointer_PyExc_ReferenceError))
#define PyExc_RuntimeError (*static_cast<PyObject**>(pointer_PyExc_RuntimeError))
#define PyExc_SystemError (*static_cast<PyObject**>(pointer_PyExc_SystemError))
#define PyExc_SystemExit (*static_cast<PyObject**>(pointer_PyExc_SystemExit))
#define PyExc_TypeError (*static_cast<PyObject**>(pointer_PyExc_TypeError))
#define PyExc_ValueError (*static_cast<PyObject**>(pointer_PyExc_ValueError))
