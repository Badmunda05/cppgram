# Bot API widgets and Web Apps

## What exists today

| Feature | Where | Status |
|---------|-------|--------|
| Web App inline button (`InlineButton::web_app`) | `include/cppgram/types.h`, `include/cppgram/client.h` (`send_with_markup`) | implemented |
| Web App reply keyboard button (`ReplyButtonKind::WebApp`) | `include/cppgram/types.h` | implemented |
| Bot API `WebAppInfo`, `WebAppData`, `SentWebAppMessage`, `MenuButtonWebApp`, `answerWebAppQuery` | `include/cppgram/bot/Types.h`, `ApiMethods.inc.h` | implemented (10.3 spec) |
| Web App initData verification (HMAC-SHA256, time window) | `include/cppgram/webapp.h` | implemented |
| MTProto widget TL (`messageMediaWidget`, `inputMediaWidget`, `updateBotWidgetQuery`, `messages.getBotWidgetQueryAnswer`, and the rest) | generated `api.h` | generated. No high-level wrapper. |
| `InlineKeyboard` in the MTProto client | `send_with_markup`, `edit_message_reply_markup` | implemented |
| Bot API 10.4 widgets (`sendWidget`, `sendSharedWidget`, `answerWidgetQuery`, `editMessageWidgetData`, `editSharedWidgetData`, `Widget`, `WidgetQuery`, `InputWidgetMessageContent`, `InputSharedWidgetMessageContent`) | none | not implemented |

## Bot API 10.4 widgets

The official changelog (`core.telegram.org/bots/api-changelog`, 10.4, November 9, 2026) lists these as new:

- Methods: `sendWidget`, `sendSharedWidget`, `answerWidgetQuery`, `editMessageWidgetData`, `editSharedWidgetData`.
- Types: `Widget`, `WidgetQuery`, `SharedWidgetQuery`, `WidgetQueryType`, `WidgetQueryTypeData`,
  `WidgetQueryTypeSignData`, `WidgetQueryTypeSentTransaction`, `WidgetQueryWallet`, `InputWidgetMessageContent`,
  `InputSharedWidgetMessageContent`.
- Fields: `Message.widget`, `ExternalReplyInfo.widget`, `Update.widget_query`, `Update.shared_widget_query`.
- Limits from the changelog: widgets go only to private chats in production, sent widgets are protected content, and
  widgets cannot yet be sent through inline queries in production.

None of these is implemented. The changelog gives names and limits, not full parameter tables, so no request or response
types were written. See `docs/BOT_API_COMPATIBILITY.md`.

## Web App handling rules

- Data from a Web App is untrusted until `cppgram::webapp::verify` accepts its `initData`. The check uses the bot token,
  the time window in `VerifyOptions`, and a constant-time comparison. Read `webapp.h` for the exact rules.
- The bot token is not stored or logged by the verifier.

## Examples

- `examples/web_app_button.cpp`: sends a message with a Web App inline button through the MTProto client.
- A widget example is not included, because the 10.4 widget methods are not implemented.
