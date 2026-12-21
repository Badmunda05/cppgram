# Historical compatibility report

This report describes the retired Bot API 10.3 baseline, not the current Bot API 10.5 implementation. The old generator inputs are no longer distributed.

---

# Bot API compatibility

## Version

- CppGram's Bot API surface is the 10.3 specification in `api/telegram-bot-api.yaml` (`info.version: "10.3"`).
- Every one of the 185 operations in that file has a method declaration in `include/cppgram/bot/ApiMethods.inc.h` or
  `include/cppgram/bot/Api.h` (checked by name, camelCase, this session). That is a declaration check. Serialization of
  each request and parsing of each response is covered by the existing `cppgram_bot_test` target, not re-verified here.
- Bot API 10.4 is published (Telegram changelog, dated November 9, 2026). CppGram does not implement it. The 10.4
  additions are listed in `docs/BOT_API_WIDGETS.md`.

## Specification sources

CppGram's HTTP Bot API and MTProto interfaces are maintained separately.
Bot API compatibility is evaluated against the Telegram Bot API
specification and official changelog:

https://core.telegram.org/bots/api-changelog

## Method and type coverage against 10.4

| Item | Status |
|------|--------|
| 10.4 new methods (8): `sendWidget`, `sendSharedWidget`, `answerWidgetQuery`, `editMessageWidgetData`, `editSharedWidgetData`, `getUniqueGift`, `deleteBusinessAccountGift`, `getChatShareThemeBackdrops` | none implemented |
| 10.4 new types (examples): `Widget`, `WidgetQuery`, `SharedWidgetQuery`, `WidgetQueryType` and subtypes, `InputWidgetMessageContent`, `InputSharedWidgetMessageContent`, `TonWalletCard`, `TonNft`, `TonWalletTransfer`, `ChatShareTheme`, `EmojiType`, `RichTextTonAddress`, `PaidMessagesWaived` | absent from `include/cppgram/bot/Types.h` |
| 10.3-changelog types that the 10.4 changelog also lists or that 10.3 added (`CommunityChatJoined`, `RichMessageButton`, `RichTextButton`, `RichBlockButtons`, `DisabledButton`, `MessageGenerationStopped`, `RichBlockDocument`, `RichBlockExpandableBlockQuotation`, `EphemeralMessageParameters`) | present (verified by name) |
| Web App button, Web App data, Web App query result | present (see `docs/BOT_API_WIDGETS.md`) |

## Not verified

- Behavior of each 10.3 method against live Bot API servers.
- Whether `api/telegram-bot-api.yaml` matches the official 10.3 page field by field. Only the operation names were
  compared.
- The 10.4 field-level changes. The changelog names fields. The exact parameter tables were not fetched in full, so no
  10.4 code was written from them.

## Upgrading to 10.4

Needed: the full 10.4 method and type definitions, a regenerated `api/telegram-bot-api.yaml`, the `ApiMethods` and
`Types.h` additions, serialization tests for each new request, and a version bump in the spec and changelog. Doing it
from the changelog summary alone would invent parameter names, which this project does not do.
