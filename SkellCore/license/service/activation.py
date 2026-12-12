"""Reference activation domain service. Not a public HTTP/auth service."""
import hashlib
import secrets
import sqlite3
import struct
import time
import uuid
from issuer import VerifiedSigner
from contextlib import contextmanager
from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec, utils
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey


class ActivationError(Exception):
    pass


def checked_id(value, length):
    if type(value) is not bytes or len(value) != length or not any(value):
        raise ValueError("invalid identity")
    return value


def device_public_key(value):
    if type(value) is not bytes:
        raise ValueError("invalid device key")
    if len(value) == 32:
        return Ed25519PublicKey.from_public_bytes(checked_id(value, 32))
    if len(value) == 65 and value[0] == 4:
        return ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), value)
    raise ValueError("invalid device key")


def proof_message(owner, product, public_key, nonce):
    device_public_key(public_key)
    domain = b"SKELL-ACTIVATE-V1\x00" if len(public_key) == 32 else b"SKELL-ACTIVATE-P256-V1\x00"
    return domain + checked_id(owner, 16) + checked_id(product, 16) + public_key + checked_id(nonce, 32)


def device_id(public_key):
    device_public_key(public_key)
    domain = b"SKELL-DEVICE-ED25519-V1\x00" if len(public_key) == 32 else b"SKELL-DEVICE-P256-V1\x00"
    return hashlib.sha256(domain + public_key).digest()


def verify_proof(public_key, signature, message):
    key = device_public_key(public_key)
    if isinstance(key, Ed25519PublicKey):
        key.verify(signature, message)
    else:
        der = utils.encode_dss_signature(int.from_bytes(signature[:32], "big"), int.from_bytes(signature[32:], "big"))
        key.verify(der, message, ec.ECDSA(hashes.SHA256()))


class ActivationStore:
    """Trusted domain boundary: caller must authenticate owner on every call.

    Grant requires trusted commerce/admin authorization; deactivate requires
    recent step-up authentication. Never expose methods directly to clients.
    Software Ed25519 proof is not proof of hardware-backed key storage.
    """
    CHALLENGE_TTL = 300
    OFFLINE_CHALLENGE_TTL = 86400
    MAX_PENDING = 8
    TRANSFER_WINDOW = 30 * 86400
    MAX_TRANSFERS = 3

    def __init__(self, path, signer, key_id):
        if not isinstance(signer, (Ed25519PrivateKey, VerifiedSigner)):
            raise TypeError("Ed25519 signer required")
        if type(key_id) is not int or not 0 < key_id < 2**32:
            raise ValueError("invalid signing key ID")
        if isinstance(signer, Ed25519PrivateKey):
            key = signer
            signer = VerifiedSigner(key_id, key.public_key().public_bytes_raw(), lambda data: key.sign(data))
        if signer.key_id != key_id:
            raise ValueError("signer key ID mismatch")
        self.path, self.signer, self.key_id = path, signer, key_id
        with self._transaction() as db:
            db.execute("CREATE TABLE IF NOT EXISTS ownership (owner BLOB, product BLOB, PRIMARY KEY(owner, product))")
            db.execute("""CREATE TABLE IF NOT EXISTS activation (
                owner BLOB NOT NULL, product BLOB NOT NULL, slot INTEGER NOT NULL CHECK(slot IN (1,2)),
                device BLOB NOT NULL, activation BLOB NOT NULL UNIQUE, token BLOB NOT NULL,
                PRIMARY KEY(owner, product, slot), UNIQUE(owner, product, device),
                FOREIGN KEY(owner, product) REFERENCES ownership(owner, product))""")
            db.execute("""CREATE TABLE IF NOT EXISTS challenge (
                nonce BLOB PRIMARY KEY NOT NULL, owner BLOB NOT NULL, product BLOB NOT NULL,
                public_key BLOB NOT NULL, expires INTEGER NOT NULL,
                FOREIGN KEY(owner, product) REFERENCES ownership(owner, product))""")
            db.execute("CREATE INDEX IF NOT EXISTS challenge_owner ON challenge(owner, product, expires)")
            db.execute("CREATE INDEX IF NOT EXISTS challenge_expiry ON challenge(expires)")
            db.execute("""CREATE TABLE IF NOT EXISTS transfer_event (
                activation BLOB PRIMARY KEY NOT NULL, owner BLOB NOT NULL,
                product BLOB NOT NULL, occurred INTEGER NOT NULL)""")
            db.execute("CREATE INDEX IF NOT EXISTS transfer_owner ON transfer_event(owner, product, occurred)")

    @contextmanager
    def _transaction(self):
        db = sqlite3.connect(self.path, timeout=10, isolation_level=None)
        try:
            db.execute("PRAGMA foreign_keys=ON")
            db.execute("BEGIN IMMEDIATE")
            yield db
            db.commit()
        except BaseException:
            db.rollback()
            raise
        finally:
            db.close()

    def grant(self, owner, product):
        checked_id(owner, 16); checked_id(product, 16)
        with self._transaction() as db:
            db.execute("INSERT OR IGNORE INTO ownership VALUES (?,?)", (owner, product))

    @staticmethod
    def _require_ownership(db, owner, product):
        if not db.execute("SELECT 1 FROM ownership WHERE owner=? AND product=?", (owner, product)).fetchone():
            raise ActivationError("not_owned")

    def begin(self, owner, product, public_key, *, offline=False):
        if type(offline) is not bool:
            raise ValueError("invalid offline mode")
        ttl = self.OFFLINE_CHALLENGE_TTL if offline else self.CHALLENGE_TTL
        checked_id(owner, 16); checked_id(product, 16); device_public_key(public_key)
        with self._transaction() as db:
            self._require_ownership(db, owner, product)
            now = int(time.time())
            db.execute("DELETE FROM challenge WHERE expires<=?", (now,))
            count = db.execute("SELECT count(*) FROM challenge WHERE owner=? AND product=?", (owner, product)).fetchone()[0]
            if count >= self.MAX_PENDING:
                raise ActivationError("challenge_limit")
            nonce = secrets.token_bytes(32)
            db.execute("INSERT INTO challenge VALUES (?,?,?,?,?)", (nonce, owner, product, public_key, now+ttl))
            return nonce

    def activate(self, owner, product, public_key, nonce, signature):
        message = proof_message(owner, product, public_key, nonce)
        if type(signature) is not bytes or len(signature) != 64:
            raise ValueError("invalid proof length")
        try:
            verify_proof(public_key, signature, message)
        except (ValueError, InvalidSignature) as exc:
            raise ActivationError("invalid_proof") from exc
        with self._transaction() as db:
            self._require_ownership(db, owner, product)
            now = int(time.time())
            consumed = db.execute("DELETE FROM challenge WHERE nonce=? AND owner=? AND product=? AND public_key=? AND expires>?", (nonce, owner, product, public_key, now)).rowcount
            if consumed != 1:
                raise ActivationError("invalid_challenge")
            token = self._issue(db, owner, product, device_id(public_key))
        # A valid proof is consumed even if no slot is available. A signer or
        # database failure rolls back both issuance and challenge consumption.
        if token is None:
            raise ActivationError("device_limit")
        return token

    def _issue(self, db, owner, product, device):
        rows = db.execute("SELECT slot, device, token FROM activation WHERE owner=? AND product=?", (owner, product)).fetchall()
        for _, current_device, token in rows:
            if current_device == device:
                return token
        free = {1, 2} - {row[0] for row in rows}
        if not free:
            return None
        activation = uuid.uuid4().bytes
        payload = b"SKELLIC1" + struct.pack(">I", self.key_id) + product + activation + device
        token = payload + self.signer.sign(payload)
        db.execute("INSERT INTO activation VALUES (?,?,?,?,?,?)", (owner, product, min(free), device, activation, token))
        return token

    def deactivate(self, owner, product, activation):
        checked_id(owner, 16); checked_id(product, 16); checked_id(activation, 16)
        with self._transaction() as db:
            if not db.execute("SELECT 1 FROM activation WHERE owner=? AND product=? AND activation=?", (owner, product, activation)).fetchone():
                return False
            now = int(time.time())
            count = db.execute("SELECT count(*) FROM transfer_event WHERE owner=? AND product=? AND occurred>?", (owner, product, now-self.TRANSFER_WINDOW)).fetchone()[0]
            if count >= self.MAX_TRANSFERS:
                raise ActivationError("recovery_required")
            db.execute("DELETE FROM activation WHERE owner=? AND product=? AND activation=?", (owner, product, activation))
            db.execute("INSERT INTO transfer_event VALUES (?,?,?,?)", (activation, owner, product, now))
            # Invalidate outstanding proofs before allowing a replacement.
            db.execute("DELETE FROM challenge WHERE owner=? AND product=?", (owner, product))
            return True
