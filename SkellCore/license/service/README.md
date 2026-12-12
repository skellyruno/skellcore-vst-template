# Activation domain prototype (not deployable)

Transactional SQLite reference service; SKELLIC1 wire format remains unchanged.
No HTTP/authentication, verified payments, production keys, isolated signer,
hardware attestation or public endpoints. Only ephemeral keys in tests. Caller
must authenticate owner, authorize grants, and require recent step-up auth
before deactivation. None of those upstream trust boundaries is implemented.

## Proof and issuance

1. begin(owner, product, device_public_key) checks ownership, creates a random
   32-byte nonce valid for 300 seconds, and stores exact owner/product/key binding.
   At most eight outstanding challenges per owner/product.
2. Device signs domain-separated proof_message (fixed-width fields) with its
   Ed25519 or P-256 private key. P-256 uses uncompressed SEC1 public keys and
   64-byte IEEE P1363 signatures, SHA-256 ECDSA. Device ID is SHA256 of the
   algorithm-specific domain-tagged public key. Existing Ed25519 IDs unchanged.
3. activate verifies the signature, then consumes the matching nonce and issues
   the license in one write transaction. Concurrent replay cannot succeed.
   Valid proofs consume their challenge even when both slots are occupied.
   Signer/DB failure rolls back nonce consumption. Fresh proof for an already
   activated device returns the same stored token, including after restart.
4. deactivate scopes removal to the immutable activation ID, records the
   transfer, and invalidates pending challenges for that owner/product.

Proof of possession of a software key does NOT establish that the key is
non-exportable or even that it resides on a specific physical machine.
Native verifyBound now checks fresh local key possession with either algorithm.
A real trusted OS signer adapter, nonexportable storage, attestation policy,
and recovery are still required before release.
Do not assume test software keys provide copy protection.

## Recovery

Provisional abuse control: three successful self-service removals per rolling
30 days per owner/product. A subsequent request returns recovery_required and
does not remove an activation. Human recovery and step-up authentication
are still missing. This limit is a candidate policy, not finalized customer
terms. No fees. Permanently offline old tokens cannot be remotely revoked.
No audio-time or periodic licensing checks. Challenge expiration applies to
activation requests only, never to the perpetual license.
No global/account/IP abuse limits or background expired-challenge cleanup yet.
Server time must be monitored. Database audit records are not tamper-evident.
No production accounts or secrets.

## Tests

Run from this directory: python -m unittest -v
Python cryptography 46.0.4, SQLite 3.46.1: eight local tests passed. Eight
simultaneous unique proofs: two issued, six denied. Twenty simultaneous copies
of one proof: one issued, nineteen denied. Tests also cover all 140 single-bit
byte mutations, wrong account/product/key proofs, challenge expiry and cap,
transfer invalidation/limits, restart and rollback on signer failure.
Additional P-256 tests bring the service total to ten passing tests. Native
strict C++17 ASan/UBSan tests pass both algorithms including 280 token-byte
mutations, replay, unavailable signer, wrong key and malformed public key.
Run cross_device.py with the native SkellCoreDeviceLicenseTests executable
path to test actual Python-issued tokens and proofs against the C++ verifier.
Both algorithms passed this interoperability test. No production deployment
or real Windows device verification.

## SkellCipher research boundary

Preserve the production signature trust root and SKELLIC1 compatibility.
Experimental algorithms require independent cryptanalysis, versioning,
downgrade resistance, published test vectors, differential and fuzz testing,
timing review and backward compatibility. Separate research and release keys.
Obfuscation is not cryptography. No experimental crypto in audio callbacks.
Evaluate standard post-quantum signatures (NIST FIPS 204) independently.

## Offline exchange and signer boundary

See ../RELEASE_QUALIFICATION.md. The default online challenge remains 300
seconds; explicit offline challenge lifetime is 24 hours. VerifiedSigner
verifies issuer output against independently configured public key before
commit. External transport, HSM and authorization are not implemented.
