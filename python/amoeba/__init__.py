"""Python binding for the amoeba TLV serialization library.

An :class:`Amoeba` maps integer IDs (0 to :data:`MAX_ID`) to ``bytes`` values.
It wraps ``libamoeba`` using :mod:`ctypes`, so the shared library must be
available: set ``AMOEBA_LIBRARY`` to its path, place it next to this package,
or install it where the system loader can find it.
"""

from ._amoeba import (
    ERR_ARG,
    ERR_CRC,
    ERR_DATA,
    ERR_DNE,
    ERR_EXISTS,
    ERR_MEM,
    ERR_SIG,
    ERR_SZ,
    ERR_TRUNC,
    ERR_VER,
    MAX_ID,
    Amoeba,
    AmoebaError,
)

__all__ = [
    "Amoeba",
    "AmoebaError",
    "MAX_ID",
    "ERR_ARG",
    "ERR_CRC",
    "ERR_DATA",
    "ERR_DNE",
    "ERR_EXISTS",
    "ERR_MEM",
    "ERR_SIG",
    "ERR_SZ",
    "ERR_TRUNC",
    "ERR_VER",
]
