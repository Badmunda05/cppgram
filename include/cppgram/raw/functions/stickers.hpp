// SPDX-License-Identifier: MIT
// CppGram raw API — stickers namespace functions.
//
// Auto-generated section: using-declarations for every stickers_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::stickers.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/stickers.hpp>
//   cppgram::raw::stickers::stickers_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::stickers;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::stickers {
    using ::cppgram::mtproto::tl::functions::stickers_addStickerToSet;
    using ::cppgram::mtproto::tl::functions::stickers_changeSticker;
    using ::cppgram::mtproto::tl::functions::stickers_changeStickerPosition;
    using ::cppgram::mtproto::tl::functions::stickers_checkShortName;
    using ::cppgram::mtproto::tl::functions::stickers_createStickerSet;
    using ::cppgram::mtproto::tl::functions::stickers_deleteStickerSet;
    using ::cppgram::mtproto::tl::functions::stickers_removeStickerFromSet;
    using ::cppgram::mtproto::tl::functions::stickers_renameStickerSet;
    using ::cppgram::mtproto::tl::functions::stickers_replaceSticker;
    using ::cppgram::mtproto::tl::functions::stickers_setStickerSetThumb;
    using ::cppgram::mtproto::tl::functions::stickers_suggestShortName;

} // namespace cppgram::raw::stickers
