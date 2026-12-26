r"""zipextimporter - an importer which can import extension modules
from zipfiles without unpacking them to the file system.

This file and _memimporter.pyd is part of the py2exe package.

Overview
========

zipextimporter.py contains the ZipExtImporter class which allows to
load Python binary extension modules contained in a zip.archive,
without unpacking them to the file system.

Call the zipextimporter.install() function to install the import hook,
add a zip-file containing .pyd or .dll extension modules to sys.path,
and import them.

It uses the _memimporter extension which uses code from Joachim
Bauch's MemoryModule library.  This library emulates the win32 api
function LoadLibrary.

Sample usage
============

You have to prepare a zip-archive 'lib.zip' containing
your Python's _socket.pyd for this example to work.

>>> import zipextimporter
>>> zipextimporter.install()
>>> import sys
>>> sys.path.insert(0, "lib.zip")
>>> import _socket
>>> print(_socket)
<module '_socket' from 'lib.zip\_socket.pyd'>
>>> _socket.__file__
'lib.zip\\_socket.pyd'
>>> _socket.__loader__
<ZipExtensionImporter object 'lib.zip'>
>>> # Reloading also works correctly:
>>> _socket is reload(_socket)
True
>>>

"""
import sys
import zipimport

from importlib import machinery
from importlib import util

# _memimporter is a module built into the py2exe runstubs.
import _memimporter

class ZipExtensionImporter(zipimport.zipimporter):
    _suffixes = machinery.EXTENSION_SUFFIXES

    def find_spec(self, name, path=None):
        if hasattr(zipimport.zipimporter, "find_spec"):
            spec = super().find_spec(name, path)
            if spec is not None:
                return spec
        fullname = name.replace(".", "\\")
        for s in self._suffixes:
            candidate = fullname + s
            if candidate in self._files:
                origin = "%s\\%s" % (self.archive, candidate)
                return util.spec_from_loader(name, self, origin=origin)
        return None

    def find_data(self, filename):
        # Try direct lookup first (e.g., "_ctypes.cp314-mingw_x86_64_ucrt.pyd")
        try:
            return zipimport.zipimporter.get_data(self, filename)
        except OSError:
            pass
        # Case-insensitive search across all files in the archive (for dependent DLLs like libffi-8.dll)
        target = filename.replace("/", "\\").lower()
        for entry in self._files:
            if entry.lower() == target or entry.lower().endswith("\\" + target):
                return zipimport.zipimporter.get_data(self, entry)
        raise FileNotFoundError(filename)

    def load_module(self, fullname):
        verbose = _memimporter.get_verbose_flag()

        if fullname in sys.modules:
            mod = sys.modules[fullname]
            if verbose:
                sys.stderr.write(
                    "import %s # previously loaded from zipfile %s\n"
                    % (fullname, self.archive))
            return mod
        try:
            return zipimport.zipimporter.load_module(self, fullname)
        except ImportError as err:
            if verbose:
                sys.stderr.write("error loading %s: %s\n"% (fullname, err))

            if sys.version_info >= (3, 0):
                # name of initfunction
                initname = "PyInit_" + fullname.split(".")[-1]
            else:
                # name of initfunction
                initname = "init" + fullname.split(".")[-1]
            filename = fullname.replace(".", "\\")
            if filename in ("pywintypes", "pythoncom"):
                filename = filename + "%d%d" % sys.version_info[:2]
                suffixes = ('.dll',)
            else:
                suffixes = self._suffixes
            for s in suffixes:
                path = filename + s
                if path in self._files:
                    if verbose > 1:
                        sys.stderr.write("# found %s in zipfile %s\n"
                                         % (path, self.archive))
                    full_origin = "%s\\%s" % (self.archive, path)
                    spec = util.spec_from_loader(fullname, self, origin=full_origin)
                    mod = _memimporter.import_module(fullname, path,
                                                     initname,
                                                     self.find_data, spec)
                    mod.__file__ = full_origin
                    mod.__loader__ = self
                    mod.__memimported__ = True
                    _memimporter.exec_module(mod)
                    sys.modules[fullname] = mod
                    if verbose:
                        sys.stderr.write("import %s # loaded from zipfile %s\n"
                                         % (fullname, mod.__file__))
                    return mod
            raise zipimport.ZipImportError("can't find module %s" % fullname) from err

    @property
    def _files(self):
        if "_files" in self.__dict__:
            return self.__dict__["_files"]
        cache = self.__dict__.get("_cached_files")
        if cache is None:
            cache = {}
            with open(self.archive, "rb") as f:
                f.seek(0, 2)
                file_size = f.tell()
                # Search backwards up to 65KB + 22 bytes for End-of-Central-Directory signature (0x06054b50)
                read_len = min(file_size, 65557)
                f.seek(file_size - read_len)
                tail = f.read(read_len)
                eocd_pos = tail.rfind(b"PK\x05\x06")
                if eocd_pos != -1:
                    cd_size = int.from_bytes(tail[eocd_pos + 12 : eocd_pos + 16], "little")
                    cd_offset = int.from_bytes(tail[eocd_pos + 16 : eocd_pos + 20], "little")
                    # Handle executable overlays where archive starts after PE stub
                    archive_base = (file_size - read_len + eocd_pos) - (cd_offset + cd_size)
                    f.seek(archive_base + cd_offset)
                    cd_data = f.read(cd_size)

                    pos = 0
                    while pos + 46 <= len(cd_data):
                        if cd_data[pos : pos + 4] != b"PK\x01\x02":
                            break
                        name_len = int.from_bytes(cd_data[pos + 28 : pos + 30], "little")
                        extra_len = int.from_bytes(cd_data[pos + 30 : pos + 32], "little")
                        comment_len = int.from_bytes(cd_data[pos + 32 : pos + 34], "little")
                        raw_name = cd_data[pos + 46 : pos + 46 + name_len].decode("utf-8", "replace")
                        cache[raw_name.replace("/", "\\")] = None
                        pos += 46 + name_len + extra_len + comment_len
            self.__dict__["_cached_files"] = cache
        return cache

    @_files.setter
    def _files(self, value):
        self.__dict__["_files"] = value

    if sys.version_info >= (3, 10):
        def create_module(self, spec):
            mod = super().create_module(spec)
            if mod is None:
                verbose = _memimporter.get_verbose_flag()
                fullname = spec.name

                filename = fullname.replace(".", "\\")
                suffixes = self._suffixes
                initname = "PyInit_" + fullname.split(".")[-1]

                for s in suffixes:
                    path = filename + s
                    if path in self._files:
                        if verbose > 1:
                            sys.stderr.write("# found %s in zipfile %s\n"
                                            % (path, self.archive))
                        mod = _memimporter.import_module(fullname, path,
                                                        initname,
                                                        self.find_data, spec)
                        mod.__file__ = "%s\\%s" % (self.archive, path)
                        mod.__loader__ = self
                        mod.__memimported__ = True
                        if verbose:
                            sys.stderr.write("import %s # loaded from zipfile %s\n"
                                            % (fullname, mod.__file__))
                        return mod
                # raise zipimport.ZipImportError("can't find module %s" % fullname)

    if sys.version_info >= (3, 10):
        def exec_module(self, module):
            if hasattr(module, '__memimported__'):
                _memimporter.exec_module(module)
            else:
                super().exec_module(module)

    def __repr__(self):
        return "<%s object %r>" % (self.__class__.__name__, self.archive)

def install():
    "Install the zipextimporter"
    sys.path_hooks.insert(0, ZipExtensionImporter)
    # Not sure if this is needed...
    sys.path_importer_cache.clear()
    ## # Not sure if this is needed...
    ## import importlib
    ## importlib.invalidate_caches()
