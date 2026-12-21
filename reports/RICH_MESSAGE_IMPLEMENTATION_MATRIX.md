# Rich message implementation matrix

Status key as in `VOICE_CHAT_IMPLEMENTATION_MATRIX.md`.

## Audit of what existed

| Component | Before this update | Where |
|-----------|--------------------|-------|
| HTML parser to entities | existed | `src/parser.cpp`, `parser.h` |
| MarkdownV2 parser to entities | existed | `src/parser.cpp` |
| UTF-16 length helper | existed | `parser.h` (`utf16_length`) |
| Entity kinds: Bold, Italic, Underline, Strike, Spoiler, Code, Pre, TextUrl, MentionName, Blockquote | existed | `parser.h` |
| Rich inline result body (HTML or Markdown, files) | existed | `client.h` (`RichMessageInput`) |
| Decoding of received rich blocks | existed | `src/rich_blocks.cpp` |
| Send text with entities | existed (`send_text`, from a parsed string only) | `src/text.cpp` |
| Programmatic builder with validation | **did not exist** | |
| Send already-built entities | **did not exist** | |
| CustomEmoji and ExpandableBlockquote entity kinds | **did not exist** | |

## Feature matrix

| Feature | Status | Where | Test |
|---------|--------|-------|------|
| Bold, Italic, Underline, Strike, Spoiler | Implemented | `rich_message.cpp` | `EachStyleProducesOneEntityWithAsciiOffsets` |
| Inline code | Implemented | `rich_message.cpp` | `CodeAndPreCarryTheirKindAndLanguage` |
| Preformatted code block with language | Implemented | `rich_message.cpp` | `CodeAndPreCarryTheirKindAndLanguage`, `RejectsPreLanguageWithSpaces` |
| Text links (http, https, tg only) | Implemented | `rich_message.cpp` | `LinkMentionAndCustomEmojiCarryTheirPayload`, `RejectsUrlsWithoutAHttpOrTgScheme` |
| Text mentions (user id) | Implemented | `rich_message.cpp` | `RejectsNonPositiveMentionAndEmojiIds` |
| Custom emoji | Implemented (new kind `CustomEmoji`) | `rich_message.cpp`, `convert.cpp` | `LinkMentionAndCustomEmojiCarryTheirPayload` |
| Blockquote | Implemented | `rich_message.cpp` | `BlockquoteAndExpandableBlockquoteAreDistinctKinds` |
| Expandable blockquote (new kind `ExpandableBlockquote`) | Implemented | `rich_message.cpp`, `convert.cpp` | `BlockquoteAndExpandableBlockquoteAreDistinctKinds` |
| UTF-16 offsets and lengths | Implemented | `rich_message.cpp` | `OffsetsCountUtf16UnitsNotBytesOrCodePoints`, `StyledEntityLengthCountsSurrogatePairs`, `Utf16LengthMatchesBuiltText` |
| Unicode validity (strict UTF-8) | Implemented | `rich_message.cpp` | `ValidateFormattedText.RejectsInvalidUtf8` |
| Nested formatting via style flags | Implemented (one run, combined flags) | `rich_message.cpp` | `CombinedStyleFlagsGiveOverlappingEntitiesOverTheSameRange` |
| Code and pre contain no entities | Implemented (validation) | `rich_message.cpp` | `RejectsEntitiesInsideCodeOrPre`, `AcceptsEntitiesNextToCodeWithoutOverlap` |
| Entity ordering | Implemented (offset, then longest first) | `rich_message.cpp` | `EntitiesAreSortedByOffsetThenLongestFirst` |
| Invalid offsets and ranges | Implemented (validation) | `rich_message.cpp` | `RejectsEntityRangesOutsideTheText` |
| Message limit 4096 UTF-16 units | Implemented | `rich_message.h` | `MessageLimitIsEnforcedInUtf16Units` |
| Caption limit 1024 UTF-16 units | Implemented (`build_caption`) | `rich_message.h` | `CaptionLimitIsOneKilobyteOfUtf16` |
| Caption formatting (entities on media captions) | **Missing**: media send takes a plain caption | | |
| Rich media captions | **Missing** (see above) | | |
| Inline keyboards with rich text | Partial: `send_with_markup` takes text without entities. Use `send_formatted` for text, and an inline keyboard via `send_with_markup` separately. | `client.h` | |
| Send built entities (`send_formatted`) | Implemented | `src/text.cpp` | `RichMessageInput`-style fake-DC test not added; validation covered by pure tests |
| MTProto `RichText` tree construction | Missing | | |
| Serialization of entities to TL | Implemented (`to_tl_entity`) | `src/convert.cpp` | covered through `send_formatted` in review; no fake-DC serialization test was added |
| Received collapsed blockquote reported as expandable | Implemented (behavior change, see `docs/RICH_MESSAGES.md`) | `src/convert.cpp` | none |

## Gaps in tests

- No fake-DC test checks the bytes of a `messages.sendMessage` request that carries entities from `send_formatted`.
  The entity conversion is a direct mapping in `convert.cpp`, but this is not proven by a test.
