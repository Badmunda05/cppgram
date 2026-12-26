// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>
#include "cppgram/account_manager.hpp"
#include "cppgram/mtproto/session.h"
#include "fake_dc.h"

namespace {
using cppgram::AccountManager;
using cppgram::ClientOptions;
using cppgram::MemorySessionBackend;
using cppgram::testing::FakeDc;

ClientOptions local_options(FakeDc& dc) {
    ClientOptions options;
    options.api_id = 1;
    options.api_hash = "dummy-local-test";
    options.dc_ip = "127.0.0.1";
    options.dc_port = dc.port();
    options.dc_id = 2;
    options.server_keys = {dc.public_key()};
    options.connect_timeout_ms = 2000;
    options.retry.max_attempts = 1;
    options.session_backend = std::make_shared<MemorySessionBackend>();
    return options;
}

TEST(AccountManager, LazyRegistrationAndMissingNames) {
    AccountManager accounts;
    ClientOptions options;
    options.session_backend = std::make_shared<MemorySessionBackend>();
    EXPECT_THROW(accounts.add("", options), std::invalid_argument);
    accounts.add("one", options);
    EXPECT_THROW(accounts.add("one", options), std::invalid_argument);
    EXPECT_THROW(accounts.select("missing"), std::out_of_range);
    EXPECT_THROW(accounts.active(), std::logic_error);
    accounts.disconnect_all();
    ASSERT_EQ(accounts.list().size(), 1u);
    EXPECT_FALSE(accounts.status("one").initialized);
    EXPECT_FALSE(accounts.status("one").auth.has_value());
    EXPECT_FALSE(accounts.remove("missing"));
}

TEST(AccountManager, RejectsReusedStorage) {
    AccountManager accounts;
    ClientOptions options;
    options.session_path = "account-test.session";
    accounts.add("one", options);
    options.session_path = "./account-test.session";
    EXPECT_THROW(accounts.add("alias", options), std::invalid_argument);
    options.session_backend = std::make_shared<MemorySessionBackend>();
    accounts.add("two", options);
    EXPECT_THROW(accounts.add("shared", options), std::invalid_argument);
    EXPECT_TRUE(accounts.remove("two"));
    accounts.add("replacement", options);
    EXPECT_EQ(accounts.size(), 2u);
}

TEST(AccountManager, ClientsCanBeConfiguredBeforeConnecting) {
    AccountManager accounts;
    ClientOptions options;
    options.session_backend = std::make_shared<MemorySessionBackend>();
    accounts.add("work", options);
    auto* work = &accounts.client("work");
    EXPECT_EQ(work, &accounts.client("work"));
    EXPECT_TRUE(accounts.status("work").initialized);
    EXPECT_FALSE(accounts.status("work").connected);
    EXPECT_FALSE(accounts.status("work").active);
    EXPECT_TRUE(accounts.status("work").auth.has_value());
    accounts.unload("work");
    EXPECT_TRUE(accounts.contains("work"));
    EXPECT_FALSE(accounts.status("work").initialized);
}

TEST(AccountManager, IndependentSwitchAndRestore) {
    FakeDc first, second;
    AccountManager accounts;
    auto a = local_options(first);
    auto b = local_options(second);
    accounts.add("one", a);
    accounts.add("two", b);
    auto* original = &accounts.select("one");
    const int handshakes = first.handshakes_started();
    EXPECT_EQ(second.connections_accepted(), 0);
    EXPECT_EQ(&accounts.connect("one"), original);
    EXPECT_EQ(first.connections_accepted(), 1);
    auto* another = &accounts.select("two");
    EXPECT_NE(original, another);
    EXPECT_EQ(&accounts.active(), another);
    EXPECT_TRUE(accounts.status("one").connected);
    EXPECT_FALSE(accounts.status("one").active);
    EXPECT_TRUE(accounts.status("two").active);
    ASSERT_TRUE(a.session_backend->load().has_value());
    ASSERT_TRUE(b.session_backend->load().has_value());
    EXPECT_TRUE(a.session_backend->load()->auth_key != b.session_backend->load()->auth_key);
    accounts.unload("one");
    EXPECT_FALSE(accounts.status("one").initialized);
    EXPECT_TRUE(accounts.active().is_connected());
    accounts.select("one");
    EXPECT_EQ(first.handshakes_started(), handshakes);
    accounts.disconnect("one");
    EXPECT_THROW(accounts.active(), std::logic_error);
    EXPECT_TRUE(accounts.status("two").connected);
    accounts.select("two");
    EXPECT_TRUE(accounts.remove("two"));
    EXPECT_THROW(accounts.active(), std::logic_error);
    EXPECT_TRUE(b.session_backend->load().has_value());
    accounts.connect("one");
    accounts.disconnect_all();
    EXPECT_FALSE(accounts.status("one").connected);
}

TEST(AccountManager, FailedSelectionPreservesActiveClient) {
    FakeDc dc;
    AccountManager accounts;
    accounts.add("good", local_options(dc));
    auto* current = &accounts.select("good");
    auto bad = local_options(dc);
    bad.session_backend->save(cppgram::SessionData{});
    accounts.add("bad", bad);
    EXPECT_THROW(accounts.select("bad"), cppgram::mtproto::SessionCorruptError);
    EXPECT_EQ(&accounts.active(), current);
    EXPECT_TRUE(accounts.status("good").connected);
    EXPECT_FALSE(accounts.status("bad").connected);
    EXPECT_EQ(dc.connections_accepted(), 1);
}
} // namespace
