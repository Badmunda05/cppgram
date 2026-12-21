# Bot API: independent generator architecture (design only)

Status: BLOCKED on the official Bot API source. No Bot API code was written in this phase. This document fixes the
design so the rewrite can start the moment the source is supplied.

## Rules

1. Methods, types and fields come only from the official Bot API page saved in `docs/independence/bot-api-source/`.
   Nothing is invented. Nothing is copied from tgbot-cpp, Kurigram, or any other project. The inherited input
   `api/telegram-bot-api.yaml` (produced by the third-party tgbotspec tool) is not used as a source.
2. The generator is part of the repository, written in C++20, and runs without a Python runtime dependency.
   It is reproducible: same source file, same output bytes.
3. Every generated file carries a header that names the source file and its SHA-256, and the generator command.
   No header claims a make target that does not exist.

## Pipeline

1. Parse the saved official page into an intermediate representation (IR), without interpretation.
2. Validate the IR: every type reference resolves, every method has a return type, field names are unique.
3. Emit C++ declarations, serialisation and deserialisation code from the IR, then format and write only if changed.

## Intermediate representation

```
Document   { source_path, source_sha256, api_version, types[], methods[] }
Type       { name, kind: object | union | enum, doc, fields[], variants[] (for union), enum_values[] }
Field      { name (wire), cpp_name, type_ref, optional, doc }
TypeRef    { kind: primitive | named | array | union, primitive?, name?, element? }
Method     { name, doc, params[], return_type }
Param      { name (wire), cpp_name, type_ref, optional, doc, allowed_upload }
```

The IR is plain data. Its serialised form is deterministic (sorted by name, no timestamps).

## Interfaces (to be designed from documented behaviour, not from tgbot-cpp)

- HTTP transport: `send(method, json_or_multipart) -> response`, with timeouts, retry policy and TLS verification
  always on. Existing `HttpClient` remains until the new transport passes the same tests.
- Dispatch: update routing from `getUpdates` or webhook payload to typed handlers.
- Error envelope: as documented on the official page. The `ok`, `result`, `error_code`, `description` and optional
  `parameters` fields are checked against the saved page before any code is written.

## Test plan (to run once the source exists; PENDING)

- Round-trip serialisation tests for each generated type with documented sample JSON from the official page.
- Negative tests: missing required field, unknown enum value, wrong union tag.
- Generator reproducibility: run twice, compare bytes.
- Compatibility: the public API in `include/cppgram/bot/` must compile unchanged for the existing examples.

## Provenance record to keep

For each generated file: the official source path, its SHA-256, the date the source was saved, and the Bot API version
it describes. This record goes into docs/historical/LICENSE_AUDIT.md when the layer is replaced.
