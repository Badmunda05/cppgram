// RichMessageBuilder and the formatted-text validator. Offsets come from utf16_length, the same counter the parser uses.
#include "cppgram/rich_message.h"

#include <algorithm>
#include <cstdint>
#include <string>

namespace cppgram {
namespace {

// Strict UTF-8 (RFC 3629): no overlong forms, no surrogates, nothing above U+10FFFF.
bool valid_utf8(std::string_view s) {
    std::size_t i = 0;
    const std::size_t n = s.size();
    while (i < n) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            ++i;
            continue;
        }
        std::size_t extra = 0;
        std::uint32_t cp = 0;
        std::uint32_t min = 0;
        if (c >= 0xC2 && c <= 0xDF) {
            extra = 1;
            cp = c & 0x1F;
            min = 0x80;
        } else if (c >= 0xE0 && c <= 0xEF) {
            extra = 2;
            cp = c & 0x0F;
            min = 0x800;
        } else if (c >= 0xF0 && c <= 0xF4) {
            extra = 3;
            cp = c & 0x07;
            min = 0x10000;
        } else {
            return false;
        }
        if (i + extra >= n)
            return false; // truncated sequence
        for (std::size_t k = 1; k <= extra; ++k) {
            const auto cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80)
                return false;
            cp = (cp << 6) | (cc & 0x3F);
        }
        if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
            return false;
        i += extra + 1;
    }
    return true;
}

bool url_allowed(const std::string& url) {
    return url.rfind("https://", 0) == 0 || url.rfind("http://", 0) == 0 || url.rfind("tg://", 0) == 0;
}

bool language_allowed(const std::string& language) {
    for (const char c : language) {
        if (static_cast<unsigned char>(c) <= 0x20 || c == 0x7F)
            return false;
    }
    return true;
}

} // namespace

void validate_formatted_text(const FormattedText& text, std::size_t limit) {
    if (text.text.empty())
        throw RichMessageError("text is empty");
    if (!valid_utf8(text.text))
        throw RichMessageError("text is not valid UTF-8");
    const std::size_t units = utf16_length(text.text);
    if (units > limit) {
        throw RichMessageError("text is " + std::to_string(units) + " UTF-16 units; the limit is "
                               + std::to_string(limit));
    }
    const auto total = static_cast<std::int64_t>(units);
    for (const auto& e : text.entities) {
        if (e.length <= 0)
            throw RichMessageError("entity length must be positive");
        if (e.offset < 0)
            throw RichMessageError("entity offset must not be negative");
        if (static_cast<std::int64_t>(e.offset) + e.length > total) {
            throw RichMessageError("entity range is outside the text");
        }
        switch (e.kind) {
        case TextEntity::Kind::TextUrl:
            if (!url_allowed(e.url))
                throw RichMessageError("text link URL must start with http://, https:// or tg://");
            break;
        case TextEntity::Kind::MentionName:
            if (e.user_id <= 0)
                throw RichMessageError("mention user id must be positive");
            break;
        case TextEntity::Kind::CustomEmoji:
            if (e.document_id <= 0)
                throw RichMessageError("custom emoji document id must be positive");
            break;
        case TextEntity::Kind::Pre:
            if (!language_allowed(e.language))
                throw RichMessageError("pre language must not contain spaces or control characters");
            break;
        default:
            break;
        }
    }
    // Code and pre ranges take no other entity. Check every pair that touches one.
    for (const auto& outer : text.entities) {
        if (outer.kind != TextEntity::Kind::Code && outer.kind != TextEntity::Kind::Pre)
            continue;
        const std::int64_t o_begin = outer.offset;
        const std::int64_t o_end = static_cast<std::int64_t>(outer.offset) + outer.length;
        for (const auto& inner : text.entities) {
            if (&inner == &outer)
                continue;
            const std::int64_t i_begin = inner.offset;
            const std::int64_t i_end = static_cast<std::int64_t>(inner.offset) + inner.length;
            if (i_begin < o_end && o_begin < i_end) {
                throw RichMessageError("code and pre entities must not contain or overlap other entities");
            }
        }
    }
}

RichMessageBuilder& RichMessageBuilder::text(std::string_view s) {
    return styled(s, kPlain);
}

RichMessageBuilder& RichMessageBuilder::styled(std::string_view s, std::uint8_t styles) {
    if (s.empty())
        return *this;
    Run r;
    r.kind = RunKind::Text;
    r.styles = styles;
    r.text = std::string(s);
    runs_.push_back(std::move(r));
    return *this;
}

RichMessageBuilder& RichMessageBuilder::code(std::string_view s) {
    if (s.empty())
        return *this;
    Run r;
    r.kind = RunKind::Code;
    r.text = std::string(s);
    runs_.push_back(std::move(r));
    return *this;
}

RichMessageBuilder& RichMessageBuilder::pre(std::string_view s, std::string_view language) {
    if (s.empty())
        return *this;
    Run r;
    r.kind = RunKind::Pre;
    r.text = std::string(s);
    r.language = std::string(language);
    runs_.push_back(std::move(r));
    return *this;
}

RichMessageBuilder& RichMessageBuilder::link(std::string_view s, std::string_view url) {
    if (s.empty())
        return *this;
    Run r;
    r.kind = RunKind::Link;
    r.text = std::string(s);
    r.url = std::string(url);
    runs_.push_back(std::move(r));
    return *this;
}

RichMessageBuilder& RichMessageBuilder::mention(std::string_view s, std::int64_t user_id) {
    if (s.empty())
        return *this;
    Run r;
    r.kind = RunKind::Mention;
    r.text = std::string(s);
    r.id = user_id;
    runs_.push_back(std::move(r));
    return *this;
}

RichMessageBuilder& RichMessageBuilder::custom_emoji(std::string_view alt, std::int64_t document_id) {
    if (alt.empty())
        return *this;
    Run r;
    r.kind = RunKind::CustomEmoji;
    r.text = std::string(alt);
    r.id = document_id;
    runs_.push_back(std::move(r));
    return *this;
}

RichMessageBuilder& RichMessageBuilder::blockquote(std::string_view s, bool expandable) {
    if (s.empty())
        return *this;
    Run r;
    r.kind = expandable ? RunKind::ExpandableBlockquote : RunKind::Blockquote;
    r.text = std::string(s);
    runs_.push_back(std::move(r));
    return *this;
}

std::size_t RichMessageBuilder::utf16_length() const {
    std::size_t total = 0;
    for (const auto& r : runs_)
        total += cppgram::utf16_length(r.text);
    return total;
}

FormattedText RichMessageBuilder::build(std::size_t limit) const {
    FormattedText out;
    std::int64_t offset = 0;
    for (const auto& r : runs_) {
        const auto length = static_cast<std::int64_t>(cppgram::utf16_length(r.text));
        const auto start = static_cast<std::int32_t>(offset);
        const auto len = static_cast<std::int32_t>(length);
        out.text += r.text;
        const auto add = [&](TextEntity::Kind kind) {
            TextEntity e;
            e.kind = kind;
            e.offset = start;
            e.length = len;
            out.entities.push_back(std::move(e));
        };
        switch (r.kind) {
        case RunKind::Text:
            if (r.styles & kBold)
                add(TextEntity::Kind::Bold);
            if (r.styles & kItalic)
                add(TextEntity::Kind::Italic);
            if (r.styles & kUnderline)
                add(TextEntity::Kind::Underline);
            if (r.styles & kStrike)
                add(TextEntity::Kind::Strike);
            if (r.styles & kSpoiler)
                add(TextEntity::Kind::Spoiler);
            break;
        case RunKind::Code:
            add(TextEntity::Kind::Code);
            break;
        case RunKind::Pre: {
            add(TextEntity::Kind::Pre);
            out.entities.back().language = r.language;
            break;
        }
        case RunKind::Link: {
            add(TextEntity::Kind::TextUrl);
            out.entities.back().url = r.url;
            break;
        }
        case RunKind::Mention: {
            add(TextEntity::Kind::MentionName);
            out.entities.back().user_id = r.id;
            break;
        }
        case RunKind::CustomEmoji: {
            add(TextEntity::Kind::CustomEmoji);
            out.entities.back().document_id = r.id;
            break;
        }
        case RunKind::Blockquote:
            add(TextEntity::Kind::Blockquote);
            break;
        case RunKind::ExpandableBlockquote:
            add(TextEntity::Kind::ExpandableBlockquote);
            break;
        }
        offset += length;
    }
    if (out.text.empty())
        throw RichMessageError("the builder has no text");
    validate_formatted_text(out, limit);
    std::stable_sort(out.entities.begin(), out.entities.end(), [](const TextEntity& a, const TextEntity& b) {
        if (a.offset != b.offset)
            return a.offset < b.offset;
        return a.length > b.length; // longer first, so an enclosing entity precedes the ones it contains
    });
    return out;
}

} // namespace cppgram
