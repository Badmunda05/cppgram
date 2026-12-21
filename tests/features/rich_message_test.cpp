// RichMessageBuilder and validate_formatted_text. Pure offline tests: entity kinds, UTF-16 offsets, nesting, ordering, and
// every rejection rule. No network and no Client.
#include <gtest/gtest.h>

#include <string>

#include "cppgram/parser.h"
#include "cppgram/rich_message.h"

using cppgram::FormattedText;
using cppgram::RichMessageBuilder;
using cppgram::RichMessageError;
using cppgram::TextEntity;
using cppgram::validate_formatted_text;

namespace {

TextEntity entity(TextEntity::Kind kind, std::int32_t offset, std::int32_t length) {
    TextEntity e;
    e.kind = kind;
    e.offset = offset;
    e.length = length;
    return e;
}

// Repeats a string n times. Used to reach exact UTF-16 lengths.
std::string repeat(const std::string& s, int n) {
    std::string out;
    for (int i = 0; i < n; ++i)
        out += s;
    return out;
}

const std::string kGrin = "\xF0\x9F\x98\x80"; // U+1F600: 4 UTF-8 bytes, 2 UTF-16 units

} // namespace

TEST(RichMessageBuilder, EachStyleProducesOneEntityWithAsciiOffsets) {
    const FormattedText t = RichMessageBuilder()
                                .text("a")
                                .bold("bb")
                                .italic("ccc")
                                .underline("dddd")
                                .strike("eeeee")
                                .spoiler("ffffff")
                                .build();
    EXPECT_EQ(t.text, "abbcccddddeeeeeffffff");
    ASSERT_EQ(t.entities.size(), 5u);
    EXPECT_EQ(t.entities[0].kind, TextEntity::Kind::Bold);
    EXPECT_EQ(t.entities[0].offset, 1);
    EXPECT_EQ(t.entities[0].length, 2);
    EXPECT_EQ(t.entities[1].kind, TextEntity::Kind::Italic);
    EXPECT_EQ(t.entities[1].offset, 3);
    EXPECT_EQ(t.entities[1].length, 3);
    EXPECT_EQ(t.entities[2].kind, TextEntity::Kind::Underline);
    EXPECT_EQ(t.entities[2].offset, 6);
    EXPECT_EQ(t.entities[2].length, 4);
    EXPECT_EQ(t.entities[3].kind, TextEntity::Kind::Strike);
    EXPECT_EQ(t.entities[3].offset, 10);
    EXPECT_EQ(t.entities[3].length, 5);
    EXPECT_EQ(t.entities[4].kind, TextEntity::Kind::Spoiler);
    EXPECT_EQ(t.entities[4].offset, 15);
    EXPECT_EQ(t.entities[4].length, 6);
}

TEST(RichMessageBuilder, OffsetsCountUtf16UnitsNotBytesOrCodePoints) {
    // One emoji is two UTF-16 units. "é" is one unit but two UTF-8 bytes.
    const FormattedText t = RichMessageBuilder().text(kGrin).bold("x").text("é").italic("y").build();
    EXPECT_EQ(t.text, kGrin + "x\xC3\xA9y");
    ASSERT_EQ(t.entities.size(), 2u);
    EXPECT_EQ(t.entities[0].kind, TextEntity::Kind::Bold);
    EXPECT_EQ(t.entities[0].offset, 2); // after the emoji's two units
    EXPECT_EQ(t.entities[0].length, 1);
    EXPECT_EQ(t.entities[1].kind, TextEntity::Kind::Italic);
    EXPECT_EQ(t.entities[1].offset, 4); // 2 (emoji) + 1 (x) + 1 (é)
    EXPECT_EQ(t.entities[1].length, 1);
}

TEST(RichMessageBuilder, StyledEntityLengthCountsSurrogatePairs) {
    const FormattedText t = RichMessageBuilder().bold(repeat(kGrin, 3)).build();
    ASSERT_EQ(t.entities.size(), 1u);
    EXPECT_EQ(t.entities[0].offset, 0);
    EXPECT_EQ(t.entities[0].length, 6); // three emoji, two units each
}

TEST(RichMessageBuilder, CombinedStyleFlagsGiveOverlappingEntitiesOverTheSameRange) {
    const FormattedText t
        = RichMessageBuilder().styled("nest", RichMessageBuilder::kBold | RichMessageBuilder::kItalic).build();
    ASSERT_EQ(t.entities.size(), 2u);
    for (const auto& e : t.entities) {
        EXPECT_EQ(e.offset, 0);
        EXPECT_EQ(e.length, 4);
    }
    EXPECT_EQ(t.entities[0].kind, TextEntity::Kind::Bold);
    EXPECT_EQ(t.entities[1].kind, TextEntity::Kind::Italic);
}

TEST(RichMessageBuilder, PlainStylesAddNoEntity) {
    const FormattedText t = RichMessageBuilder().styled("plain", RichMessageBuilder::kPlain).build();
    EXPECT_EQ(t.text, "plain");
    EXPECT_TRUE(t.entities.empty());
}

TEST(RichMessageBuilder, CodeAndPreCarryTheirKindAndLanguage) {
    const FormattedText t = RichMessageBuilder().code("x = 1").text(" ").pre("int y;", "cpp").build();
    ASSERT_EQ(t.entities.size(), 2u);
    EXPECT_EQ(t.entities[0].kind, TextEntity::Kind::Code);
    EXPECT_EQ(t.entities[0].offset, 0);
    EXPECT_EQ(t.entities[0].length, 5);
    EXPECT_EQ(t.entities[1].kind, TextEntity::Kind::Pre);
    EXPECT_EQ(t.entities[1].offset, 6);
    EXPECT_EQ(t.entities[1].length, 6);
    EXPECT_EQ(t.entities[1].language, "cpp");
}

TEST(RichMessageBuilder, LinkMentionAndCustomEmojiCarryTheirPayload) {
    const FormattedText t = RichMessageBuilder()
                                .link("site", "https://example.com/a?b=1")
                                .text(" ")
                                .mention("ann", 42)
                                .text(" ")
                                .custom_emoji("*", 5555)
                                .build();
    ASSERT_EQ(t.entities.size(), 3u);
    EXPECT_EQ(t.entities[0].kind, TextEntity::Kind::TextUrl);
    EXPECT_EQ(t.entities[0].url, "https://example.com/a?b=1");
    EXPECT_EQ(t.entities[1].kind, TextEntity::Kind::MentionName);
    EXPECT_EQ(t.entities[1].user_id, 42);
    EXPECT_EQ(t.entities[1].offset, 5);
    EXPECT_EQ(t.entities[2].kind, TextEntity::Kind::CustomEmoji);
    EXPECT_EQ(t.entities[2].document_id, 5555);
    EXPECT_EQ(t.entities[2].offset, 9);
}

TEST(RichMessageBuilder, BlockquoteAndExpandableBlockquoteAreDistinctKinds) {
    const FormattedText t = RichMessageBuilder().blockquote("quoted").text("\n").blockquote("hidden", true).build();
    ASSERT_EQ(t.entities.size(), 2u);
    EXPECT_EQ(t.entities[0].kind, TextEntity::Kind::Blockquote);
    EXPECT_EQ(t.entities[1].kind, TextEntity::Kind::ExpandableBlockquote);
    EXPECT_EQ(t.entities[1].offset, 7);
    EXPECT_EQ(t.entities[1].length, 6);
}

TEST(RichMessageBuilder, EmptyStringsAddNothing) {
    RichMessageBuilder b;
    b.text("").bold("").code("").link("", "https://x.y").custom_emoji("", 1);
    EXPECT_TRUE(b.empty());
    EXPECT_THROW(static_cast<void>(b.build()), RichMessageError);
}

TEST(RichMessageBuilder, EntitiesFollowTextOrderWithNestedStylesAtOneOffset) {
    // Runs are appended in order, so entities come out in text order. Two styles on one run share an offset and a
    // length. Both must be present, and the offsets must never decrease.
    const FormattedText t = RichMessageBuilder()
                                .styled("ab", RichMessageBuilder::kItalic)
                                .styled("cd", RichMessageBuilder::kBold | RichMessageBuilder::kStrike)
                                .link("e", "https://x.y")
                                .build();
    ASSERT_EQ(t.entities.size(), 4u);
    for (std::size_t i = 1; i < t.entities.size(); ++i) {
        EXPECT_LE(t.entities[i - 1].offset, t.entities[i].offset);
    }
    EXPECT_EQ(t.entities[0].kind, TextEntity::Kind::Italic);
    EXPECT_EQ(t.entities[0].offset, 0);
    EXPECT_EQ(t.entities[1].offset, 2);
    EXPECT_EQ(t.entities[2].offset, 2);
    EXPECT_EQ(t.entities[3].kind, TextEntity::Kind::TextUrl);
    EXPECT_EQ(t.entities[3].offset, 4);
}

TEST(RichMessageBuilder, Utf16LengthMatchesBuiltText) {
    RichMessageBuilder b;
    b.text(kGrin).bold("ab").text("\xE2\x82\xAC"); // emoji (2), ab (2), euro sign (1)
    EXPECT_EQ(b.utf16_length(), 5u);
    const FormattedText t = b.build();
    EXPECT_EQ(cppgram::utf16_length(t.text), 5u);
}

TEST(RichMessageBuilder, BuildRejectsAnEmptyBuilder) {
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().build()), RichMessageError);
}

TEST(RichMessageBuilder, MessageLimitIsEnforcedInUtf16Units) {
    // 2048 emoji = 4096 UTF-16 units: exactly the message limit. One more unit is over.
    EXPECT_NO_THROW(static_cast<void>(RichMessageBuilder().text(repeat(kGrin, 2048)).build()));
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().text(repeat(kGrin, 2048) + "a").build()), RichMessageError);
}

TEST(RichMessageBuilder, CaptionLimitIsOneKilobyteOfUtf16) {
    EXPECT_NO_THROW(static_cast<void>(RichMessageBuilder().text(repeat(kGrin, 512)).build_caption())); // 1024 units
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().text(repeat(kGrin, 512) + "a").build_caption()),
                 RichMessageError);
}

TEST(RichMessageBuilder, RejectsUrlsWithoutAHttpOrTgScheme) {
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().link("x", "javascript:alert(1)").build()), RichMessageError);
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().link("x", "example.com").build()), RichMessageError);
    EXPECT_NO_THROW(static_cast<void>(RichMessageBuilder().link("x", "tg://user?id=1").build()));
    EXPECT_NO_THROW(static_cast<void>(RichMessageBuilder().link("x", "http://example.com").build()));
}

TEST(RichMessageBuilder, RejectsNonPositiveMentionAndEmojiIds) {
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().mention("x", 0).build()), RichMessageError);
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().mention("x", -1).build()), RichMessageError);
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().custom_emoji("x", 0).build()), RichMessageError);
}

TEST(RichMessageBuilder, RejectsPreLanguageWithSpaces) {
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().pre("x", "c pp").build()), RichMessageError);
    EXPECT_THROW(static_cast<void>(RichMessageBuilder().pre("x", "c\n").build()), RichMessageError);
    EXPECT_NO_THROW(static_cast<void>(RichMessageBuilder().pre("x", "c++").build()));
}

TEST(ValidateFormattedText, RejectsInvalidUtf8) {
    FormattedText t;
    t.text = std::string("ok\xC3", 3); // truncated two-byte sequence
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);

    t.text = "\xED\xA0\x80"; // encoded surrogate U+D800
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);

    t.text = "\xC0\xAF"; // overlong '/'
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);

    t.text = "\xF4\x90\x80\x80"; // above U+10FFFF
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);
}

TEST(ValidateFormattedText, RejectsEntityRangesOutsideTheText) {
    FormattedText t;
    t.text = "abc";
    t.entities.push_back(entity(TextEntity::Kind::Bold, 2, 2)); // runs one unit past the end
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);

    t.entities = { entity(TextEntity::Kind::Bold, -1, 1) };
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);

    t.entities = { entity(TextEntity::Kind::Bold, 0, 0) };
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);
}

TEST(ValidateFormattedText, RejectsEntitiesInsideCodeOrPre) {
    FormattedText t;
    t.text = "code";
    t.entities = { entity(TextEntity::Kind::Code, 0, 4), entity(TextEntity::Kind::Bold, 1, 2) };
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);

    t.entities = { entity(TextEntity::Kind::Pre, 0, 4), entity(TextEntity::Kind::Italic, 0, 4) };
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);
}

TEST(ValidateFormattedText, AcceptsEntitiesNextToCodeWithoutOverlap) {
    FormattedText t;
    t.text = "ab cd";
    t.entities = { entity(TextEntity::Kind::Code, 0, 2), entity(TextEntity::Kind::Bold, 3, 2) };
    EXPECT_NO_THROW(validate_formatted_text(t));
}

TEST(ValidateFormattedText, RejectsEmptyTextAndTextOverLimit) {
    FormattedText t;
    EXPECT_THROW(validate_formatted_text(t), RichMessageError);
    t.text = repeat("a", 11);
    EXPECT_THROW(validate_formatted_text(t, 10), RichMessageError);
    EXPECT_NO_THROW(validate_formatted_text(t, 11));
}
