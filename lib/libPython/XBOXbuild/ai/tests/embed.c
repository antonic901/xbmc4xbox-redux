/* Exercise Xodi's file-based entry point with an ordinary CPython DLL. */
#include <Python.h>

#include "run_addon.h"

int main(void)
{
    printf("Testing %s\n", Py_GetVersion());
    for (int i = 0; i < 2; i++) {
        Py_Initialize();
        PyThreadState *state = PyEval_SaveThread();
        PyEval_RestoreThread(state);
        if (run_addon() < 0) {
            PyErr_Print();
            return 1;
        }
        PyThreadState *sub = Py_NewInterpreter();
        if (!sub)
            return 2;
        int rc = run_addon();
        if (rc < 0)
            PyErr_Print();
        Py_EndInterpreter(sub);
        PyThreadState_Swap(state);
        if (Py_FinalizeEx() < 0 || Py_IsInitialized() || rc < 0)
            return 3;
    }
    puts("PASS");
    return 0;
}
