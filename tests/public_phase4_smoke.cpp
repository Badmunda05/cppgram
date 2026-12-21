#include "cppgram/mtproto/public_media.h"
#include "cppgram/mtproto/public_updates.h"
#include "cppgram/mtproto/public_dc.h"
#include <iostream>
#include <sstream>
#include <type_traits>

using namespace cppgram::mtproto;
namespace api = public_api;
namespace fn = tl::functions;
namespace ty = tl::types;
void check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
template<class F> void rejects(F f) {
    bool failed = false;
    try { f(); } catch (const std::exception&) { failed = true; }
    check(failed, "expected failure");
}

struct Fake {
    int parts = 0, calls = 0, downloads = 0;
    bool fail_part = false, short_download = false, cdn = false;
    std::string redirect;
    std::uint64_t size = 0;
    bool big = false;
    template<class R> typename R::Result call(const R& r) {
        ++calls;
        if (!redirect.empty()) throw RpcError(303, redirect);
        if constexpr (std::is_same_v<R, fn::upload_saveFilePart> || std::is_same_v<R, fn::upload_saveBigFilePart>) {
            check(r.file_id == 12 && r.file_part == parts, "upload ID or index");
            check(r.bytes.size() == std::min(size - static_cast<std::uint64_t>(parts)*api::upload_part_size,
                api::upload_part_size), "upload chunk size");
            check(r.bytes.front() == 'x', "upload data");
            if constexpr (std::is_same_v<R, fn::upload_saveBigFilePart>) {
                check(big && r.file_total_parts == api::plan_upload(size).parts, "big upload count");
            } else check(!big, "small upload");
            ++parts;
            return !fail_part;
        } else if constexpr (std::is_same_v<R, fn::upload_getFile>) {
            check(r.location && r.offset == static_cast<std::int64_t>(downloads)*api::upload_part_size &&
                  r.limit == api::upload_part_size && !r.cdn_supported, "download params");
            ++downloads;
            if (cdn) return tl::upload_File{ty::upload_fileCdnRedirect{}};
            ty::upload_file file;
            auto len = std::min(size - static_cast<std::uint64_t>(r.offset),api::upload_part_size);
            file.bytes.assign(len - (short_download ? 1 : 0), 'y');
            return tl::upload_File{std::move(file)};
        } else if constexpr (std::is_same_v<R, fn::messages_sendMedia>) {
            check(r.peer && r.media && r.random_id == 88 && r.message == "caption", "send media");
        } else if constexpr (std::is_same_v<R, fn::auth_exportAuthorization>) {
            check(r.dc_id == 4, "auth target DC");
            ty::auth_exportedAuthorization e; e.id = 88; e.bytes = {1,2};
            return tl::auth_ExportedAuthorization{std::move(e)};
        } else if constexpr (std::is_same_v<R, fn::auth_importAuthorization>) {
            check(r.id == 88 && r.bytes == Bytes{1,2}, "auth import params");
        } else if constexpr (std::is_same_v<R, fn::updates_getState>) {
            ty::updates_state s; s.pts = 8; s.qts = 2; s.date = 100; s.seq = 3;
            return tl::updates_State{std::move(s)};
        } else if constexpr (std::is_same_v<R, fn::updates_getDifference>) {
            check(r.pts == 8 && r.qts == 2 && r.date == 100, "difference params");
            ty::updates_differenceEmpty d; d.date = 101; d.seq = 4;
            return tl::updates_Difference{std::move(d)};
        }
        return typename R::Result{};
    }
};

int main() {
    // Check upload boundaries (no real crypto in this test: a digest callback verifies input).
    rejects([] { api::plan_upload(0); });
    rejects([] { api::plan_upload(api::upload_part_size*api::max_upload_parts + 1); });
    check(!api::plan_upload(api::small_file_limit).big, "small limit");
    check(api::plan_upload(api::small_file_limit + 1).big, "big limit");
    Fake s;
    s.size = api::upload_part_size + 3;
    std::istringstream in(std::string(s.size, 'x'));
    auto fixture_digest = [&](const Bytes& bytes) {
        check(bytes.size() == s.size && bytes.back() == 'x', "digest input");
        return Bytes(16, 0xab);
    };
    auto file = api::upload_file(s, in, s.size, "sample.bin", 12, fixture_digest);
    const auto& f = std::get<ty::inputFile>(file->value);
    check(s.parts == 2 && f.parts == 2 && f.md5_checksum == std::string("abababababababababababababababab"), "small upload output");
    auto doc = api::uploaded_document(file, "sample.bin", "application/octet-stream");
    check(std::get<ty::inputMediaUploadedDocument>(doc->value).attributes.size() == 1, "filename attribute");
    api::send_media(s, api::self(), doc, "caption", 88);
    Fake big; big.big = true; big.size = api::small_file_limit+1;
    std::istringstream large(std::string(big.size, 'x'));
    auto big_file = api::upload_file(big, large, big.size, "big.bin", 12, [&](const Bytes&) {
        throw std::runtime_error("big upload used MD5");
        return Bytes{};
    });
    check(std::get<ty::inputFileBig>(big_file->value).parts == 21 && big.parts == 21, "big file parts");
    Fake failed; failed.size=3; failed.fail_part=true;
    std::istringstream bad("xxx");
    rejects([&] { api::upload_file(failed,bad,3,"bad",12,fixture_digest); });
    std::istringstream trunc("x");
    rejects([&] { api::upload_file(failed,trunc,3,"bad",12,fixture_digest); });

    auto location = api::document_location(42, 17, {1,2});
    std::ostringstream out;
    api::download_file(s, location, s.size, out);
    check(s.downloads == 2 && out.str() == std::string(s.size,'y'), "download bytes");
    Fake short_dc; short_dc.size=3; short_dc.short_download=true;
    rejects([&] { api::download_file(short_dc, location, 3, out); });
    Fake cdn; cdn.cdn=true; cdn.size=3;
    rejects([&] { api::download_file(cdn, location, 3, out); });
    Fake first, next;
    first.redirect = "FILE_MIGRATE_4";
    int resolved=0;
    auto resolver = [&](Fake& previous, int dc, api::Migration m)->Fake& {
        check(&previous == &first && dc==2 && m.dc_id==4 && m.kind==api::MigrationKind::file,"migration routing");
        ++resolved; return next;
    };
    api::call_migrating(first,2,fn::help_getConfig{},resolver);
    check(resolved==1 && first.calls==1 && next.calls==1,"migration retry");
    next.redirect = "FILE_MIGRATE_2";
    rejects([&] { api::call_migrating(first,2,fn::help_getConfig{},resolver); });
    int before = resolved;
    first.redirect = "FILE_MIGRATE_4junk";
    rejects([&] { api::call_migrating(first,2,fn::help_getConfig{},resolver); });
    check(resolved==before,"malformed redirect accepted");
    check(!api::migration_from_error(RpcError(400,"FILE_MIGRATE_4")), "non-303 accepted");
    Fake source,target;
    api::transfer_authorization(source,target,4);
    check(source.calls==1 && target.calls==1,"authorization transfer");
    auto cursor=api::get_update_cursor(s);
    auto diff=api::get_difference(s,cursor);
    auto updated=api::next_cursor(cursor,diff);
    check(updated && updated->pts==8 && updated->date==101 && updated->seq==4,"difference empty cursor");
    ty::updates_differenceSlice slice;
    ty::updates_state inter; inter.pts=9; inter.date=102;
    slice.intermediate_state=api::box<tl::updates_State>(inter);
    check(api::next_cursor(cursor,tl::updates_Difference{slice})->pts==9,"slice cursor");
    check(!api::next_cursor(cursor,tl::updates_Difference{ty::updates_differenceTooLong{}}),"TooLong accepted");
    rejects([&] { api::next_cursor(cursor,tl::updates_Difference{ty::updates_difference{}}); });
    std::cout << "Phase 4 media, DC redirects, auth transfer and update cursor tests passed\n";
}
