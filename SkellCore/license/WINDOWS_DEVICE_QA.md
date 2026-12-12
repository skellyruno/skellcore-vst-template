# Windows device signer — staged, not verified on Windows

CNG adapter uses P-256 in the Microsoft Platform Crypto Provider (TPM) or the
Microsoft Software Key Storage Provider, explicitly selected by the activation
controller. The adapter does not silently switch providers, overwrite keys,
export private keys, or generate keys during open. It checks provider type,
export policy, signing usage and public point. Provision is a separate action.
Keys are current-user scoped; a different Windows account on the same PC may
not access them. Machine-wide ACLs and multi-user licensing need separate
review. The software path is weaker and does not establish physical binding.
Provider selection must be stored in trusted local metadata, not the license.
TPM capability and server-side attestation are not proven by the public key.
Policy readback or unsupported TPM provisioning can fail closed; do not delete
or replace existing customer credentials on error. No UI prompts in the DAW.

References:
https://learn.microsoft.com/en-us/windows/win32/seccng/key-storage-property-identifiers
https://learn.microsoft.com/en-us/windows/win32/api/ncrypt/nf-ncrypt-ncryptsignhash
https://learn.microsoft.com/en-us/windows/win32/api/ncrypt/nf-ncrypt-ncryptcreatepersistedkey

The portable activation proof builder uses exactly the existing server's
domain-separated Ed25519 or P-256 request format. It independently verifies
the signature before returning, and zeroes output on error. Neither algorithm
nor entitlement format has changed. Use only on a worker/control thread.

Local evidence: strict GCC C++17 with ASan/UBSan, exact baseline License.h,
License.cpp, DeviceLicense.h and DeviceLicense.cpp blobs; native proof test
passed both algorithms (114 + 152 one-bit message mutations), wrong nonce
replay, invalid identities and unavailable signer. Python cryptography 46.0.4
independently verified both native-generated signatures over server-format
messages. This was not a live backend test. Windows source has not compiled
or run in this environment: no Windows SDK or TPM. No claims of actual
hardware-backed non-exportability or DAW integration.

Windows qualification: configure SkellCore with SKELLCORE_BUILD_LICENSE_TESTS=ON,
using approved OpenSSL 3.x. Windows software-provider CTest must pass.
Run SkellCoreWindowsDeviceTests --tpm on physical TPM-capable Windows
hardware; unsupported hardware is a failed/unverified TPM gate, not a pass.
Tests use unique disposable names, reopen the same key, exercise signatures,
reject overwriting, query private export denial and remove only test keys.
Additional required gates: actual private export attempts, provider-specific
TPM policies/attestation, reboot persistence, multi-process and concurrent
creation, machine-user scope decision, secure token storage, error recovery,
Windows and FL Studio validation. Never ship an internal activation bypass.
