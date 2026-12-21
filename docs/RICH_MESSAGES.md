# Rich messages

CppGram has three ways to produce formatted messages. This document covers the one added in this update, and says how
the others fit.

| Way | Input | Status |
|-----|-------|--------|
| HTML and MarkdownV2 parsing (`parse_html`, `parse_markdown`, `send_text`) | markup string | existing |
| Rich inline results (`RichMessageInput`, `inputBotInlineMessageRichMessage`) | HTML or Markdown body, plus files | existing |
| **`RichMessageBuilder` and `send_formatted`** | builder calls | new (`include/cppgram/rich_message.h`) |

## Builder

```cpp
#include "cppgram/rich_message.h"

const cppgram::FormattedText text = cppgram::RichMessageBuilder()
    .bold("Hello ")
    .italic("CppGram")
    .text("\n")
    .styled("both", cppgram::RichMessageBuilder::kBold | cppgram::RichMessageBuilder::kUnderline)
    .link("the docs", "https://example.com/docs")
    .code("client.connect();")
    .blockquote("quoted", /*expandable=*/false)
    .build();

client.send_formatted(client.resolve("me"), text);
```

Calls: `text`, `styled` (flags `kBold`, `kItalic`, `kUnderline`, `kStrike`, `kSpoiler`), `bold`, `italic`, `underline`,
`strike`, `spoiler`, `code`, `pre(text, language)`, `link(text, url)`, `mention(text, user_id)`,
`custom_emoji(alt, document_id)`, `blockquote(text, expandable)`.

## Rules the builder enforces

- **Offsets** are UTF-16 code units, computed from the text. A surrogate pair (for example most emoji) counts as two.
- **Runs do not overlap.** Each call adds one run, so entity ranges cannot conflict.
- **Nesting** comes only from style flags on one run. `bold | italic` gives two entities over the same range. Links,
  mentions, custom emoji, blockquotes, code and pre take no style flags.
- **Code and pre** contain no other entities. `validate_formatted_text` rejects any entity that touches one.
- **Link URLs** must start with `http://`, `https://` or `tg://`. Other schemes are rejected, including `mailto:`.
- **User and document ids** must be positive.
- **Pre language** must not contain spaces or control characters.
- **Text** must be valid UTF-8 (strict: no overlong forms, no surrogates, nothing above U+10FFFF) and not empty.
- **Limits:** message text is at most 4096 UTF-16 units, and `build_caption()` checks 1024 units. These are the limits
  this builder enforces. They are not re-checked against a live server.
- **Entity order** in the result is by offset, then longest first.

Violations throw `RichMessageError`, which derives from `std::invalid_argument`. The message names the rule.

## Sending

`Client::send_formatted(target, text, reply_to, effect)` checks the text with `validate_formatted_text` and sends it with
the entities. It returns the sent `Message`. It shares its request and result handling with `send_text`.

## Supported entity kinds

| Kind | Builder call | TL |
|------|--------------|----|
| Bold, Italic, Underline, Strike, Spoiler | `bold` ... `spoiler` | `messageEntityBold`, ... `messageEntitySpoiler` |
| Code, Pre | `code`, `pre` | `messageEntityCode`, `messageEntityPre` |
| TextUrl | `link` | `messageEntityTextUrl` |
| MentionName | `mention` | `messageEntityMentionName` |
| CustomEmoji | `custom_emoji` | `messageEntityCustomEmoji` |
| Blockquote | `blockquote(..., false)` | `messageEntityBlockquote` (collapsed = false) |
| ExpandableBlockquote | `blockquote(..., true)` | `messageEntityBlockquote` (collapsed = true) |

`TextEntity::Kind` gained `CustomEmoji` and `ExpandableBlockquote` in this update. They were appended, so existing
enumerator values did not change. Received collapsed blockquotes are now reported as `ExpandableBlockquote`. Before this
update they were reported as `Blockquote`. Code that switches on `TextEntity::Kind` should handle the two new values.

## Not supported

- **Media captions with entities.** `send_photo` and `send_document` take a plain string caption. `build_caption()`
  validates a caption, and `examples/rich_message_caption.cpp` prints the result, but nothing sends it with entities yet.
- **Entity kinds not in the table above**, for example date-time, bank card and TON address.
- **MTProto `RichMessage` (`RichText` tree) construction.** `RichMessageInput` already sends HTML or Markdown bodies.
  The `RichText` tree is decoded on receive (`RichBlockInfo`), but this builder does not produce it.
