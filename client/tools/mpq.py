"""Reading and writing MPQ archives through StormLib (ctypes), and finding files the way the 3.3.5a client does."""
import ctypes, re, struct
from pathlib import Path

class MPQError(RuntimeError):pass
class Storm:
    def __init__(self,lib):
        self.l=ctypes.CDLL(str(lib));l=self.l;H=ctypes.c_void_p;D=ctypes.c_uint32
        l.SFileOpenArchive.argtypes=[ctypes.c_char_p,D,D,ctypes.POINTER(H)];l.SFileOpenArchive.restype=ctypes.c_bool
        l.SFileHasFile.argtypes=[H,ctypes.c_char_p];l.SFileHasFile.restype=ctypes.c_bool
        l.SFileOpenFileEx.argtypes=[H,ctypes.c_char_p,D,ctypes.POINTER(H)];l.SFileOpenFileEx.restype=ctypes.c_bool
        l.SFileGetFileSize.argtypes=[H,ctypes.POINTER(D)];l.SFileGetFileSize.restype=D
        l.SFileReadFile.argtypes=[H,ctypes.c_void_p,D,ctypes.POINTER(D),ctypes.c_void_p];l.SFileReadFile.restype=ctypes.c_bool
        l.SFileCloseFile.argtypes=[H];l.SFileCloseFile.restype=ctypes.c_bool
        l.SFileCloseArchive.argtypes=[H];l.SFileCloseArchive.restype=ctypes.c_bool
        l.SFileRemoveFile.argtypes=[H,ctypes.c_char_p,D];l.SFileRemoveFile.restype=ctypes.c_bool
        l.SFileCreateFile.argtypes=[H,ctypes.c_char_p,ctypes.c_uint64,D,D,D,ctypes.POINTER(H)];l.SFileCreateFile.restype=ctypes.c_bool
        l.SFileWriteFile.argtypes=[H,ctypes.c_void_p,D,D];l.SFileWriteFile.restype=ctypes.c_bool
        l.SFileFinishFile.argtypes=[H];l.SFileFinishFile.restype=ctypes.c_bool
        l.SFileFlushArchive.argtypes=[H];l.SFileFlushArchive.restype=ctypes.c_bool
        l.SFileGetMaxFileCount.argtypes=[H];l.SFileGetMaxFileCount.restype=D
        l.SFileSetMaxFileCount.argtypes=[H,D];l.SFileSetMaxFileCount.restype=ctypes.c_bool
    def open(self,path,readonly=True):
        h=ctypes.c_void_p()
        if not self.l.SFileOpenArchive(str(path).encode(),0,0x100 if readonly else 0,ctypes.byref(h)):raise MPQError('Cannot open archive '+Path(path).name)
        return h
    def close(self,h):self.l.SFileCloseArchive(h)
    def has(self,h,name):return bool(self.l.SFileHasFile(h,name.encode()))
    def read(self,h,name):
        f=ctypes.c_void_p()
        if not self.l.SFileOpenFileEx(h,name.encode(),0,ctypes.byref(f)):raise MPQError('Cannot open '+name)
        try:
            n=self.l.SFileGetFileSize(f,None);buf=ctypes.create_string_buffer(n);got=ctypes.c_uint32()
            if not self.l.SFileReadFile(f,buf,n,ctypes.byref(got),None) or got.value!=n:raise MPQError('Short read of '+name)
            return buf.raw[:n]
        finally:self.l.SFileCloseFile(f)
    def replace(self,h,name,data):
        if self.has(h,name) and not self.l.SFileRemoveFile(h,name.encode(),0):raise MPQError('Cannot remove old '+name)
        f=ctypes.c_void_p()
        if not self.l.SFileCreateFile(h,name.encode(),0,len(data),0,0x200|0x80000000,ctypes.byref(f)):
            mx=self.l.SFileGetMaxFileCount(h)
            if not self.l.SFileSetMaxFileCount(h,mx*2) or not self.l.SFileCreateFile(h,name.encode(),0,len(data),0,0x200|0x80000000,ctypes.byref(f)):raise MPQError('Cannot add '+name)
        if not self.l.SFileWriteFile(f,data,len(data),0x02) or not self.l.SFileFinishFile(f):raise MPQError('Cannot write '+name)
        if not self.l.SFileFlushArchive(h):raise MPQError('Cannot flush archive')
def archives(data):
    """Root patches in ascending client priority: patch, patch-2.., then lettered patches A-Z."""
    found={p.name.lower():p for p in data.iterdir() if p.is_file() and p.name.lower().startswith('patch') and p.name.lower().endswith('.mpq')}
    def key(n):
        stem=n[:-4];suffix=stem[6:] if stem.startswith('patch-') else ''
        return (0,0,'') if not suffix else ((1,int(suffix),'') if suffix.isdigit() else (2,0,suffix))
    return [found[n] for n in sorted(found,key=key)]

def locale_archives(data):
    """Locale archives, highest client priority first: patch-xxXX-3, -2, patch-xxXX, locale-xxXX."""
    dirs = [d for d in data.iterdir() if d.is_dir() and re.fullmatch('[a-z]{2}[A-Z]{2}', d.name)]
    out = []
    for d in dirs:
        loc = d.name.lower()
        for p in d.iterdir():
            m = re.fullmatch(r'(?:patch-%s(?:-([0-9a-z]))?|(locale)-%s)\.mpq' % (loc, loc), p.name.lower())
            if m and p.is_file(): out.append(((0,) if m.group(2) else (1, m.group(1) or ''), p))
    return [p for _, p in sorted(out, key=lambda x: x[0], reverse=True)]



def every_archive(data):
    """All archives of the client, the ones that win first."""
    root = list(reversed(archives(data)))
    other = {p.name.lower(): p for p in data.iterdir() if p.is_file() and p.name.lower().endswith('.mpq') and p not in root}
    base = [other.pop(n) for n in ('lichking.mpq', 'expansion.mpq', 'common-2.mpq', 'common.mpq') if n in other]
    return locale_archives(data) + root + base + [other[n] for n in sorted(other)]


def write_archive(storm, path, files):
    """A new archive with these files, read back and compared."""
    l = storm.l; D = ctypes.c_uint32; H = ctypes.c_void_p
    l.SFileCreateArchive.argtypes = [ctypes.c_char_p, D, D, ctypes.POINTER(H)]; l.SFileCreateArchive.restype = ctypes.c_bool
    h = H()
    if not l.SFileCreateArchive(str(path).encode(), 0x00100000, max(1024, 2 * len(files)), ctypes.byref(h)): raise MPQError('Cannot create ' + Path(path).name)
    try:
        for name, data in files.items():
            f = H()
            if not l.SFileCreateFile(h, name.encode(), 0, len(data), 0, 0x200 | 0x80000000, ctypes.byref(f)) or not l.SFileWriteFile(f, data, len(data), 0x02) or not l.SFileFinishFile(f):
                raise MPQError('Cannot write ' + name)
        if not l.SFileFlushArchive(h): raise MPQError('Cannot flush ' + Path(path).name)
    finally: storm.close(h)
    h = storm.open(path)
    try:
        for name, data in files.items():
            if storm.read(h, name) != data: raise MPQError('Verification failed: ' + name)
    finally: storm.close(h)


def listing(storm, h):
    raw = storm.read(h, '(listfile)') if storm.has(h, '(listfile)') else b''
    return [n.strip() for n in raw.decode('latin-1').replace(';', '\n').splitlines() if n.strip()]
