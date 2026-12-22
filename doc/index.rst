amoeba
======

API documentation for the ``amoeba`` C library and its Python binding.

C library
---------

Return codes
~~~~~~~~~~~~

.. autodoxygenfile:: amoeba.h
   :project: amoeba
   :sections: define

Functions
~~~~~~~~~

.. autodoxygenfile:: amoeba.h
   :project: amoeba
   :sections: func

Python binding
--------------

The ``amoeba`` Python package wraps the C library with :mod:`ctypes`. Put the
``python`` directory on ``PYTHONPATH`` and make the shared library available
(see :class:`amoeba.Amoeba` and the ``AMOEBA_LIBRARY`` environment variable).

.. code-block:: python

   from amoeba import Amoeba

   with Amoeba() as am:
       am.add(1, b"\x2a")
       am.add(2, b"hello world")
       am.get(2)            # b"hello world"
       data = am.encode()

   with Amoeba.decode(data) as am:
       am.items()           # [(1, b"*"), (2, b"hello world")]

Missing IDs raise :exc:`KeyError`, invalid or duplicate IDs raise
:exc:`ValueError`, and library errors raise :exc:`amoeba.AmoebaError`.

.. autoclass:: amoeba.Amoeba
   :members:

.. autoexception:: amoeba.AmoebaError

.. autodata:: amoeba.MAX_ID

.. autodata:: amoeba.ERR_ARG

.. autodata:: amoeba.ERR_DATA

.. autodata:: amoeba.ERR_CRC

.. autodata:: amoeba.ERR_DNE

.. autodata:: amoeba.ERR_MEM

.. autodata:: amoeba.ERR_SIG

.. autodata:: amoeba.ERR_SZ

.. autodata:: amoeba.ERR_TRUNC

.. autodata:: amoeba.ERR_EXISTS
.. autodata:: amoeba.ERR_VER
