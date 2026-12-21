# Bot API 10.5 coverage

Status: functional bindings written; NOT compiled, NOT executed.

| Area | Declared | Compiled | Tested |
|---|---|---|---|
| Methods (194) | 194 (checked by tools/botapi/check_coverage.py) | no | no |
| Type names | 620 names in schema_types.h (structs, aliases) | no | no |
| Unions (27 + MaybeInaccessibleMessage) | yes | no | no |
| Codecs (structs, unions, RichText, InputFile) | yes | no | no |
| Transport (libcurl on mbedTLS) | yes | no | no |
| Client, errors, dispatch, poll, webhook, bot | yes | no | no |
| CMake component cppgram_botapi105 | yes | no | no |
| Unit tests (tests/botapi105) | written | no | no (PENDING) |
| Consumer example (examples/consumer/botapi105) | written | no | no (PENDING) |

Replacement of the 40 inherited tgbot-derived files: not started. Do not claim replacement until the new layer is validated.

Method check: `python3 tools/botapi/check_coverage.py` reports 194 spec methods and 194 declared, with 0 missing and 0 extra.

Audit update: setGameScore now returns Message or True (was True). Static reconciliation: 194 of 194 return types match the spec text (tools/botapi/audit_returns.py). The compile, test and live rows above are still unverified.

Pass seven: routing covers all Update kinds (declared, not compiled). Keyboard validation covers the spec rules (declared, not compiled). Webhook listener is declared behind CPPGRAM_BUILD_BOTAPI105_WEBHOOK (not compiled).
