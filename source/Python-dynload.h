#define Py_OptimizeFlag *(_Py_OptimizeFlag_PTR())
#define Py_NoSiteFlag *(_Py_NoSiteFlag_PTR())
#define Py_VerboseFlag *(_Py_VerboseFlag_PTR())
#define PyModuleDef_Type *(PyModuleDef_Type_PTR())
#define PyModule_Type *(PyModule_Type_PTR())
#define PyExc_TypeError *(PyExc_TypeError_PTR())
#define _Py_NoneStruct *(_Py_NoneStruct_PTR())

extern int *_Py_OptimizeFlag_PTR();
extern int *_Py_NoSiteFlag_PTR();
extern int *_Py_VerboseFlag_PTR();
extern PyTypeObject *PyModuleDef_Type_PTR();
extern PyTypeObject *PyModule_Type_PTR();
extern PyObject **PyExc_TypeError_PTR();
extern PyObject *_Py_NoneStruct_PTR(void);

extern int PythonLoaded(HMODULE hmod);
