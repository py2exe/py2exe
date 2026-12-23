#define Py_OptimizeFlag *(_Py_OptimizeFlag_PTR())
#define Py_NoSiteFlag *(_Py_NoSiteFlag_PTR())
#define Py_VerboseFlag *(_Py_VerboseFlag_PTR())
#if (PY_VERSION_HEX < 0x030C0000)
#define _Py_PackageContext *(__Py_PackageContext_PTR())
#endif
#define PyModuleDef_Type *(PyModuleDef_Type_PTR())

extern int *_Py_OptimizeFlag_PTR();
extern int *_Py_NoSiteFlag_PTR();
extern int *_Py_VerboseFlag_PTR();
#if (PY_VERSION_HEX < 0x030C0000)
extern char **__Py_PackageContext_PTR();
#endif
extern PyTypeObject *PyModuleDef_Type_PTR();

extern int PythonLoaded(HMODULE hmod);
