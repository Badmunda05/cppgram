# Bot API 10.5 layer: compatibility regression review

Status: WRITTEN FOR OWNER REVIEW. Nothing here is compiled or run. Each difference lists the owner decision it needs.

This review compares the inherited Bot API layer (cppgram::bot, tgbot-cpp derived) with the independent layer
(cppgram::botapi105). Items are numbered so the test mapping (TEST_COVERAGE_MAPPING.md) and the checklist can refer to them.

## C-1: inherited error categorisation (owner decision required)

Inherited behaviour: cppgram::errors::categorize() classifies bot::TgException. HTTP 429 maps to FloodWait, other
Telegram errors map to BotApi, and context_of() reports the code and retry_after.

Independent behaviour: botapi105 errors derive from cppgram::errors::Error. ApiError maps 429 to FloodWait and other
codes to BotApi, with the same context fields. ConfigError maps to Unknown.

Migration-period bridge (current state on independent-impl): src/compat/legacy_bot_errors.h, included by src/errors.cpp
only when CPPGRAM_LEGACY_BOT_COMPAT is defined. The define is PRIVATE on the full library and on cppgram_core when the
inherited component is built. So the inherited categorisation is preserved for code that still uses TgException.

What the removal patch does (migration/remove-inherited-tgbot): removes the bridge, because the type it reads
(bot::TgException) is removed. From that point, inherited categories exist only through botapi105::ApiError.

Consequence: code that catches TgException by type, or that checks categorize() on a TgException, must move to
botapi105::ApiError. The tests that still expect TgException categories are tests/security/errors_test.cpp and
tests/metrics (listed as residual breakages on the draft branch).

Owner decision needed: accept the end of the bridge at the removal patch, or keep a bridge type after removal.
Until this is decided, the removal patch is not applied.

## C-2: legacy Bot API argument mapping not carried over

Inherited behaviour: argument-object calls preserved legacy parameter order, legacy defaults, and a mapping of ephemeral
arguments to Bot API 10.3 parameters. PreservesLegacyEnums also belonged here.

Independent behaviour: typed parameter structs for each method, with the spec field names. No legacy order, defaults or
ephemeral remapping. A method that returned True in the inherited layer returns the spec type in the new layer
(setGameScore is "Message or True").

Consequence: callers written against the inherited argument objects must use the typed structs. The inherited tests
PreservesLegacyParameterOrder, MapsLegacyEphemeralArgumentsToBotApi10_3Parameters and PreservesLegacyDefaults are N/A.

Owner decision needed: confirm that the typed API is the replacement, and that legacy argument objects are not kept.

## C-3: webhook listener

Inherited behaviour: TgWebhookTcpServer on a fixed port, TgWebhookLocalServer over a Unix socket, and a default path
equal to the bot token.

Independent behaviour: WebhookServer (optional component cppgram_botapi105_webhook, Boost 1.70 or later). Plain HTTP,
bind 127.0.0.1 by default, path /webhook by default, secret header X-Telegram-Bot-Api-Secret-Token (constant-time
check), body limit, read and write timeouts, bounded concurrent connections, graceful stop. Telegram requires HTTPS, so
a TLS reverse proxy terminates TLS. See WEBHOOK_DEPLOYMENT.md.

Changed: the default path (the token is never placed in a URL path); no Unix socket listener; no fixed port 8080 default
(the example sets it through WEBHOOK_PORT).

Owner decision needed: D-LISTENER-TLS is approved by the owner (plain HTTP behind a trusted TLS proxy). The path default and
the removal of the Unix socket listener are recorded here for the owner's review.

## C-4: routing and listener lifecycle

- Handlers are isolated. An exception in one listener goes to on_error and the remaining listeners still run. The inherited
  layer stopped the remaining listeners (CallbackListenerExceptionPropagatesAndStopsLaterListeners is CHANGED).
- There is no handler removal. RemovedCommandListenerIsNotCalled and CommandListCanBeRegisteredAndRemoved are N/A.
- There is no unknown-command listener. An unknown command reaches the plain message handlers.
- Cancelling a poll is not an error. The inherited layer reported cancellation to the error handler; the new layer does not.
- Signal handling belongs to the caller. The examples install handlers and call stop().
- A handler error in the webhook path is reported to on_error and the update is still acknowledged with 200.

Owner decision needed: confirm that isolation (later listeners still run) is the required behaviour.

## D-DISABLED behaviour change (resolved from the spec)

The inherited test DisabledIsNotCountedAsAction is inverted. The new layer counts the disabled field as a type field, which
follows the spec sentence and the spec example (type "disabled"). Validation of a button with disabled plus another action is
rejected. This is a behaviour change for code that relied on the earlier draft reading. The validator and its tests were
corrected in passes 7 and 8 (see PROGRESS.md).

## Example behaviour differences (reported in pass 9)

1. echobot-proxy: the inherited example rotated four proxies on every error. The new example reads one proxy from PROXY at
   start. Rotation needs a restart with a different PROXY value. The proxy URL is never printed.
2. received-text-processing: a /start or /test sent while the bot waits for text is a command and does not satisfy the wait.
   The inherited example echoed it.
3. receive-file: the size reported by Telegram is checked before the download, and the downloaded file is removed after it
   has been read. The inherited example downloaded to memory first and checked afterwards.

Each difference needs owner acceptance before the removal patch is applied. None is claimed as validated.

## Summary of owner decisions

| ID | Decision | Current recommendation |
|---|---|---|
| C-1 | Ending the error bridge at the removal patch | accept, with the TgException tests moved to ApiError |
| C-2 | No legacy argument objects | accept |
| C-3 | Default path /webhook, no Unix socket listener | accept |
| C-4 | Handler isolation, no removal API, cancellation not an error | accept |
| D-DISABLED | disabled counts as a type field | resolved from the spec; confirm |
| D-VALIDATE | explicit keyboard validation, documented in the examples | accept |
| D-LISTENER-TLS | plain HTTP behind a trusted TLS proxy | approved by the owner |
| EX-1..EX-3 | the three example differences | accept |
