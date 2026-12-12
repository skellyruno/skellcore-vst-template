"""Run native interoperability test with ephemeral Python issuer/device keys."""
import subprocess
import sys
import tempfile
from pathlib import Path
from cryptography.hazmat.primitives.asymmetric import ec, ed25519
from activation import ActivationStore, proof_message
from test_device_protocol import public, sign


def main(executable):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        vendor = ed25519.Ed25519PrivateKey.generate()
        owner, product = b'o'*16, b'p'*16
        store = ActivationStore(root/'db', vendor, 7)
        store.grant(owner, product)
        for key in (ed25519.Ed25519PrivateKey.generate(), ec.generate_private_key(ec.SECP256R1())):
            pub = public(key)
            nonce = store.begin(owner, product, pub)
            signature = sign(key, proof_message(owner, product, pub, nonce))
            token = store.activate(owner, product, pub, nonce, signature)
            fixture = root/'fixture.bin'
            fixture.write_bytes(vendor.public_key().public_bytes_raw() + product + token + bytes([len(pub)]) + pub + owner + nonce + signature)
            subprocess.run([executable, str(fixture)], check=True, timeout=20)


if __name__ == '__main__':
    main(str(Path(sys.argv[1]).resolve()))
