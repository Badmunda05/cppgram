# Phase 8 public protocol evidence

Sources accessed 2026-12-18:
- https://core.telegram.org/cdn
- https://core.telegram.org/method/help.getCdnConfig
- https://core.telegram.org/mtproto/mtproto-transports
- https://core.telegram.org/api/updates
- https://core.telegram.org/method/updates.getDifference

Original implementations use already present public Layer 225 TL types.
CDN config and key material originate on the authenticated master DC,
not the CDN. The dedicated session uses a fresh transport/auth key,
generic initialization metadata and no authorization import/export.
A framed 4-byte negative error payload is recognized by the session.
The global difference loop requires a compare-and-swap atomic
transaction supplied by the caller. No TDLib implementation or Layer
233-only declarations have been added. The new RSA test fixture was
locally generated; only public key encodings are included.
