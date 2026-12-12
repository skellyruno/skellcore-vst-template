import concurrent.futures
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.exceptions import InvalidSignature
from activation import ActivationStore, ActivationError

O, P = b'o'*16, b'p'*16
D = lambda i: i.to_bytes(32, 'big')


class ActivationTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.path = Path(self.tmp.name) / 'license.db'
        self.key = Ed25519PrivateKey.generate()
        self.store = ActivationStore(self.path, self.key, 7)
        self.store.grant(O, P)

    def test_signature_and_retry(self):
        t = self.store.activate(O, P, D(1))
        self.assertEqual(len(t), 140)
        self.assertEqual(t[:12], b'SKELLIC1\x00\x00\x00\x07')
        self.assertEqual(t[12:28], P)
        self.assertEqual(t[44:76], D(1))
        self.key.public_key().verify(t[76:], t[:76])
        for i in range(len(t)):
            bad = bytearray(t); bad[i] ^= 1
            with self.assertRaises(InvalidSignature):
                self.key.public_key().verify(bytes(bad[76:]), bytes(bad[:76]))
        reopened = ActivationStore(self.path, self.key, 7)
        self.assertEqual(reopened.activate(O, P, D(1)), t)

    def test_transfer_and_isolation(self):
        a = self.store.activate(O, P, D(1))
        self.store.activate(O, P, D(2))
        with self.assertRaisesRegex(ActivationError, 'device_limit'):
            self.store.activate(O, P, D(3))
        with self.assertRaisesRegex(ActivationError, 'not_owned'):
            self.store.activate(b'x'*16, P, D(1))
        self.assertFalse(self.store.deactivate(b'x'*16, P, a[28:44]))
        self.assertTrue(self.store.deactivate(O, P, a[28:44]))
        b = self.store.activate(O, P, D(1))
        self.assertNotEqual(a, b)
        self.assertFalse(self.store.deactivate(O, P, a[28:44]))
        with self.assertRaisesRegex(ActivationError, 'device_limit'):
            self.store.activate(O, P, D(3))

    def test_parallel_device_limit(self):
        def attempt(i):
            try:
                return self.store.activate(O, P, D(i))
            except ActivationError as exc:
                return str(exc)
        with concurrent.futures.ThreadPoolExecutor(max_workers=12) as pool:
            results = list(pool.map(attempt, range(1, 33)))
        self.assertEqual(sum(isinstance(x, bytes) for x in results), 2)
        self.assertEqual(results.count('device_limit'), 30)

    def test_parallel_retries(self):
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
            results = list(pool.map(lambda _: self.store.activate(O, P, D(1)), range(20)))
        self.assertEqual(len(set(results)), 1)
        self.store.activate(O, P, D(2))

    def test_signer_failure_rolls_back(self):
        with patch.object(type(self.key), 'sign', side_effect=RuntimeError('signer failed')):
            with self.assertRaisesRegex(RuntimeError, 'signer failed'):
                self.store.activate(O, P, D(1))
        self.store.activate(O, P, D(2))
        self.store.activate(O, P, D(3))

    def test_invalid_identity(self):
        for value in (b'', b'\0'*32, 'x'*32, bytearray(D(1))):
            with self.assertRaises(ValueError):
                self.store.activate(O, P, value)


if __name__ == '__main__':
    unittest.main()
