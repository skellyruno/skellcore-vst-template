# Skell License release qualification — open gates

This is a draft; do not ship paid artifacts until the production gates pass.
No existing free/plugin targets or release workflows have changed.

| Workstream | Current status / gate |
| --- | --- |
| Windows native compilation | Dedicated PR-only native test workflow staged; verify actual run before claiming pass. Runner does not establish physical TPM protection. |
| Physical TPM | Existing --tpm test on physical Windows, verify non-exportability, persistence, cross-user behavior and attestation. |
| Secure storage | Current-user DPAPI + HKCU per-product value candidate, verifyBound before save and after load. Windows unit test pending; registry save/load, cross-account and reboot require end-to-end tests. |
| Isolated signer | VerifiedSigner adapter accepts an external callback and pinned public key, rejects invalid output. No signer service/HSM, authenticated transport, key provisioning or key rotation yet. |
| Passkeys | Use audited WebAuthn relying-party library, verify origin, RP ID, UV, challenge and credential ownership; no custom browser crypto. No library/auth server provisioned. |
| Automated release gate | Native CI added; actual public artifact gate must independently build/test paid/free/internal targets, check paid gating/no bypass and verify signed provenance before publishing. Native CI is not that gate. |
| Recovery | Existing transfer cap, step-up auth and human recovery pending. Never invalidate permanently offline projects remotely. |
| Founder | Owner verified separately via secure account bootstrap, issue ordinary paid entitlements through audited admin grant; no universal unlock. |
| SkellCipher | Research keys and experiments separate from release trust; preserve SKELLIC1. |
| Offline activation | Strict file protocol and reference round-trip tests; no user-facing native or Hub file import/export UI yet. |
| Bring a Friend | Provisional 15% first purchase discount and 15% eligible net store credit; payment verification, refund holds, duplicate prevention and accounting required. |
| Skelly Hub | Customer app authentication, ownership/activation management, recovery and download APIs pending; do not conflate with developer project dashboard. |

Offline exchange SKOFF1: owner, product, nonce and public key, bounded binary
challenge of 105/138 bytes, signed proof of 169/202 bytes. Server authenticates
owner at begin and finish; explicit offline requests get 24 hours (ordinary
requests remain five minutes). The license remains perpetual. No passwords,
private keys or session tokens travel in the file. Client must verify intended
owner/product and display context before signing. Transport and UI pending.

Actual local verification: baseline ten Python tests pass; new combined suite
14/14 passes (Python cryptography 46.0.4, SQLite 3.46.1). Two offline algorithms,
169 single-bit proof-file mutations, 169 truncated files, owner/replay/expiry,
invalid signer response, wrong signer key rollback and successful retry.
Exact baseline portable C++ activation proof test rerun with strict GCC
C++17 ASan/UBSan: 114+152 message mutations rejected. Windows code is NOT
compiled by a Linux guard-only compile and its real tests remain pending.

References:
- https://www.w3.org/TR/webauthn-3/
- https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata
- https://docs.github.com/en/actions/reference/security/secure-use
