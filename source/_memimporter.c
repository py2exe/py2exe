// Need to define these to be able to use SetDllDirectory.
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0502
#define NTDDI_VERSION 0x05020000
#include <Python.h>
#include <windows.h>
#include <string.h>

static char module_doc[] =
"Importer which can load extension modules from memory";

#include "MemoryModuleWrapper.h"
#include "MyLoadLibrary.h"
#include "actctx.h"

#include "Python-dynload.h"

static PyObject *
import_module(PyObject *self, PyObject *args)
{
	const char *modname;
	const char *pathname;
	const char *init_func_name;
	PyObject *findproc = NULL;
	PyObject *spec = Py_None;

	if (!PyArg_ParseTuple(args, "sssO|O:import_module", &modname, &pathname, &init_func_name, &findproc, &spec)) {
		return NULL;
	}

	/* Check sys.modules first (replaces removed _PyImport_FindExtensionObject) */
	PyObject *modules = PyImport_GetModuleDict();
	PyObject *existing = PyDict_GetItemString(modules, modname);
	if (existing != NULL) {
		Py_INCREF(existing);
		return existing;
	}

	/* Load the PE image from memory via MemoryModulePP wrapper */
	HMODULE hmod = MyLoadLibrary(pathname, NULL, 0, findproc);
	if (!hmod) {
		PyErr_Format(PyExc_ImportError, "MemoryLoadLibrary failed for %s", pathname);
		return NULL;
	}

	typedef PyObject *(*initfunc_t)(void);
	initfunc_t pinit = (initfunc_t)MyGetProcAddress(hmod, init_func_name);
	if (!pinit) {
		MyFreeLibrary(hmod);
		PyErr_Format(PyExc_ImportError, "dynamic module does not define module export function (%s)", init_func_name);
		return NULL;
	}

	/* Call PyInit_<name> */
	PyObject *m = (*pinit)();
	if (m == NULL) {
		if (!PyErr_Occurred()) {
			PyErr_Format(PyExc_SystemError, "initialization of %s failed without raising an exception", modname);
		}
		return NULL;
	}

	/* Branch 1: Legacy single-phase initialization (m is a PyModuleObject with __dict__) */
	if (PyModule_Check(m)) {
		PyObject *name_obj = PyUnicode_FromString(modname);
		if (name_obj) {
			PyObject_SetAttrString(m, "__name__", name_obj);
			Py_DECREF(name_obj);
		}
		PyObject *file_obj = PyUnicode_FromString(pathname);
		if (file_obj) {
			PyObject_SetAttrString(m, "__file__", file_obj);
			Py_DECREF(file_obj);
		}
		if (PyErr_Occurred()) {
			Py_DECREF(m);
			return NULL;
		}
		if (PyDict_SetItemString(modules, modname, m) < 0) {
			Py_DECREF(m);
			return NULL;
		}
		return m;
	}

	/* Branch 2: Multi-phase initialization (PEP 489: m is a PyModuleDef*) */
	PyModuleDef *def = (PyModuleDef *)m;
	if (PyModuleDef_Init(def) == NULL) {
		return NULL;
	}

	if (spec == NULL || spec == Py_None) {
		PyErr_Format(PyExc_SystemError, "missing ModuleSpec for multi-phase module %s", modname);
		return NULL;
	}

	PyObject *mod = PyModule_FromDefAndSpec(def, spec);
	if (!mod) {
		return NULL;
	}

	PyObject *cap = PyCapsule_New(def, "py2exe._memimporter.def", NULL);
	if (cap) {
		PyObject_SetAttrString(mod, "__py2exe_def__", cap);
		Py_DECREF(cap);
	}
	if (PyErr_Occurred()) {
		Py_DECREF(mod);
		return NULL;
	}

	return mod;
}

static PyObject *
exec_module(PyObject *self, PyObject *mod)
{
	if (!PyModule_Check(mod)) {
		PyErr_SetString(PyExc_TypeError, "exec_module expects a module object");
		return NULL;
	}

	/* Check if this module was created via multi-phase init */
	PyObject *cap = PyObject_GetAttrString(mod, "__py2exe_def__");
	if (!cap) {
		PyErr_Clear();
		/* Single-phase modules are already executed during PyInit_ */
		Py_RETURN_NONE;
	}

	PyModuleDef *def = (PyModuleDef *)PyCapsule_GetPointer(cap, "py2exe._memimporter.def");
	Py_DECREF(cap);
	PyObject_DelAttrString(mod, "__py2exe_def__");

	if (!def) {
		return NULL;
	}

	if (PyModule_ExecDef(mod, def) < 0) {
		return NULL;
	}

	Py_RETURN_NONE;
}

static PyObject *
get_verbose_flag(PyObject *self, PyObject *Py_UNUSED(ignored))
{
	return PyLong_FromLong(Py_VerboseFlag);
}

static PyMethodDef methods[] = {
	{ "import_module", import_module, METH_VARARGS,
	  "Load a C extension from memory" },
	{ "exec_module", exec_module, METH_O,
	  "Execute a multi-phase C extension module" },
	{ "get_verbose_flag", get_verbose_flag, METH_NOARGS,
	  "Return the Py_Verbose flag" },
	{ NULL, NULL, 0, NULL },
};

static struct PyModuleDef moduledef = {
	PyModuleDef_HEAD_INIT,
	"_memimporter", /* m_name */
	module_doc, /* m_doc */
	-1, /* m_size */
	methods, /* m_methods */
	NULL, /* m_reload */
	NULL, /* m_traverse */
	NULL, /* m_clear */
	NULL, /* m_free */
};


PyMODINIT_FUNC PyInit__memimporter(void)
{
    /* Initialize MemoryModulePP NTDLL structures & TLS tables once */
    MemModuleInit();
    Py_AtExit(MemModuleCleanup);

	return PyModule_Create(&moduledef);
}
