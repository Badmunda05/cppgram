# Phase 7 CDN provenance

Public protocol reference accessed 2026-12-18:
https://core.telegram.org/cdn
Additional method references:
https://core.telegram.org/method/upload.getCdnFile
https://core.telegram.org/method/upload.getCdnFileHashes
https://core.telegram.org/method/upload.reuploadCdnFile

Implementation uses only the existing public Layer 225 generated declarations:
upload.fileCdnRedirect, upload.cdnFile, upload.cdnFileReuploadNeeded,
fileHash, upload.getFile, upload.getCdnFile, upload.getCdnFileHashes,
upload.reuploadCdnFile. It adds no schema input or generated declarations.
The adapter is original CppGram code; no TDLib implementation was copied.
The spec documents AES-256-CTR, counters derived from byte offsets,
master-provided SHA-256 ranges, reupload routing, chunk restrictions and
stale-token fallback. The source implementation is not a claim that the
official specification grants a new license over all Layer 233 declarations.
The dedicated CDN connection/auth factory is not implemented by this phase.

Cryptographic known-answer fixtures: NIST SP 800-38A AES-256 CTR example;
SHA-256 of ASCII abc. Test-only OpenSSL EVP adapter (system library,
not bundled); production remains MbedTLS. See verification report.
