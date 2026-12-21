# Bot API 10.5 code generation

Status: implemented, not compiled, not executed. Every test is PENDING (see VALIDATION_PENDING.md).

## Inputs and outputs

- Spec source: Bot API 10.5 HTML supplied as view-source. `tools/botapi/extract_bot_api_spec.py` strips tags and
  unescapes text, then splits on `<h3>` and `<h4>` headings. It records method and type names, anchors, rows and links.
- `tools/botapi/generate_model.py` reads the extracted spec and writes:
  - `include/cppgram/botapi105/generated/schema_types.h`: forward declarations, structs, tagged unions as `std::variant`
    aliases, `RichText`, and `*Params` structs.
  - `include/cppgram/botapi105/generated/schema_codec.h`: `Codec<T>` specialisations. It includes `codec_manual.inc`.
  - `include/cppgram/botapi105/generated/methods.h`: one typed inline function per method and a method table.
  - `docs/independence/BOT_API_10_5_GENERATION_REPORT.md`: counts and the override list.
- `tools/botapi/check_coverage.py` is a static check. It reads the inventory and the generated headers and reports
  missing or extra methods. It does not compile.

## Model rules

- A type is a struct. Optional fields are `std::optional` or `std::shared_ptr` with a default. Lists are `std::vector`.
- A union is a `std::variant` of `std::shared_ptr` arms. The discriminator is a quoted literal or a "must be X" phrase.
  27 of 29 unions are discriminated automatically. Exceptions:
  - `MaybeInaccessibleMessage` is selected by `date == 0`, in `codec_manual.inc`.
  - `InputMessageContent` is write-only.
- `RichText` is a recursive struct wrapper, because a variant cannot hold itself directly.
- `InputFile` is hand-written (`types_manual.h`, `codec_manual.inc`). It writes `attach://<name>` and queues an upload.
- Return overrides (33 entries in `generate_model.py`, `RETURN_OVERRIDES`) cover methods whose result is a variant,
  a vector or a boolean. Each override is checked against the spec text.

## Codec rules

- Decode ignores unknown fields. A missing required field throws `MissingFieldError`.
- Integers are `std::int64_t` and are read from JSON integers without a double round trip.
- An unknown discriminator throws `UnknownVariantError`. The dispatcher reports it and keeps running.
- Encoding omits absent optionals. A discriminator is written by default.

## Known limits (unverified)

- Explicit specialisation order in `schema_codec.h` has not been compiled.
- The `std::variant` codec specialisation has not been compiled.
- `json` alias redeclaration and curl option macros have not been compiled.
- Return types come from the spec text and the overrides. They have not been checked against a live Bot API.

## Regeneration

    python3 tools/botapi/extract_bot_api_spec.py <view-source.html> --out <dir>
    python3 tools/botapi/generate_model.py
    python3 tools/botapi/check_coverage.py

Generation was run in earlier passes. Nothing in this pass changed the generator's output.

## Audit update

- RETURN_OVERRIDES: setGameScore changed from True to "Message or True" after reconciliation against the spec text. Other overrides were checked one by one.
- Static audit tools (read files only): tools/botapi/audit_returns.py and tools/botapi/audit_params.py compare the spec JSON with the generated headers. Both currently report no mismatches.
