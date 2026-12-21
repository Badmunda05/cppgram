# Bot API version compatibility

## Declared and verified

| Item | Value | How verified |
|------|-------|--------------|
| Spec version in the repository | 10.3 (`api/telegram-bot-api.yaml`, `info.version`) | file read |
| Operations in the 10.3 spec | 185 | count of `operationId:` lines |
| Operations declared in CppGram | 185 of 185 | each camelCase name matched as a method declaration in `include/cppgram/bot/ApiMethods.inc.h` or `Api.h` |
| Latest official version | 10.4, published November 9, 2026 | official changelog (fetched this session) |
| Kurigram Bot API version | none (MTProto client, version 2.2.27) | searched the tree |

## Not verified

- Request serialization and response parsing for each of the 185 operations, except where existing tests cover them.
- Field-by-field equality between `api/telegram-bot-api.yaml` and the official 10.3 page.
- Any 10.4 field or parameter. The changelog was read for names; the full parameter tables were not used.

## Policy

- The supported version is 10.3. This update does not claim 10.4 support.
- No 10.4 method or type was added from the changelog summary, because that would require guessing field names and JSON
  shapes.
- `docs/BOT_API_COMPATIBILITY.md` documents the gap. An upgrade path is listed there.

## Compatibility limits

- Methods declared in the 10.3 spec exist. Behavior under a live Bot API server is not tested here.
- The MTProto layer is 233, shared with Kurigram. That is separate from the Bot API version.
