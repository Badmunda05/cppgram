# Bot API widget implementation matrix

Status key as in `VOICE_CHAT_IMPLEMENTATION_MATRIX.md`. "Bot API" means the HTTP interface in `include/cppgram/bot/`.
"MTProto" means `include/cppgram/client.h`.

## Bot API 10.4 widget features

| Feature | Official source | Status |
|---------|-----------------|--------|
| `sendWidget` | 10.4 changelog | Missing |
| `sendSharedWidget` | 10.4 changelog | Missing |
| `answerWidgetQuery` | 10.4 changelog | Missing |
| `editMessageWidgetData` | 10.4 changelog | Missing |
| `editSharedWidgetData` | 10.4 changelog | Missing |
| `Widget`, `WidgetQuery`, `SharedWidgetQuery` | 10.4 changelog | Missing |
| `WidgetQueryType`, `WidgetQueryTypeData`, `WidgetQueryTypeSignData`, `WidgetQueryTypeSentTransaction`, `WidgetQueryWallet` | 10.4 changelog | Missing |
| `InputWidgetMessageContent`, `InputSharedWidgetMessageContent` | 10.4 changelog | Missing |
| `Message.widget`, `ExternalReplyInfo.widget` | 10.4 changelog | Missing |
| `Update.widget_query`, `Update.shared_widget_query` | 10.4 changelog | Missing |
| Widget send limits (private chats only, protected content, no inline in production) | 10.4 changelog | not applicable until implemented |

## Bot API 10.3 features touching widgets, Web Apps and keyboards

| Feature | Status | Where |
|---------|--------|-------|
| Web App inline button (Bot API and MTProto) | Implemented | `types.h` (`InlineButton::web_app`), `client.h` (`send_with_markup`) |
| Web App reply button (MTProto) | Implemented | `types.h` (`ReplyButtonKind::WebApp`) |
| `WebAppInfo`, `WebAppData`, `SentWebAppMessage`, `MenuButtonWebApp` | Implemented (declared) | `bot/Types.h` |
| `answerWebAppQuery`, `setChatMenuButton` | Implemented (declared) | `bot/ApiMethods.inc.h` |
| initData verification | Implemented | `webapp.h`, `security/webapp_test.cpp` |
| `DisabledButton` (inline keyboard button `disabled`) | Implemented (declared) | `bot/Types.h` |
| `RichMessageButton`, `RichTextButton`, `RichBlockButtons` | Implemented (declared) | `bot/Types.h` |
| `InlineKeyboardMarkup.force_reply` and `ReplyKeyboardMarkup.force_reply` | not checked field by field | |

## MTProto widget TL (already generated, same as Kurigram)

| Constructor or function | Wrapper in `Client` | Status |
|-------------------------|---------------------|--------|
| `inputMediaWidget`, `inputMediaWidgetId`, `messageMediaWidget` | `WidgetSendInfo` (send path) | Partial: a send struct exists in `client.h`. Not checked against all fields. |
| `updateBotWidgetQuery`, `updateInlineBotWidgetQuery`, `updateBotWidgetCopyQuery`, `updateMessageWidgetData` | none | Generated only. Reaches `on_raw_update` handlers. |
| `messages.getBotWidgetQueryAnswer`, `messages.setBotWidgetQueryAnswer`, `messages.editMessageWidgetData`, `messages.editInlineBotMessageWidgetData` | none | Generated only |
| `inputBotInlineMessageWidget`, `botInlineMessageWidget` | `InlineTextResultInfo::Widget` (partial) | Partial |

Kurigram's widget query handling is also MTProto. It is not an implementation of Bot API 10.4 widgets.

## Checks on the claimed gaps

- Searched `src/` and `include/` for each 10.4 method name: none present.
- Searched `include/cppgram/bot/Types.h` for 14 of the 10.4 type names: all absent (`Widget`, `WidgetQuery`,
  `SharedWidgetQuery`, `WidgetQueryType`, `WidgetQueryTypeData`, `TonWalletCard`, `TonNft`, `TonWalletTransfer`,
  `ChatShareTheme`, `ChatShareThemeEmoji`, `EmojiType`, `EmojiTypeCustomEmoji`, `RichTextTonAddress`, `PaidMessagesWaived`).
