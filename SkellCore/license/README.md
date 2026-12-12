# Skell License V1 — staged foundation

This is an offline verification candidate, not a production activation system.
No existing plugin, DSP, state, parameter ID, or free release is changed.

## Product and build policy
- Free/Lite: no account, activation, verifier dependency or network requirement.
- Internal developer VST3: explicitly separate non-distributable QA build, no activation.
  Mark artifact names and UI as INTERNAL; separate packaging targets; require a
  release gate proving public paid artifacts cannot use the internal configuration.
  No master password, hidden unlock switch, or universal key in public binaries.
- Paid public: perpetual entitlement for purchased product/edition, two personal
  computers, unlimited instances. Anyone may use an activated machine, but a
  copied token must not activate another machine. Founder account receives
  complimentary entitlements using the real production activation path.
- Self-service transfers and recovery; offline activation request/response
  through another computer; no recurring phone-home. Permanent offline tokens
  cannot be immediately revoked: removing a device on the server prevents new
  issuance but cannot erase an already-issued offline token on a lost machine.
  Rate-limit recovery abuse without disrupting legitimate projects.

## Wire format (binary, exactly 140 bytes)
Offsets are zero-based. Bytes 0..7 ASCII SKELLIC1 (version/domain).
8..11 big-endian nonzero signing-key ID. 12..27 immutable product/edition UUID.
28..43 nonzero activation UUID. 44..75 device identity digest (32 bytes).
76..139 Ed25519 signature over the exact first 76 bytes.
No JSON ambiguity, unsigned permissions, expiration or user PII in the file.
Trust anchors must be shipped by the vendor, with key rotation via application
updates; never trust a key supplied alongside the file. Signer private keys
must be isolated server-side and never present in clients or source control.

## Remaining security and UX work
Device identity is a trusted input boundary. DeviceLicense.h adds verifyBound
with fresh local possession proof and domain-separated Ed25519/P-256 identity.
Use a trusted OS DeviceSigner implementation. Windows CNG provider candidate
and portable activation-proof builder are staged; Windows compilation, actual
hardware protection and multi-user behavior remain unverified. See
WINDOWS_DEVICE_QA.md. The older digest-only verify API is a low-level primitive.
Use platform-backed device keys where possible, prove local possession of the
non-exportable key and bind the token to its public identity; investigate OS
fallback and hardware replacement. Never trust an identity copied from the
token, a DAW project, or arbitrary text. A modified client or compromised OS
can defeat client-side enforcement; no absolute piracy guarantee.
The reference service now implements ownership, atomic two-slot issuance,
retry, scoped one-time proof and provisional transfer limits. Account identity,
verified checkout, secure storage, offline transfer/recovery UI, production
rate limits, signing key management and tamper-evident audits remain pending.
No production trust keys or accounts are provisioned.

Verification is exclusively control/worker-thread work. Integrate a cached
session decision before audio starts, preserve granted access for the lifetime
of an open DAW instance, never do verification, I/O, locks, network, or crypto
in processBlock. Missing entitlement UX and non-destructive dry bypass for
unactivated paid instances require host-specific design and regression tests.
Never store device credentials or activation tokens in DAW project state.
Existing released free projects must not become paid or lose their effect IDs.

## Build / tests
From repository root:
    cmake -S SkellCore -B build/license -DSKELLCORE_BUILD_LICENSE_TESTS=ON
    cmake --build build/license --config Release
    ctest --test-dir build/license -C Release --output-on-failure
Requires an already available OpenSSL 3.x Crypto development package. No JUCE.
Unit tests use ephemeral keys only; Windows/macOS packaging, OS key storage,
DAW lifecycle tests and independent security review remain release gates.

## Bring a Friend (separate commerce service)
Proposed 15% first paid purchase discount and 15% store credit on eligible net
purchase amount, after refunds/chargeback window. Prevent self-referrals,
duplicate credits, replay and abuse with authenticated accounts and verified
payment events. Affiliate commissions remain separate. No referral code or
network integration in the audio plugin. Rates remain launch-policy decisions.
