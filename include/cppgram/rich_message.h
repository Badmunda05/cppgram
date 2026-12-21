#pragma once

/**
 * @file rich_message.h
 * @brief Builds formatted text (UTF-8 text plus entities) with validated Telegram entity ranges.
 *
 * Offsets and lengths are in UTF-16 code units, as Telegram counts them. The builder computes them from the text it was
 * given. Each call adds one run of text. Runs never overlap, so entity ranges cannot be malformed by construction.
 *
 * Nesting: the style flags of one styled() run combine (bold | italic gives two overlapping entities over the same range).
 * Links, mentions, custom emoji, blockquotes, code and pre runs take no style flags, and code and pre runs contain no
 * other entities. Telegram rejects entities inside code and pre.
 *
 * Send the result with Client::send_formatted, or pass it to a caption that accepts entities.
 */

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "cppgram/parser.h"

namespace cppgram {

/// Thrown for text or entities Telegram would reject. The message names the failed rule.
class RichMessageError : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};

/// Telegram limits, in UTF-16 code units.
inline constexpr std::size_t kMessageTextLimit = 4096;
inline constexpr std::size_t kCaptionLimit = 1024;

/**
 * Checks formatted text before it is sent: valid UTF-8, non-empty, at most `limit` UTF-16 units, every entity with a
 * positive length inside the text, URLs for text links that start with http://, https:// or tg://, positive user and
 * document ids, and no entity inside a code or pre range. Throws RichMessageError on the first failure.
 */
void validate_formatted_text(const FormattedText& text, std::size_t limit = kMessageTextLimit);

class RichMessageBuilder {
public:
    /// Style flags for styled(). Combine with |.
    enum Style : std::uint8_t {
        kPlain = 0,
        kBold = 1 << 0,
        kItalic = 1 << 1,
        kUnderline = 1 << 2,
        kStrike = 1 << 3,
        kSpoiler = 1 << 4,
    };

    /// Plain text. An empty string adds nothing.
    RichMessageBuilder& text(std::string_view s);
    /// Text with any combination of Style flags. kPlain adds plain text.
    RichMessageBuilder& styled(std::string_view s, std::uint8_t styles);
    RichMessageBuilder& bold(std::string_view s) {
        return styled(s, kBold);
    }
    RichMessageBuilder& italic(std::string_view s) {
        return styled(s, kItalic);
    }
    RichMessageBuilder& underline(std::string_view s) {
        return styled(s, kUnderline);
    }
    RichMessageBuilder& strike(std::string_view s) {
        return styled(s, kStrike);
    }
    RichMessageBuilder& spoiler(std::string_view s) {
        return styled(s, kSpoiler);
    }
    /// Inline code. Contains no other entities.
    RichMessageBuilder& code(std::string_view s);
    /// Preformatted block. language is optional and must have no whitespace or control characters.
    RichMessageBuilder& pre(std::string_view s, std::string_view language = {});
    /// Text link. url must start with http://, https:// or tg://.
    RichMessageBuilder& link(std::string_view s, std::string_view url);
    /// Mention of a user without a username. user_id must be positive.
    RichMessageBuilder& mention(std::string_view s, std::int64_t user_id);
    /// Custom emoji. alt is the text shown to clients that cannot draw it. document_id must be positive.
    RichMessageBuilder& custom_emoji(std::string_view alt, std::int64_t document_id);
    /// Block quotation. expandable makes it a collapsed quote.
    RichMessageBuilder& blockquote(std::string_view s, bool expandable = false);

    /// True when no text has been added.
    [[nodiscard]] bool empty() const noexcept {
        return runs_.empty();
    }
    /// The text length in UTF-16 code units, as the built text will count it.
    [[nodiscard]] std::size_t utf16_length() const;

    /// Builds the formatted text. Throws RichMessageError when the result is empty, too long for `limit`, or invalid.
    [[nodiscard]] FormattedText build(std::size_t limit = kMessageTextLimit) const;
    /// Same as build(kCaptionLimit).
    [[nodiscard]] FormattedText build_caption() const {
        return build(kCaptionLimit);
    }

private:
    enum class RunKind : std::uint8_t {
        Text,
        Code,
        Pre,
        Link,
        Mention,
        CustomEmoji,
        Blockquote,
        ExpandableBlockquote,
    };
    struct Run {
        RunKind kind = RunKind::Text;
        std::uint8_t styles = kPlain;
        std::string text;
        std::string url; // Link
        std::string language; // Pre
        std::int64_t id = 0; // Mention: user id. CustomEmoji: document id.
    };
    std::vector<Run> runs_;
};

} // namespace cppgram
