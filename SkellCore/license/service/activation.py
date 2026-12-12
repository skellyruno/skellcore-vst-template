"""Reference activation domain service; no HTTP/auth or production keys."""
import sqlite3
import struct
import uuid
from contextlib import contextmanager
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey


class ActivationError(Exception):
    pass


def checked_id(value, length):
    if type(value) is not bytes or len(value) != length or not any(value):
        raise ValueError("invalid identity")
    return value


class ActivationStore:
    """Caller MUST authenticate owner and verify device-key possession first.

    Only trusted commerce/admin code may grant ownership. File-backed database
    is private to the service. No public endpoints are implemented here.
    """
    def __init__(self, path, signer, key_id):
        if not isinstance(signer, Ed25519PrivateKey):
            raise TypeError("Ed25519 signer required")
        if type(key_id) is not int or not 0 < key_id < 2**32:
            raise ValueError("invalid signing key ID")
        self.path, self.signer, self.key_id = path, signer, key_id
        with self._transaction() as db:
            db.execute("CREATE TABLE IF NOT EXISTS ownership (owner BLOB, product BLOB, PRIMARY KEY(owner, product))")
            db.execute("""CREATE TABLE IF NOT EXISTS activation (
                owner BLOB NOT NULL, product BLOB NOT NULL, slot INTEGER NOT NULL CHECK(slot IN (1,2)),
                device BLOB NOT NULL, activation BLOB NOT NULL UNIQUE, token BLOB NOT NULL,
                PRIMARY KEY(owner, product, slot), UNIQUE(owner, product, device),
                FOREIGN KEY(owner, product) REFERENCES ownership(owner, product))""")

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

    def activate(self, owner, product, device):
        checked_id(owner, 16); checked_id(product, 16); checked_id(device, 32)
        with self._transaction() as db:
            if not db.execute("SELECT 1 FROM ownership WHERE owner=? AND product=?", (owner, product)).fetchone():
                raise ActivationError("not_owned")
            rows = db.execute("SELECT slot, device, token FROM activation WHERE owner=? AND product=?", (owner, product)).fetchall()
            for _, current_device, token in rows:
                if current_device == device:
                    return token
            free = {1, 2} - {row[0] for row in rows}
            if not free:
                raise ActivationError("device_limit")
            activation = uuid.uuid4().bytes
            payload = b"SKELLIC1" + struct.pack(">I", self.key_id) + product + activation + device
            token = payload + self.signer.sign(payload)
            db.execute("INSERT INTO activation VALUES (?,?,?,?,?,?)", (owner, product, min(free), device, activation, token))
            return token

    def deactivate(self, owner, product, activation):
        checked_id(owner, 16); checked_id(product, 16); checked_id(activation, 16)
        with self._transaction() as db:
            return db.execute("DELETE FROM activation WHERE owner=? AND product=? AND activation=?", (owner, product, activation)).rowcount == 1
