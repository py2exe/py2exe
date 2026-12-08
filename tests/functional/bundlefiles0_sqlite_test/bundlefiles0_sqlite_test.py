import ctypes
import os

# Verify _memimporter does not clobber an existing SetDllDirectoryW setting
_kernel32 = ctypes.windll.kernel32
_custom_dll_dir = os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32")
assert _kernel32.SetDllDirectoryW(_custom_dll_dir)
try:
    import sqlite3

    _buf = ctypes.create_unicode_buffer(1024)
    _length = _kernel32.GetDllDirectoryW(len(_buf), _buf)
    assert _length > 0 and _buf.value == _custom_dll_dir, f"SetDllDirectoryW was clobbered: {_buf.value!r}"
finally:
    _kernel32.SetDllDirectoryW(None)

print('sqlite3 version: {}'.format(sqlite3.version))

conn = sqlite3.connect('test.db')
c = conn.cursor()
c.execute('''CREATE TABLE stocks
             (date text, trans text, symbol text, qty real, price real)''')
c.execute("INSERT INTO stocks VALUES ('2006-01-05','BUY','RHAT',100,35.14)")
conn.commit()

for row in c.execute('SELECT * FROM stocks ORDER BY price'):
        out = row

print('sqlite3 test output: {}'.format(out))
assert str(out) == "('2006-01-05', 'BUY', 'RHAT', 100.0, 35.14)"

conn.close()
os.remove('test.db')
