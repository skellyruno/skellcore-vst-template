"""Signing boundary for the reference service. No transport or key vault here."""
import struct
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey


class VerifiedSigner:
    """A trusted external signer callback and independently pinned public key.

    The callback must enforce its own authenticated issuance policy. This
    class verifies its response, but is not an HSM or an authorization service.
    """
    def __init__(self, key_id, public_key, sign_callback):
        if type(key_id) is not int or not 0 < key_id < 2**32:
            raise ValueError('invalid key ID')
        if type(public_key) is not bytes or len(public_key) != 32 or not any(public_key):
            raise ValueError('invalid public key')
        if not callable(sign_callback):
            raise TypeError('sign callback required')
        self.key_id = key_id
        self._public = Ed25519PublicKey.from_public_bytes(public_key)
        self._sign = sign_callback

    def sign(self, payload):
        if (type(payload) is not bytes or len(payload) != 76 or
                payload[:8] != b'SKELLIC1' or struct.unpack('>I', payload[8:12])[0] != self.key_id or
                not any(payload[12:28]) or not any(payload[28:44]) or not any(payload[44:76])):
            raise ValueError('invalid issuance payload')
        signature = self._sign(payload)
        if type(signature) is not bytes or len(signature) != 64:
            raise ValueError('invalid signer response')
        self._public.verify(signature, payload)
        return signature
