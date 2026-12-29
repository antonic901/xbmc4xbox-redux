/* Exercise the same script with link-time and dynamic CPython bindings. */
#define ADDON "Q:\\addons\\smoke"
#define SCRIPT ADDON "\\default.py"

static int run_addon(void)
{
    PyObject *dir = PyUnicode_FromString(ADDON);
    if (!dir)
        return -1;
    int rc = PyList_Insert(PySys_GetObject("path"), 0, dir);
    Py_DECREF(dir);
    if (rc < 0)
        return -1;

    PyObject *module = PyImport_AddModule("__main__");
    if (!module)
        return -1;
    PyObject *globals = PyModule_GetDict(module);
    PyObject *path = PyUnicode_FromString(SCRIPT);
    if (!path)
        return -1;
    FILE *fp = Py_fopen(path, "rb");
    Py_DECREF(path);
    if (!fp)
        return -1;
    PyObject *result = PyRun_FileExFlags(fp, SCRIPT, Py_file_input, globals, globals, 1, NULL);
    if (!result)
        return -1;
    Py_DECREF(result);
    return 0;
}
