import concurrent.futures
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.exceptions import InvalidSignature
from activation import ActivationStore, ActivationError, device_id, proof_message

O, P = b'o'*16, b'p'*16


class ActivationTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.path = Path(self.tmp.name) / 'license.db'
        self.key = Ed25519PrivateKey.generate()
        self.store = ActivationStore(self.path, self.key, 7)
        self.store.grant(O, P)
        self.device = Ed25519PrivateKey.generate()

    def request(self, key=None, owner=O, product=P):
        key = key or self.device
        pub = key.public_key().public_bytes_raw()
        nonce = self.store.begin(owner, product, pub)
        return owner, product, pub, nonce, key.sign(proof_message(owner, product, pub, nonce))

    def issue(self, key=None):
        return self.store.activate(*self.request(key))

    def test_signature_and_retry(self):
        t = self.issue()
        self.assertEqual(len(t), 140)
        self.assertEqual(t[:12], b'SKELLIC1\x00\x00\x00\x07')
        self.assertEqual(t[12:28], P)
        self.assertEqual(t[44:76], device_id(self.device.public_key().public_bytes_raw()))
        self.key.public_key().verify(t[76:], t[:76])
        for i in range(len(t)):
            bad = bytearray(t); bad[i] ^= 1
            with self.assertRaises(InvalidSignature):
                self.key.public_key().verify(bytes(bad[76:]), bytes(bad[:76]))
        self.store = ActivationStore(self.path, self.key, 7)
        self.assertEqual(self.issue(), t)

    def test_transfer_and_isolation(self):
        a = self.issue()
        self.issue(Ed25519PrivateKey.generate())
        denied = self.request(Ed25519PrivateKey.generate())
        with self.assertRaisesRegex(ActivationError, 'device_limit'):
            self.store.activate(*denied)
        with self.assertRaisesRegex(ActivationError, 'invalid_challenge'):
            self.store.activate(*denied)
        with self.assertRaisesRegex(ActivationError, 'not_owned'):
            self.request(owner=b'x'*16)
        self.assertFalse(self.store.deactivate(b'x'*16, P, a[28:44]))
        pending = self.request()
        self.assertTrue(self.store.deactivate(O, P, a[28:44]))
        with self.assertRaisesRegex(ActivationError, 'invalid_challenge'):
            self.store.activate(*pending)
        b = self.issue()
        self.assertNotEqual(a, b)
        self.assertFalse(self.store.deactivate(O, P, a[28:44]))

    def test_parallel_device_limit(self):
        requests = [self.request(Ed25519PrivateKey.generate()) for _ in range(8)]
        def attempt(req):
            try:
                return self.store.activate(*req)
            except ActivationError as exc:
                return str(exc)
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
            results = list(pool.map(attempt, requests))
        self.assertEqual(sum(isinstance(x, bytes) for x in results), 2)
        self.assertEqual(results.count('device_limit'), 6)

    def test_parallel_replay(self):
        req = self.request()
        def attempt(_):
            try:
                return self.store.activate(*req)
            except ActivationError as exc:
                return str(exc)
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
            results = list(pool.map(attempt, range(20)))
        self.assertEqual(sum(isinstance(x, bytes) for x in results), 1)
        self.assertEqual(results.count('invalid_challenge'), 19)
        self.assertIn(self.issue(), results)

    def test_signer_failure_rolls_back(self):
        req = self.request()
        with patch.object(type(self.key), 'sign', side_effect=RuntimeError('signer failed')):
            with self.assertRaisesRegex(RuntimeError, 'signer failed'):
                self.store.activate(*req)
        self.assertEqual(len(self.store.activate(*req)), 140)
        self.issue(Ed25519PrivateKey.generate())

    def test_invalid_identity_and_proof(self):
        for value in (b'', b'\0'*32, 'x'*32, bytearray(32)):
            with self.assertRaises(ValueError):
                self.store.begin(O, P, value)
        req = self.request()
        with self.assertRaisesRegex(ActivationError, 'invalid_proof'):
            self.store.activate(*req[:-1], b'x'*64)
        with self.assertRaisesRegex(ActivationError, 'invalid_proof'):
            self.store.activate(b'x'*16, *req[1:])
        with self.assertRaisesRegex(ActivationError, 'invalid_proof'):
            self.store.activate(req[0], b'x'*16, *req[2:])
        with self.assertRaisesRegex(ActivationError, 'invalid_proof'):
            self.store.activate(req[0], req[1], Ed25519PrivateKey.generate().public_key().public_bytes_raw(), *req[3:])
        self.store.activate(*req)

    def test_expiry_and_pending_limit(self):
        with patch('activation.time.time', return_value=1000):
            requests = [self.request() for _ in range(8)]
            with self.assertRaisesRegex(ActivationError, 'challenge_limit'):
                self.request()
        with patch('activation.time.time', return_value=1300):
            with self.assertRaisesRegex(ActivationError, 'invalid_challenge'):
                self.store.activate(*requests[0])
            self.issue()

    def test_transfer_limit_and_window(self):
        with patch('activation.time.time', return_value=1000):
            for _ in range(3):
                t = self.issue()
                self.assertTrue(self.store.deactivate(O, P, t[28:44]))
            t = self.issue()
            with self.assertRaisesRegex(ActivationError, 'recovery_required'):
                self.store.deactivate(O, P, t[28:44])
            self.assertEqual(self.issue(), t)
        with patch('activation.time.time', return_value=1000+30*86400):
            self.assertTrue(self.store.deactivate(O, P, t[28:44]))


if __name__ == '__main__':
    unittest.main()
