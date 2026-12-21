# New Layer 233 evidence — 2026-12-18

The official public Telegram schema page was checked using the browser:
https://core.telegram.org/schema — it displays Layer 225. The pinned schema
JSON and regenerated outputs remain the same as in Phase 1.

An additional public source is the official organization repository
https://github.com/TelegramMessenger/widget-sandbox. Its documentation
describes the Layer 233 widget wire specification (dated 2026-10-26 in
the document):
https://github.com/TelegramMessenger/widget-sandbox/blob/1cde0068daba8437f53eac0b61c395d29b8f89e3/docs/tgw-format.md

Raw document SHA256:
c35730e88756e6268b66eac64327284d55ebf125f7798ee0f40735ffb0da9520

Repository metadata from https://api.github.com/repos/TelegramMessenger/widget-sandbox
returned license=null at the time of inspection, and a request for its top-level
LICENSE returned 404. This is not proof that no license or separate rights
grant exists anywhere, but no such grant was verified in this audit.
No widget source or verbatim spec was copied into the partial package.

The first TL block supplies 19 names without explicit constructor IDs.
The audit tool independently calculates the canonical Telegram CRC and
compares structure and result against the original pinned Layer 233
inventory. Results: 2 exact structures with matching CRC, 7 matching CRCs
with different declared fields/types (including bytes/string distinctions),
10 different CRCs, and 305 original declarations not covered.

Exact matches: messages.widgetPublicDataNotModified and
messages.getWidgetPublicData. They corroborate wire facts, not a verified
independent redistribution license. The other declarations cannot be
silently substituted; the widget document and original TDLib snapshot
reflect different structural versions for several entries.

For the broader source search, gotd's own documentation confirms its
schema comes from Telegram Desktop:
https://gotd.dev/docs/advanced/layers/
That does not establish independent permissive sourcing of the schema.
The prior 324-row candidate inventory for Grammers and Telethon is retained.

No verified independent clearance was added in this phase. The full original
source distribution still requires its existing notices; the public Layer 225
partial package excludes TDLib-derived schema inputs and outputs. BSL-1.0's
source-notice requirement and distinct object-code exception are described by
https://opensource.org/license/BSL-1.0. Telegram developer terms:
https://core.telegram.org/api/terms. The engineering audit is not a legal
determination that all protocol facts or all prior code are MIT-licensable.

Reproduce the widget comparison (external inputs not bundled):
```sh
python3 tools/audit_widget_spec.py --v9-schema /path/to/original/layer233_extra.tl \
  --widget-doc /path/to/pinned/tgw-format.md \
  --output provenance/layer233-widget-audit.csv
```
