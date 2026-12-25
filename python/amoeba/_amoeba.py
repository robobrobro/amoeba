"""ctypes wrapper around libamoeba."""

import ctypes
import ctypes.util
import os
import sys
from pathlib import Path

#: Largest item ID that fits in a tag (13 bits)
MAX_ID = 0x1FFF

_OK, _STOP = 0, 1

#: Invalid argument (``AMOEBA_ERR_ARG``); :attr:`AmoebaError.code` holds these values
ERR_ARG = -1
#: Invalid data (``AMOEBA_ERR_DATA``)
ERR_DATA = -2
#: Invalid CRC (``AMOEBA_ERR_CRC``)
ERR_CRC = -3
#: Item does not exist (``AMOEBA_ERR_DNE``)
ERR_DNE = -4
#: Memory allocation failure (``AMOEBA_ERR_MEM``)
ERR_MEM = -5
#: Invalid signature (``AMOEBA_ERR_SIG``)
ERR_SIG = -6
#: Invalid size (``AMOEBA_ERR_SZ``)
ERR_SZ = -7
#: Input data truncated (``AMOEBA_ERR_TRUNC``)
ERR_TRUNC = -8
#: An item with that ID already exists (``AMOEBA_ERR_EXISTS``)
ERR_EXISTS = -9
#: Unsupported format version or header flag (``AMOEBA_ERR_VER``)
ERR_VER = -10

_ERR_NAMES = {
    ERR_ARG: "ERR_ARG (invalid argument)",
    ERR_DATA: "ERR_DATA (invalid data)",
    ERR_CRC: "ERR_CRC (invalid CRC)",
    ERR_DNE: "ERR_DNE (does not exist)",
    ERR_MEM: "ERR_MEM (memory allocation failure)",
    ERR_SIG: "ERR_SIG (invalid signature)",
    ERR_SZ: "ERR_SZ (invalid size)",
    ERR_TRUNC: "ERR_TRUNC (input data truncated)",
    ERR_EXISTS: "ERR_EXISTS (item already exists)",
    ERR_VER: "ERR_VER (unsupported version)",
}


class AmoebaError(Exception):
    """An error reported by libamoeba; ``code`` is the ``AMOEBA_ERR_*`` value."""

    def __init__(self, code):
        self.code = code
        super().__init__(_ERR_NAMES.get(code, "error %d" % code))


def _library_names():
    if sys.platform == "win32":
        return ["amoeba.dll", "libamoeba.dll"]
    if sys.platform == "darwin":
        return ["libamoeba.dylib"]
    return ["libamoeba.so"]


def _load():
    candidates = []
    env = os.environ.get("AMOEBA_LIBRARY")
    if env:
        candidates.append(env)
    here = Path(__file__).resolve().parent
    candidates += [str(here / name) for name in _library_names()]
    found = ctypes.util.find_library("amoeba")
    if found:
        candidates.append(found)

    errors = []
    for path in candidates:
        try:
            return ctypes.CDLL(path)
        except OSError as exc:
            errors.append("%s: %s" % (path, exc))
    raise ImportError(
        "could not load libamoeba; set AMOEBA_LIBRARY to its path"
        + ("\n" + "\n".join(errors) if errors else "")
    )


def _libc_free():
    if sys.platform == "win32":
        return ctypes.cdll.msvcrt.free
    return ctypes.CDLL(None).free


_lib = _load()
_free = _libc_free()
_free.argtypes = [ctypes.c_void_p]
_free.restype = None

_p_void = ctypes.c_void_p
_pp_void = ctypes.POINTER(ctypes.c_void_p)
_p_size = ctypes.POINTER(ctypes.c_size_t)

_lib.amoeba_alloc.argtypes = [_pp_void]
_lib.amoeba_free.argtypes = [_p_void]
_lib.amoeba_free.restype = None
_lib.amoeba_add.argtypes = [_pp_void, ctypes.c_uint16, _p_void, ctypes.c_size_t]
_lib.amoeba_get.argtypes = [_p_void, ctypes.c_uint16, _pp_void, _p_size]
_lib.amoeba_del.argtypes = [_pp_void, ctypes.c_uint16]
_lib.amoeba_iterate.argtypes = [_p_void, _pp_void]
_lib.amoeba_iter_free.argtypes = [_p_void]
_lib.amoeba_iter_free.restype = None
_lib.amoeba_iter_get.argtypes = [
    _p_void, ctypes.POINTER(ctypes.c_uint16), _pp_void, _p_size
]
_lib.amoeba_encode.argtypes = [_p_void, _pp_void, _p_size]
_lib.amoeba_decode.argtypes = [_p_void, ctypes.c_size_t, _pp_void]


def _check(rc):
    """Raise the Python exception that matches a libamoeba error code."""
    if rc < 0:
        if rc == ERR_MEM:
            raise MemoryError("libamoeba could not allocate memory")
        raise AmoebaError(rc)


def _check_id(item_id):
    if not isinstance(item_id, int):
        raise TypeError("item ID must be an int, not %s" % type(item_id).__name__)
    if not 0 <= item_id <= MAX_ID:
        raise ValueError("item ID must be between 0 and %d" % MAX_ID)


class Amoeba:
    """A collection of items, each a ``bytes`` value stored under an integer ID.

    Item IDs are unique and kept in insertion order. Use as a context manager,
    or call :meth:`close`, to free the native memory promptly; it is also freed
    when the object is garbage collected.

    The encoded form records its byte order. A value of exactly 2, 4 or 8 bytes
    is taken to be an integer, so :meth:`decode` reverses its bytes if the
    encoding came from a host of the other byte order. Values of other sizes
    are never changed.
    """

    def __init__(self):
        self._ptr = ctypes.c_void_p(None)
        _check(_lib.amoeba_alloc(ctypes.byref(self._ptr)))

    @classmethod
    def decode(cls, data):
        """Create an Amoeba from the serialized ``bytes`` produced by :meth:`encode`."""
        data = bytes(data)
        ptr = ctypes.c_void_p(None)
        _check(_lib.amoeba_decode(data, len(data), ctypes.byref(ptr)))
        obj = cls.__new__(cls)
        obj._ptr = ptr
        return obj

    def encode(self):
        """Serialize to ``bytes`` (signature, version, CRC-32, then the items)."""
        self._require_open()
        out = ctypes.c_void_p(None)
        size = ctypes.c_size_t(0)
        _check(_lib.amoeba_encode(self._ptr, ctypes.byref(out), ctypes.byref(size)))
        try:
            return ctypes.string_at(out.value, size.value)
        finally:
            _free(out)

    def add(self, item_id, value):
        """Add an item. Raises ``ValueError`` if ``item_id`` is already present."""
        self._require_open()
        _check_id(item_id)
        value = bytes(value)
        buf = ctypes.create_string_buffer(value, len(value)) if value else None
        rc = _lib.amoeba_add(ctypes.byref(self._ptr), item_id, buf, len(value))
        if rc == ERR_EXISTS:
            raise ValueError("item ID %d already exists" % item_id)
        _check(rc)

    def get(self, item_id):
        """Return the value stored under ``item_id``; ``KeyError`` if absent."""
        self._require_open()
        _check_id(item_id)
        data = ctypes.c_void_p(None)
        size = ctypes.c_size_t(0)
        rc = _lib.amoeba_get(self._ptr, item_id, ctypes.byref(data), ctypes.byref(size))
        if rc == ERR_DNE:
            raise KeyError(item_id)
        _check(rc)
        # zero-length values leave the data pointer untouched
        return ctypes.string_at(data.value, size.value) if size.value else b""

    def delete(self, item_id):
        """Remove an item; ``KeyError`` if absent."""
        self._require_open()
        _check_id(item_id)
        rc = _lib.amoeba_del(ctypes.byref(self._ptr), item_id)
        if rc == ERR_DNE:
            raise KeyError(item_id)
        _check(rc)

    def items(self):
        """Return a list of ``(id, value)`` pairs in insertion order.

        The list is built in one pass, so it is not affected by later changes.
        """
        self._require_open()
        result = []
        it = ctypes.c_void_p(None)
        try:
            rc = _lib.amoeba_iterate(self._ptr, ctypes.byref(it))
            while rc == _OK:
                item_id = ctypes.c_uint16(0)
                data = ctypes.c_void_p(None)
                size = ctypes.c_size_t(0)
                _check(_lib.amoeba_iter_get(
                    it, ctypes.byref(item_id), ctypes.byref(data), ctypes.byref(size)))
                value = ctypes.string_at(data.value, size.value) if size.value else b""
                result.append((item_id.value, value))
                rc = _lib.amoeba_iterate(self._ptr, ctypes.byref(it))
            if rc != _STOP:
                _check(rc)
        finally:
            # libamoeba frees the iterator itself when iteration completes
            if it.value is not None:
                _lib.amoeba_iter_free(it)
        return result

    def close(self):
        """Free the native memory. The object cannot be used afterwards."""
        if self._ptr.value is not None:
            _lib.amoeba_free(self._ptr)
            self._ptr = ctypes.c_void_p(None)

    def _require_open(self):
        if self._ptr.value is None:
            raise ValueError("operation on a closed Amoeba")

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def __del__(self):
        try:
            self.close()
        except Exception:
            pass

    def __getitem__(self, item_id):
        return self.get(item_id)

    def __delitem__(self, item_id):
        self.delete(item_id)

    def __contains__(self, item_id):
        try:
            self.get(item_id)
        except KeyError:
            return False
        return True

    def __iter__(self):
        return iter([item_id for item_id, _ in self.items()])

    def __len__(self):
        return len(self.items())

    def __repr__(self):
        if self._ptr.value is None:
            return "<Amoeba (closed)>"
        return "<Amoeba items=%d>" % len(self)
