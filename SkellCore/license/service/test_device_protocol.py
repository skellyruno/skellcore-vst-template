import tempfile
import unittest
from pathlib import Path
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, utils, ed25519
from activation import ActivationStore, ActivationError, proof_message, device_id


def sign(key, message):
    if isinstance(key, ec.EllipticCurvePrivateKey):
        r, s = utils.decode_dss_signature(key.sign(message, ec.ECDSA(hashes.SHA256())))
        return r.to_bytes(32, 'big') + s.to_bytes(32, 'big')
    return key.sign(message)


def public(key):
    if isinstance(key, ec.EllipticCurvePrivateKey):
        return key.public_key().public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)
    return key.public_key().public_bytes_raw()


class DeviceProtocolTests(unittest.TestCase):
    def test_mixed_algorithms(self):
        with tempfile.TemporaryDirectory() as tmp:
            issuer = ed25519.Ed25519PrivateKey.generate()
            store = ActivationStore(Path(tmp)/'db', issuer, 7)
            owner, product = b'o'*16, b'p'*16
            store.grant(owner, product)
            def activate(key):
                pub = public(key)
                nonce = store.begin(owner, product, pub)
                args = owner, product, pub, nonce, sign(key, proof_message(owner, product, pub, nonce))
                token = store.activate(*args)
                issuer.public_key().verify(token[76:], token[:76])
                self.assertEqual(token[44:76], device_id(pub))
                with self.assertRaisesRegex(ActivationError, 'invalid_challenge'):
                    store.activate(*args)
                return token
            p256 = ec.generate_private_key(ec.SECP256R1())
            token = activate(p256)
            self.assertEqual(activate(p256), token)
            activate(ed25519.Ed25519PrivateKey.generate())
            with self.assertRaisesRegex(ActivationError, 'device_limit'):
                activate(ec.generate_private_key(ec.SECP256R1()))
            for bad in (b'\x04'+bytes(64), b'\x02'+bytes(64), bytes(33), bytes(66)):
                with self.assertRaises(ValueError):
                    store.begin(owner, product, bad)

    def test_wrong_p256_signature(self):
        with tempfile.TemporaryDirectory() as tmp:
            store = ActivationStore(Path(tmp)/'db', ed25519.Ed25519PrivateKey.generate(), 7)
            owner, product = b'o'*16, b'p'*16
            store.grant(owner, product)
            key = ec.generate_private_key(ec.SECP256R1())
            pub = public(key)
            nonce = store.begin(owner, product, pub)
            msg = proof_message(owner, product, pub, nonce)
            for bad in (bytes(64), sign(ec.generate_private_key(ec.SECP256R1()), msg), sign(key, msg+b'!')):
                with self.assertRaisesRegex(ActivationError, 'invalid_proof'):
                    store.activate(owner, product, pub, nonce, bad)
            self.assertEqual(len(store.activate(owner, product, pub, nonce, sign(key, msg))), 140)


if __name__ == '__main__':
    unittest.main()
