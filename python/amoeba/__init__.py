"""Python binding for the amoeba TLV serialization library.

An :class:`Amoeba` maps integer IDs (0 to :data:`MAX_ID`) to ``bytes`` values.
It wraps ``libamoeba`` using :mod:`ctypes`, so the shared library must be
available: set ``AMOEBA_LIBRARY`` to its path, place it next to this package,
or install it where the system loader can find it.
"""

from ._amoeba import MAX_ID, Amoeba, AmoebaError

__all__ = ["MAX_ID", "Amoeba", "AmoebaError"]
