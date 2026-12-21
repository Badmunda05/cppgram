// Builds a caption with entities and prints what would be sent. Captions of media messages do not take entities yet
// (see docs/RICH_MESSAGES.md), so this example does not send. It shows the validated text and entity ranges.
//
// Usage: rich_message_caption
#include <iostream>

#include "cppgram/rich_message.h"

int main() {
    try {
        // The emoji is two UTF-16 units and the space is one, so the bold range starts at offset 3.
        const cppgram::FormattedText caption = cppgram::RichMessageBuilder()
                                                   .text("\xF0\x9F\x98\x80 ")
                                                   .bold("Sunset")
                                                   .text(" at the pier")
                                                   .build_caption();
        std::cout << "caption: " << caption.text << "\n";
        for (const auto& e : caption.entities) {
            const char* name = e.kind == cppgram::TextEntity::Kind::Bold ? "bold" : "other";
            std::cout << "entity " << name << " offset=" << e.offset << " length=" << e.length << "\n";
        }
    } catch (const cppgram::RichMessageError& e) {
        std::cerr << "invalid caption: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
