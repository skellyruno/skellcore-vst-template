"""Bounded offline exchange files. These contain public data, not account tokens."""
from activation import checked_id, device_public_key, proof_message, verify_proof, ActivationError
from cryptography.exceptions import InvalidSignature

MAGIC = b'SKOFF1\x00\x00'


def challenge_file(owner, product, public_key, nonce):
    proof_message(owner, product, public_key, nonce)
    return MAGIC + bytes([len(public_key)]) + owner + product + nonce + public_key


def parse_challenge(data):
    if type(data) is not bytes or len(data) not in (105, 138) or data[:8] != MAGIC:
        raise ValueError('invalid challenge file')
    length = data[8]
    if length not in (32, 65) or len(data) != 73 + length:
        raise ValueError('invalid key length')
    owner, product, nonce, public_key = data[9:25], data[25:41], data[41:73], data[73:]
    proof_message(owner, product, public_key, nonce)
    return owner, product, public_key, nonce


def proof_file(challenge, signature):
    owner, product, key, nonce = parse_challenge(challenge)
    if type(signature) is not bytes or len(signature) != 64:
        raise ValueError('invalid signature length')
    verify_proof(key, signature, proof_message(owner, product, key, nonce))
    return challenge + signature


def begin_offline(store, authenticated_owner, product, public_key):
    nonce = store.begin(authenticated_owner, product, public_key, offline=True)
    return challenge_file(authenticated_owner, product, public_key, nonce)


def finish_offline(store, authenticated_owner, data):
    checked_id(authenticated_owner, 16)
    if type(data) is not bytes or len(data) not in (169, 202):
        raise ValueError('invalid proof file')
    owner, product, key, nonce = parse_challenge(data[:-64])
    if authenticated_owner != owner:
        raise ActivationError('wrong_owner')
    return store.activate(owner, product, key, nonce, data[-64:])
