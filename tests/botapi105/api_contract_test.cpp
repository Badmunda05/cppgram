// SPDX-License-Identifier: MIT
// Regression tests for CppGram Bot API public contracts.

#include <gtest/gtest.h>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "cppgram/botapi105/botapi105.h"
#include "cppgram/botapi105/codec.h"
#include "cppgram/botapi105/poll.h"
#include "cppgram/botapi105/validate.h"
#include "fake_transport.h"

namespace {

namespace api = cppgram::botapi105;

class ApiContract : public testing::Test {
protected:
    std::shared_ptr<cppgram::testing::FakeTransport> wire =
        std::make_shared<cppgram::testing::FakeTransport>();

    api::ClientConfig config() const {
        api::ClientConfig settings;
        settings.token = "987:contract_test";
        return settings;
    }

    api::Update callback_update() {
        api::json payload = {
            {"update_id", 84},
            {"callback_query", {
                {"id", "event-84"},
                {"from", {
                    {"id", 42},
                    {"is_bot", false},
                    {"first_name", "Tester"}
                }},
                {"chat_instance", "room"},
                {"data", "accept"}
            }}
        };
        return api::decode<api::Update>(payload);
    }

    std::shared_ptr<api::InlineKeyboardButton>
    button(std::string value = "accept") {
        auto result =
            std::make_shared<api::InlineKeyboardButton>();
        result->text = "Continue";
        result->callback_data = value;
        return result;
    }
};

TEST_F(ApiContract, MethodEndpointIncludesConfiguredCredentials) {
    wire->responses.push_back(
        {200, R"({"ok":true,"result":true})"});

    api::Client client(config(), wire);
    EXPECT_EQ(client.call("deleteWebhook", api::json::object(), {}), true);

    ASSERT_EQ(wire->requests.size(), 1u);
    EXPECT_EQ(wire->requests.front().url,
        "https://api.telegram.org/bot987:contract_test/deleteWebhook");
}

TEST_F(ApiContract, DownloadUsesFileEndpoint) {
    api::Client client(config(), wire);

    client.download("documents/report.pdf", "local.pdf");

    ASSERT_EQ(wire->downloads.size(), 1u);
    EXPECT_EQ(wire->downloads.front(),
        "https://api.telegram.org/file/bot987:contract_test/"
        "documents/report.pdf -> local.pdf");
}

TEST_F(ApiContract, CancellationPreventsNextPoll) {
    api::Client client(config(), wire);

    wire->responses.push_back(
        {200, R"({"ok":true,"result":[]})"});

    wire->after_send = [&] {
        client.request_stop();
    };

    api::PollingOptions settings;
    settings.offset = 75;

    api::Poller polling(client, settings);

    polling.run(
        [](const api::Update&) {
            ADD_FAILURE() << "Empty batch delivered an update";
        },
        [](const std::string&) {}
    );

    EXPECT_TRUE(client.stop_requested());
    EXPECT_EQ(polling.next_offset(), 75);
    EXPECT_EQ(wire->requests.size(), 1u);
}

TEST_F(ApiContract, RepeatedStartDoesNotReinitializeBot) {
    wire->responses.push_back({
        200,
        R"({"ok":true,"result":{
            "id":42,
            "is_bot":true,
            "first_name":"Contract",
            "username":"contract_bot",
            "can_join_groups":true,
            "can_read_all_group_messages":false,
            "supports_guest_queries":false,
            "supports_inline_queries":false,
            "needs_inline_query_location":false,
            "can_connect_to_business":false,
            "has_main_web_app":false,
            "has_topics_enabled":false,
            "allows_users_to_create_topics":false,
            "has_topic_sidebar":false,
            "can_manage_bots":false,
            "supports_join_request_queries":false
        }})"
    });

    api::BotOptions settings;
    settings.client = config();

    api::Bot bot(settings, wire);

    bot.start_polling();
    bot.start_polling();

    EXPECT_TRUE(bot.running());

    bot.stop();

    EXPECT_FALSE(bot.running());
    EXPECT_EQ(bot.username(), "contract_bot");

    const auto count = std::count_if(
        wire->requests.begin(),
        wire->requests.end(),
        [](const auto& request) {
            return request.url.ends_with("/getMe");
        });

    EXPECT_EQ(count, 1);
}

TEST_F(ApiContract, CallbackSubscribersPreserveOrder) {
    api::Client client(config(), wire);
    api::Dispatcher router;
    std::string sequence;

    for (char marker : {'A', 'B', 'C'}) {
        router.on_callback_query(
            [&, marker](api::Client&, const api::CallbackQuery&) {
                sequence += marker;
            });
    }

    router.dispatch(client, callback_update());

    EXPECT_EQ(sequence, "ABC");
}

TEST_F(ApiContract, CallbackFailureIsIsolated) {
    api::Client client(config(), wire);
    api::Dispatcher router;

    unsigned successful = 0;
    unsigned failures = 0;

    router.on_callback_query(
        [](api::Client&, const api::CallbackQuery&) {
            throw std::runtime_error("subscriber failure");
        });

    router.on_error([&](const std::exception& error) {
        ++failures;
        EXPECT_STREQ(error.what(), "subscriber failure");
    });

    router.on_callback_query(
        [&](api::Client&, const api::CallbackQuery&) {
            ++successful;
        });

    EXPECT_NO_THROW(router.dispatch(client, callback_update()));
    EXPECT_EQ(successful, 1u);
    EXPECT_EQ(failures, 1u);
}

TEST_F(ApiContract, OrdinaryMessageDoesNotTriggerCallback) {
    api::Client client(config(), wire);
    api::Dispatcher router;

    router.on_callback_query(
        [](api::Client&, const api::CallbackQuery&) {
            ADD_FAILURE() << "Unexpected callback";
        });

    auto event = api::decode<api::Update>(
        api::json::parse(R"({
            "update_id":55,
            "message":{
                "message_id":9,
                "date":1,
                "chat":{"id":42,"type":"private"},
                "text":"hello"
            }
        })"));

    EXPECT_NO_THROW(router.dispatch(client, event));
}

TEST_F(ApiContract, KeyboardRejectsConflictingActions) {
    using Button = api::InlineKeyboardButton;

    std::vector<std::shared_ptr<Button>> invalid;

    auto url = button();
    url->url = "https://example.com";
    invalid.push_back(url);

    auto query = button();
    query->switch_inline_query = "search";
    invalid.push_back(query);

    auto disabled = button();
    disabled->disabled = std::make_shared<api::DisabledButton>();
    invalid.push_back(disabled);

    auto payment = std::make_shared<Button>();
    payment->text = "Payment";
    payment->url = "https://example.com";
    payment->pay = true;
    invalid.push_back(payment);

    for (const auto& candidate : invalid) {
        api::InlineKeyboardMarkup keyboard;
        keyboard.inline_keyboard = {{candidate}};
        EXPECT_THROW(
            api::validate_inline_keyboard(keyboard),
            api::ValidationError);
    }
}

TEST_F(ApiContract, KeyboardDiagnosticIdentifiesInvalidPosition) {
    api::InlineKeyboardMarkup keyboard;
    keyboard.inline_keyboard = {
        {button(), button()},
        {button(), nullptr}
    };

    try {
        api::validate_inline_keyboard(keyboard);
        FAIL() << "Invalid button was accepted";
    } catch (const api::ValidationError& error) {
        EXPECT_NE(
            std::string(error.what()).find("row 2, column 2"),
            std::string::npos);
    }
}

TEST_F(ApiContract, EmptyKeyboardShapesAreSupported) {
    for (unsigned rows : {0u, 1u, 3u}) {
        api::InlineKeyboardMarkup keyboard;
        keyboard.inline_keyboard.resize(rows);
        EXPECT_NO_THROW(api::validate_inline_keyboard(keyboard));
    }
}

TEST_F(ApiContract, KeyboardAcceptsMultipleValidRows) {
    api::InlineKeyboardMarkup keyboard;

    for (int row = 0; row < 4; ++row) {
        keyboard.inline_keyboard.push_back({
            button(std::to_string(row * 2)),
            button(std::to_string(row * 2 + 1))
        });
    }

    EXPECT_NO_THROW(api::validate_inline_keyboard(keyboard));
}

TEST_F(ApiContract, EmptyKeyboardHasExplicitJsonArray) {
    api::WriteContext context;

    auto document = api::encode(
        api::InlineKeyboardMarkup{}, context);

    ASSERT_TRUE(document.contains("inline_keyboard"));
    EXPECT_EQ(document.at("inline_keyboard"), api::json::array());
}

TEST_F(ApiContract, CallbackRequiredFieldsCannotBeOmitted) {
    auto complete = api::json{
        {"id", "callback"},
        {"from", {
            {"id", 42},
            {"is_bot", false},
            {"first_name", "Tester"}
        }},
        {"chat_instance", "room"}
    };

    EXPECT_NO_THROW(api::decode<api::CallbackQuery>(complete));

    for (const char* field : {"id", "from", "chat_instance"}) {
        auto incomplete = complete;
        incomplete.erase(field);
        EXPECT_ANY_THROW(
            api::decode<api::CallbackQuery>(incomplete));
    }
}

TEST_F(ApiContract, ArrayDecoderRejectsJsonObject) {
    using Updates = std::vector<std::shared_ptr<api::Update>>;

    auto wrong = api::json{{"update_id", 1}};

    EXPECT_THROW(
        api::decode<Updates>(wrong),
        api::ParseError);

    EXPECT_TRUE(
        api::decode<Updates>(api::json::array()).empty());
}

TEST_F(ApiContract, OptionalStringDistinguishesNullAndValue) {
    using Value = std::optional<std::string>;

    EXPECT_EQ(
        api::decode<Value>(api::json(nullptr)),
        std::nullopt);

    EXPECT_EQ(
        api::decode<Value>(api::json("present")),
        Value("present"));
}

TEST_F(ApiContract, IntegerDecoderDoesNotCoerceStrings) {
    EXPECT_THROW(
        api::decode<std::int64_t>(api::json("123")),
        api::ParseError);

    EXPECT_EQ(
        api::decode<std::int64_t>(api::json(123)),
        123);
}

TEST_F(ApiContract, ExistingFileIdentifierIsPreserved) {
    const std::string identifier = "telegram_file_reference";
    auto file = api::InputFile::from_id(identifier);

    EXPECT_EQ(file.file_id, identifier);
}

} // namespace
