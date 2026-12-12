import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives.asymmetric import ed25519, ec
from activation import ActivationStore, ActivationError, proof_message
from issuer import VerifiedSigner
from offline import begin_offline, finish_offline, proof_file, parse_challenge
from test_device_protocol import public, sign

O, P = b'o'*16, b'p'*16


class SecurityTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.key = ed25519.Ed25519PrivateKey.generate()
        self.path = Path(self.tmp.name)/'db'
        self.store = ActivationStore(self.path, self.key, 7)
        self.store.grant(O, P)

    def make(self, key):
        challenge = begin_offline(self.store, O, P, public(key))
        args = parse_challenge(challenge)
        return challenge, proof_file(challenge, sign(key, proof_message(*args)))

    def test_offline_both_algorithms(self):
        with patch('activation.time.time', return_value=1000):
            files = [self.make(key) for key in (ed25519.Ed25519PrivateKey.generate(), ec.generate_private_key(ec.SECP256R1()))]
        with patch('activation.time.time', return_value=1000+86399):
            for challenge, proof in files:
                token = finish_offline(self.store, O, proof)
                self.key.public_key().verify(token[76:], token[:76])
                with self.assertRaisesRegex(ActivationError, 'invalid_challenge'):
                    finish_offline(self.store, O, proof)
                with self.assertRaisesRegex(ActivationError, 'wrong_owner'):
                    finish_offline(self.store, b'x'*16, proof)

    def test_offline_expiry_and_mutations(self):
        with patch('activation.time.time', return_value=1000):
            challenge, proof = self.make(ed25519.Ed25519PrivateKey.generate())
            for i in range(len(proof)):
                bad = bytearray(proof); bad[i] ^= 1
                with self.assertRaises((ValueError, ActivationError, InvalidSignature)):
                    finish_offline(self.store, O, bytes(bad))
            for i in range(len(proof)):
                with self.assertRaises((ValueError, ActivationError, InvalidSignature)):
                    finish_offline(self.store, O, proof[:i])
        with patch('activation.time.time', return_value=1000+86400):
            with self.assertRaisesRegex(ActivationError, 'invalid_challenge'):
                finish_offline(self.store, O, proof)

    def test_remote_signer_wrong_key_rollback(self):
        wrong = ed25519.Ed25519PrivateKey.generate()
        adapter = VerifiedSigner(7, public(self.key), wrong.sign)
        self.store = ActivationStore(self.path, adapter, 7)
        _, proof = self.make(ed25519.Ed25519PrivateKey.generate())
        with self.assertRaises(InvalidSignature):
            finish_offline(self.store, O, proof)
        self.store = ActivationStore(self.path, VerifiedSigner(7, public(self.key), self.key.sign), 7)
        self.assertEqual(len(finish_offline(self.store, O, proof)), 140)

    def test_signer_rejects_bad_payload_and_response(self):
        calls = []
        def callback(data):
            calls.append(data)
            return b'x'*63
        adapter = VerifiedSigner(7, public(self.key), callback)
        for bad in (b'', b'x'*76, b'SKELLIC1'+bytes(68)):
            with self.assertRaises(ValueError):
                adapter.sign(bad)
        self.assertEqual(calls, [])
        payload = b'SKELLIC1'+bytes([0,0,0,7])+P+O+bytes([1])*32
        with self.assertRaisesRegex(ValueError, 'invalid signer response'):
            adapter.sign(payload)
        with self.assertRaises(ValueError):
            ActivationStore(self.path, adapter, 8)


if __name__ == '__main__':
    unittest.main()
