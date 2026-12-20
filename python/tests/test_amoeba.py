import unittest

from amoeba import MAX_ID, Amoeba, AmoebaError


def _pattern(size):
    return bytes(i % 251 for i in range(size))


def _flip(data, offset):
    out = bytearray(data)
    out[offset] ^= 0xFF
    return bytes(out)


class TestItems(unittest.TestCase):
    def test_add_and_get_every_size_class(self):
        # the fixed-width types (0, 1, 2, 4 and 8 bytes), then the 1, 2 and 4
        # byte length types. These sizes round-trip exactly.
        sizes = [0, 1, 2, 4, 8, 9, 255, 256, 1000, 65535, 65536, 70000]
        with Amoeba() as am:
            for item_id, size in enumerate(sizes):
                am.add(item_id, _pattern(size))
            for item_id, size in enumerate(sizes):
                self.assertEqual(am.get(item_id), _pattern(size))

    def test_odd_sizes_are_padded_to_the_fixed_width_type(self):
        # The format has no length for the 4 and 8 byte types, so values of 3,
        # 5, 6 and 7 bytes come back padded to 4 or 8 bytes. Only the leading
        # bytes are meaningful; the padding contents are not checked.
        with Amoeba() as am:
            for item_id, (size, stored) in enumerate([(3, 4), (5, 8), (6, 8), (7, 8)]):
                am.add(item_id, _pattern(size))
                value = am.get(item_id)
                self.assertEqual(len(value), stored)
                self.assertEqual(value[:size], _pattern(size))

    def test_zero_length_value_is_empty_bytes(self):
        with Amoeba() as am:
            am.add(1, b"")
            self.assertEqual(am.get(1), b"")
            self.assertIn(1, am)

    def test_accepts_bytes_like_values(self):
        with Amoeba() as am:
            am.add(1, bytearray(b"abcd"))
            am.add(2, memoryview(b"efghijkl"))
            self.assertEqual(am[1], b"abcd")
            self.assertEqual(am[2], b"efghijkl")

    def test_id_boundaries(self):
        with Amoeba() as am:
            am.add(0, b"a")
            am.add(MAX_ID, b"b")
            self.assertEqual(am[MAX_ID], b"b")
            for bad in (-1, MAX_ID + 1, 0xFFFF):
                with self.assertRaises(ValueError):
                    am.add(bad, b"x")
                with self.assertRaises(ValueError):
                    am.get(bad)
                with self.assertRaises(ValueError):
                    am.delete(bad)
            self.assertEqual(len(am), 2)

    def test_id_must_be_int(self):
        with Amoeba() as am:
            for bad in ("1", 1.0, None, True):
                with self.assertRaises(TypeError):
                    am.add(bad, b"x")

    def test_duplicate_id_is_rejected(self):
        with Amoeba() as am:
            am.add(5, b"first!!!")
            with self.assertRaises(ValueError):
                am.add(5, b"second!!")
            self.assertEqual(am[5], b"first!!!")
            self.assertEqual(len(am), 1)

    def test_missing_id(self):
        with Amoeba() as am:
            with self.assertRaises(KeyError):
                am.get(7)
            with self.assertRaises(KeyError):
                am.delete(7)
            with self.assertRaises(KeyError):
                am[7]
            self.assertNotIn(7, am)

    def test_delete(self):
        with Amoeba() as am:
            am.add(1, b"one!")
            am.add(2, b"two!two!")
            am.add(3, b"three!!!")
            del am[2]
            self.assertEqual(am.items(), [(1, b"one!"), (3, b"three!!!")])
            am.delete(1)
            am.delete(3)
            self.assertEqual(len(am), 0)
            # an ID can be reused after deletion
            am.add(2, b"reused!!")
            self.assertEqual(am[2], b"reused!!")


class TestIteration(unittest.TestCase):
    def test_empty(self):
        with Amoeba() as am:
            self.assertEqual(am.items(), [])
            self.assertEqual(list(am), [])
            self.assertEqual(len(am), 0)

    def test_insertion_order(self):
        with Amoeba() as am:
            expected = [(30, b"c" * 20), (10, b""), (20, b"bb"), (MAX_ID, b"z" * 300)] 
            for item_id, value in expected:
                am.add(item_id, value)
            self.assertEqual(am.items(), expected)
            self.assertEqual(list(am), [30, 10, 20, MAX_ID])
            self.assertEqual(len(am), 4)

    def test_partial_iteration_is_safe(self):
        with Amoeba() as am:
            for i in range(5):
                am.add(i, b"x")
            it = iter(am)
            next(it)  # abandoning the iterator must not leak or break the amoeba
            del it
            self.assertEqual(len(am), 5)


class TestEncoding(unittest.TestCase):
    def test_round_trip(self):
        with Amoeba() as am:
            am.add(1, b"")
            am.add(2, b"\x01")
            am.add(3, bytes(range(200)))
            am.add(4, b"q" * 70000)
            data = am.encode()
        self.assertEqual(data[:2], b"AM")
        with Amoeba.decode(data) as decoded:
            self.assertEqual(decoded.items(), [
                (1, b""), (2, b"\x01"), (3, bytes(range(200))), (4, b"q" * 70000)])
            self.assertEqual(decoded.encode(), data)

    def test_decode_does_not_modify_input(self):
        with Amoeba() as am:
            am.add(1, b"hello!!!")
            data = am.encode()
        original = bytes(data)
        Amoeba.decode(data).close()
        self.assertEqual(data, original)

    def test_encode_empty(self):
        with Amoeba() as am:
            data = am.encode()
        with Amoeba.decode(data) as decoded:
            self.assertEqual(len(decoded), 0)

    def test_decode_errors(self):
        with Amoeba() as am:
            am.add(1, b"hello!!!")
            data = am.encode()
        cases = {
            "empty": (b"", -8),
            "short": (data[:5], -8),
            "signature": (_flip(data, 0), -6),
            "size": (data[:-1], -7),
            "crc": (_flip(data, len(data) - 1), -3),
        }
        for name, (bad, code) in cases.items():
            with self.subTest(name):
                with self.assertRaises(AmoebaError) as ctx:
                    Amoeba.decode(bad)
                self.assertEqual(ctx.exception.code, code)


class TestLifecycle(unittest.TestCase):
    def test_closed_amoeba_cannot_be_used(self):
        am = Amoeba()
        am.close()
        am.close()  # closing twice is harmless
        for call in (lambda: am.add(1, b"x"), lambda: am.get(1), lambda: am.items(),
                     lambda: am.encode(), lambda: am.delete(1)):
            with self.assertRaises(ValueError):
                call()
        self.assertEqual(repr(am), "<Amoeba (closed)>")

    def test_repr(self):
        with Amoeba() as am:
            am.add(1, b"x")
            self.assertEqual(repr(am), "<Amoeba items=1>")

    def test_many_items(self):
        with Amoeba() as am:
            for i in range(2000):
                am.add(i, i.to_bytes(2, "little"))
            self.assertEqual(len(am), 2000)
            self.assertEqual(am[1999], (1999).to_bytes(2, "little"))


if __name__ == "__main__":
    unittest.main()
