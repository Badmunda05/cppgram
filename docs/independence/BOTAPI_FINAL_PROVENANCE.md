# Bot API implementation provenance

## Current implementation

The current Bot API 10.5 implementation uses a CppGram
specification extractor, model generator, generated declarations,
JSON codecs, and handwritten runtime implementation.

## Development history

- b6ab925: specification extractor and inventory.
- 572832c: model generator and generated declarations.
- 2e7a6b9: functional Bot API implementation.
- 03018e2: static implementation audits.
- 3dc84eb: routing, webhook and validation additions.
- df67b43: inherited Bot API implementation removal.
- 2fb8cfb: archived inherited source removal.

## Evidence

The creation history and generator architecture support
the independent implementation claim.

Evidence report SHA256:
d7df8d0860cfbf4d38352e01a98e2d5b32a6b4fd95f28c33d308f38320458930

## Limitations

Commit history, source attribution and similarity screening
do not independently establish complete copyright clearance.

Historical tgbot-cpp MIT obligations remain preserved.
Current release notice removal requires a separate
copyright and redistribution assessment.

## Validation

Checkpoint 62f6b67:
924 enabled regression tests passed.
One previously disabled scrypt test was not executed.
