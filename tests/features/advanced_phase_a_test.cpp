// SPDX-License-Identifier: MIT
// Phase A regression tests: typed RPC error hierarchy and classify_rpc_error().
// Pure offline — no network, no Client.
#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string_view>

#include "cppgram/errors.h"

using namespace cppgram::errors;

// ---------------------------------------------------------------------------
// classify_rpc_error — basic dispatch
// ---------------------------------------------------------------------------

TEST(PhaseA_RpcErrors, FloodWait_ParsesSeconds) {
    auto e = classify_rpc_error(420, "FLOOD_WAIT_42");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::FloodWait);
    auto* fw = dynamic_cast<FloodWaitError*>(e.get());
    ASSERT_NE(fw, nullptr);
    EXPECT_EQ(fw->seconds(), 42);
}

TEST(PhaseA_RpcErrors, FloodWait_LargeSeconds) {
    auto e = classify_rpc_error(420, "FLOOD_WAIT_3600");
    ASSERT_NE(e, nullptr);
    auto* fw = dynamic_cast<FloodWaitError*>(e.get());
    ASSERT_NE(fw, nullptr);
    EXPECT_EQ(fw->seconds(), 3600);
}

TEST(PhaseA_RpcErrors, SlowModeWait) {
    auto e = classify_rpc_error(420, "SLOW_MODE_WAIT_60");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::SlowModeWait);
    auto* sm = dynamic_cast<SlowModeWaitError*>(e.get());
    ASSERT_NE(sm, nullptr);
    EXPECT_EQ(sm->seconds(), 60);
}

TEST(PhaseA_RpcErrors, PeerFlood) {
    auto e = classify_rpc_error(420, "PEER_FLOOD");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::PeerFlood);
}

TEST(PhaseA_RpcErrors, AlreadyParticipant) {
    auto e = classify_rpc_error(400, "ALREADY_PARTICIPANT");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::AlreadyParticipant);
}

TEST(PhaseA_RpcErrors, UserPrivacyRestricted) {
    auto e = classify_rpc_error(403, "USER_PRIVACY_RESTRICTED");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::UserPrivacyRestricted);
}

TEST(PhaseA_RpcErrors, ChatWriteForbidden) {
    auto e = classify_rpc_error(403, "CHAT_WRITE_FORBIDDEN");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::ChatWriteForbidden);
}

TEST(PhaseA_RpcErrors, AdminRequired) {
    auto e = classify_rpc_error(403, "CHAT_ADMIN_REQUIRED");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::AdminRequired);
}

TEST(PhaseA_RpcErrors, AuthKeyUnregistered) {
    auto e = classify_rpc_error(401, "AUTH_KEY_UNREGISTERED");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::AuthKeyUnregistered);
    EXPECT_TRUE(dynamic_cast<AuthKeyUnregisteredError*>(e.get()) != nullptr);
}

TEST(PhaseA_RpcErrors, PasswordRequired) {
    auto e = classify_rpc_error(401, "SESSION_PASSWORD_NEEDED");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::PasswordRequired);
}

TEST(PhaseA_RpcErrors, PhoneCodeInvalid) {
    auto e = classify_rpc_error(400, "PHONE_CODE_INVALID");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::InvalidPhoneCode);
    auto* pc = dynamic_cast<InvalidPhoneCodeError*>(e.get());
    ASSERT_NE(pc, nullptr);
    EXPECT_FALSE(pc->expired);
}

TEST(PhaseA_RpcErrors, PhoneCodeExpired) {
    auto e = classify_rpc_error(400, "PHONE_CODE_EXPIRED");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::InvalidPhoneCode);
    auto* pc = dynamic_cast<InvalidPhoneCodeError*>(e.get());
    ASSERT_NE(pc, nullptr);
    EXPECT_TRUE(pc->expired);
}

TEST(PhaseA_RpcErrors, DcMigration) {
    auto e = classify_rpc_error(303, "NETWORK_MIGRATE_2");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->category(), Category::DcMigration);
    auto* dc = dynamic_cast<DcMigrationError*>(e.get());
    ASSERT_NE(dc, nullptr);
    EXPECT_EQ(dc->dc_id, 2);
}

TEST(PhaseA_RpcErrors, FileMigrate) {
    auto e = classify_rpc_error(303, "FILE_MIGRATE_4");
    ASSERT_NE(e, nullptr);
    EXPECT_TRUE(dynamic_cast<FileMigrateError*>(e.get()) != nullptr);
    auto* fm = dynamic_cast<DcMigrationError*>(e.get());
    ASSERT_NE(fm, nullptr);
    EXPECT_EQ(fm->dc_id, 4);
}

TEST(PhaseA_RpcErrors, PhoneMigrate) {
    auto e = classify_rpc_error(303, "PHONE_MIGRATE_1");
    ASSERT_NE(e, nullptr);
    EXPECT_TRUE(dynamic_cast<PhoneMigrateError*>(e.get()) != nullptr);
}

TEST(PhaseA_RpcErrors, UnrecognisedError_FallsThrough) {
    auto e = classify_rpc_error(400, "UNKNOWN_ERROR_CODE");
    ASSERT_NE(e, nullptr);
    // Should fall through to generic RpcError, not crash.
    EXPECT_EQ(e->code(), 400);
}

// ---------------------------------------------------------------------------
// Category::to_string round-trip
// ---------------------------------------------------------------------------

TEST(PhaseA_RpcErrors, ToStringNotEmpty) {
    // Every new category should have a non-empty to_string().
    std::vector<Category> cats = {
        Category::AlreadyParticipant,
        Category::UserPrivacyRestricted,
        Category::PeerFlood,
        Category::SlowModeWait,
        Category::ChatWriteForbidden,
        Category::AdminRequired,
        Category::AuthKeyUnregistered,
        Category::PasswordRequired,
        Category::InvalidPhoneCode,
        Category::PhoneNumberInvalid,
        Category::UsernameInvalid,
        Category::DcMigration,
        Category::FileMigrate,
        Category::PhoneMigrate,
    };
    for (auto cat : cats) {
        EXPECT_FALSE(to_string(cat).empty()) << "Category " << static_cast<int>(cat);
    }
}
