# Activation domain prototype (not deployable)

Local, transactional reference issuer for SKELLIC1. It has no HTTP endpoint,
account authentication, device possession proof, payment verification, recovery
rate limits, production signing key storage, revocation or audit service.
Only use ephemeral keys here. Do not expose these functions directly to clients.
Production must authenticate ownership independently, verify a fresh
single-use device-key challenge, and isolate signing in a restricted service.

Two active database slots per owner and purchased edition. Retry returns the
same signed token for the same device; deactivation is scoped to owner,
product and immutable activation ID. A permanently offline old token remains
cryptographically valid after a slot is freed. This is a policy tradeoff,
not a guarantee of at most two physically usable offline copies. Recovery
must be rate-limited and audited without forcing online checks on old projects.
A new production signing key must not make old stored tokens unverifiable.

Run from this directory: python -m unittest -v
Local reference run: Python cryptography 46.0.4, SQLite, six tests passed,
including 32 simultaneous distinct requests (2 issued, 30 denied), 20 retries
for one device (same token), all 140 one-bit byte mutations rejected, transfer
isolation, signer failure rollback and invalid input. No real customer records.

## SkellCipher research boundary

SkellCipher may become an ecosystem-wide crypto provider, but a proprietary
algorithm is experimental and must never replace the established production
signature trust root by default. Keep SKELLIC1 readable; any future scheme
needs an explicit version, trusted key policy, downgrade resistance, independent
cryptanalysis, published test vectors, differential and fuzz testing, timing
review and backward-compatibility tests. Separate research keys from release
keys. Obfuscation is not a cryptographic guarantee. No experimental decryption
or licensing checks in audio callbacks. Evaluate standardized post-quantum
signatures (NIST FIPS 204) independently before adopting a new wire format.
See OWASP Cryptographic Storage Cheat Sheet and NIST digital signature standards.
