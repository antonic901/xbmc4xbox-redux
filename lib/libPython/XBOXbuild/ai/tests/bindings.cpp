// Use Wine for PE loading and Xodi for the CPython bindings.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <Python.h>

#include "cores/DllLoader/LibraryLoader.h"
#include "libPython/XBPythonDll.h"
#include "run_addon.h"

class TestLoader : public LibraryLoader
{
public:
  TestLoader() : LibraryLoader("python315.dll"), incomplete(true), handle(NULL) {}
  bool Load() { return (handle = LoadLibraryA(GetName())) != NULL; }
  void Unload() { FreeLibrary(handle); }
  bool IsSystemDll() { return false; }
  bool HasSymbols() { return false; }
  HMODULE GetHModule() { return handle; }
  int ResolveExport(unsigned long, void**, bool) { return 0; }
  int ResolveExport(const char* name, void** ptr, bool)
  {
    if (incomplete && !strcmp(name, "_Py_TrueStruct"))
      return 0;
    *ptr = reinterpret_cast<void*>(GetProcAddress(handle, name));
    return *ptr != NULL;
  }

  bool incomplete;
  HMODULE handle;
};

#define CHECK(expr) do { if (!(expr)) { puts("FAILED: " #expr); return 1; } } while (0)

static PyModuleDef first, second;
static PyTypeObject example;

static PyObject* initFirst()
{
  static const PyTypeObject initial = { PyVarObject_HEAD_INIT(NULL, 0) };
  example = initial;
  example.tp_name = "first.Example";
  example.tp_basicsize = sizeof(PyObject);
  example.tp_flags = Py_TPFLAGS_DEFAULT;
  example.tp_new = PyType_GenericNew;
  if (PyType_Ready(&example) < 0)
    return NULL;
  PyObject* module = PyModule_Create(&first);
  if (!module)
    return NULL;
  Py_INCREF(&example);
  if (PyModule_AddObject(module, "Example", reinterpret_cast<PyObject*>(&example)) < 0)
  {
    Py_DECREF(&example);
    Py_DECREF(module);
    return NULL;
  }
  return module;
}

static PyObject* initSecond() { return PyModule_Create(&second); }

static int checkCalls()
{
  const long long n = -123456789012345LL;
  const unsigned long long u = 0x8000000123456789ULL;
  PyObject* tuple = Py_BuildValue("(OLKd)", Py_None, n, u, 3.25);
  PyObject* obj;
  long long signedValue;
  unsigned long long unsignedValue;
  double d;
  CHECK(tuple && PyArg_ParseTuple(tuple, "OLKd", &obj, &signedValue, &unsignedValue, &d));
  CHECK(obj == Py_None && signedValue == n && unsignedValue == u && d == 3.25);
  CHECK(PyLong_AsLongLong(PyTuple_GetItem(tuple, 1)) == n);
  CHECK(PyLong_AsUnsignedLongLong(PyTuple_GetItem(tuple, 2)) == u);
  CHECK(PyFloat_Check(PyTuple_GetItem(tuple, 3)) && PyFloat_AsDouble(PyTuple_GetItem(tuple, 3)) == d);
  Py_DECREF(tuple);
  PyObject* bytes = Py_BuildValue("y#", "a\0b", static_cast<Py_ssize_t>(3));
  CHECK(bytes && PyBytes_Size(bytes) == 3 && PyBytes_AS_STRING(bytes)[2] == 'b');
  Py_DECREF(bytes);
  PyErr_SetString(PyExc_OSError, "expected");
  CHECK(PyErr_ExceptionMatches(PyExc_OSError));
  PyErr_Clear();
  return 0;
}

int main()
{
  for (unsigned int i = 0; i < 2; ++i)
  {
    TestLoader dll;
    CHECK(dll.Load());
    CHECK(!python_load_dll(dll) && !pointer_PyDict_Type && !pointer__Py_TrueStruct);
    dll.incomplete = false;
    CHECK(python_load_dll(dll) && pointer_PyDict_Type && pointer__Py_TrueStruct);
    CHECK(!Py_IsInitialized());
    // Module indices and cached objects belong to the previous DLL after a reload.
    first = { PyModuleDef_HEAD_INIT, "first", NULL, -1, NULL };
    second = { PyModuleDef_HEAD_INIT, "second", NULL, -1, NULL };
    _inittab modules[] = { {"first", initFirst}, {"second", initSecond}, {NULL, NULL} };
    CHECK(PyImport_ExtendInittab(modules) == 0);
    PyConfig config;
    PyConfig_InitIsolatedConfig(&config);
    PyStatus status = Py_InitializeFromConfig(&config);
    PyConfig_Clear(&config);
    CHECK(!PyStatus_Exception(status) && Py_IsInitialized());
    CHECK(PyRun_SimpleString("import __hello__\n__hello__.main()") == 0);
    PyThreadState* mainState = PyEval_SaveThread();
    PyEval_RestoreThread(PyInterpreterState_ThreadHead(PyInterpreterState_Main()));
    PyThreadState* sub = Py_NewInterpreter();
    CHECK(sub && PyEval_SaveThread() == sub);
    PyEval_RestoreThread(sub);
    CHECK(checkCalls() == 0);
    if (run_addon() < 0)
    {
      PyErr_Print();
      return 1;
    }
    PyObject* x = PyImport_ImportModule("first");
    CHECK(x && PyRun_SimpleString("from first import Example\nassert type(Example()) is Example") == 0);
    if (i)
    {
      PyObject* y = PyImport_ImportModule("second");
      CHECK(y && PyState_FindModule(&second) == y);
      Py_DECREF(y);
    }
    CHECK(PyState_FindModule(&first) == x);
    Py_DECREF(x);
    Py_EndInterpreter(sub);
    PyThreadState_Swap(PyInterpreterState_ThreadHead(PyInterpreterState_Main()));
    CHECK(PyEval_SaveThread() == mainState);
    PyEval_RestoreThread(mainState);
    CHECK(Py_FinalizeEx() == 0 && !Py_IsInitialized());
    dll.Unload();
    python_clear_dll();
    CHECK(!pointer_PyDict_Type && !pointer__Py_TrueStruct && !GetModuleHandleA("python315.dll"));
  }
  puts("PASS: Xodi bindings and DLL reload");
  return 0;
}
