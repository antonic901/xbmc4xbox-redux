/*

Entry point for the Windows NT DLL.

About the only reason for having this, is so initall() can automatically
be called, removing that burden (and possible source of frustration if
forgotten) from the programmer.

*/

#include "Python.h"
#include "windows.h"

#ifdef Py_ENABLE_SHARED

#ifdef PY_XBOX
#include "pycore_pystate.h"

/* Keep the keys across Py_Initialize/Py_Finalize cycles. None of the
   values owns memory, so we need no thread attach or detach callbacks. */
Py_tss_t _PyXbox_tstate = Py_tss_NEEDS_INIT;
Py_tss_t _PyXbox_gilstate = Py_tss_NEEDS_INIT;
Py_tss_t _PyXbox_pkgcontext = Py_tss_NEEDS_INIT;

static void
free_tss(void)
{
    PyThread_tss_delete(&_PyXbox_pkgcontext);
    PyThread_tss_delete(&_PyXbox_gilstate);
    PyThread_tss_delete(&_PyXbox_tstate);
}

void
_PyXbox_SetTSS(Py_tss_t *key, const void *value)
{
    /* PyThread_tss_get already preserves the Windows error on success. */
    DWORD error = GetLastError();
    if (PyThread_tss_set(key, (void *)value) != 0) {
        Py_FatalError("could not update Python thread-local storage");
    }
    SetLastError(error);
}
#endif

// Python Globals
HMODULE PyWin_DLLhModule = NULL;
const char *PyWin_DLLVersionString = MS_DLL_ID;

BOOL    WINAPI  DllMain (HANDLE hInst,
                                                ULONG ul_reason_for_call,
                                                LPVOID lpReserved)
{
    switch (ul_reason_for_call)
    {
        case DLL_PROCESS_ATTACH:
#ifdef PY_XBOX
            if (PyThread_tss_create(&_PyXbox_tstate) != 0 ||
                PyThread_tss_create(&_PyXbox_gilstate) != 0 ||
                PyThread_tss_create(&_PyXbox_pkgcontext) != 0) {
                free_tss();
                return FALSE;
            }
#endif
            PyWin_DLLhModule = hInst;
            break;

        case DLL_PROCESS_DETACH:
#ifdef PY_XBOX
            free_tss();
#endif
            break;
    }
    return TRUE;
}

#endif /* Py_ENABLE_SHARED */
