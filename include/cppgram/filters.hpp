// SPDX-License-Identifier: MIT
// CppGram stable public header — composable update filters.
//
// A Filter<T> wraps a callable predicate. Filters compose
// with operator&& and operator|| (short-circuit) and operator! (negation).
//
// Example:
//   #include <cppgram/filters.hpp>
//   using namespace cppgram::bot::filters;
//
//   auto f = text_contains("hello") && !is_bot_message();
//   if (f(msg)) { … }
#pragma once

#include <functional>
#include <utility>
#include <string>
#include <string_view>

#include "cppgram/types.hpp"

namespace cppgram::bot::filters {

template<typename T>
class Filter {
public:
    using Test = std::function<bool(const T&)>;

    Filter() : test_([](const T&) { return true; }) {}

    template<typename F>
    Filter(F fn) : test_(std::move(fn)) {}

    bool operator()(const T& value) const {
        return test_(value);
    }

    friend Filter operator&&(Filter a, Filter b) {
        return [a = std::move(a), b = std::move(b)](const T& v) {
            return a(v) && b(v);
        };
    }

    friend Filter operator||(Filter a, Filter b) {
        return [a = std::move(a), b = std::move(b)](const T& v) {
            return a(v) || b(v);
        };
    }

    friend Filter operator!(Filter a) {
        return [a = std::move(a)](const T& v) {
            return !a(v);
        };
    }

private:
    Test test_;
};

using MessageFilter = Filter<bot::Message>;

// ---------------------------------------------------------------------------
// Primitive message filters
// ---------------------------------------------------------------------------

/// Matches messages whose text field equals `s` exactly.
inline MessageFilter text_equals(std::string s) {
    return [s = std::move(s)](const bot::Message& m) {
        return m.text && *m.text == s;
    };
}

/// Matches messages whose text contains `sub` as a substring.
inline MessageFilter text_contains(std::string sub) {
    return [sub = std::move(sub)](const bot::Message& m) {
        return m.text && m.text->find(sub) != std::string::npos;
    };
}

/// Matches /command messages (text starting with '/').
inline MessageFilter is_command() {
    return [](const bot::Message& m) {
        return m.text && !m.text->empty() && (*m.text)[0] == '/';
    };
}

/// Matches /cmd[@ botname] messages for a specific command name (without '/').
inline MessageFilter command(std::string_view cmd) {
    return [c = std::string(cmd)](const bot::Message& m) -> bool {
        if (!m.text || m.text->empty() || (*m.text)[0] != '/') return false;
        const auto& t = *m.text;
        // Strip leading '/' and anything after '@' or ' '.
        const auto end = t.find_first_of("@ ");
        const std::string_view name{t.data() + 1, end == std::string::npos ? t.size() - 1 : end - 1};
        return name == c;
    };
}

/// Matches messages from bots (from.is_bot == true).
inline MessageFilter is_bot_message() {
    return [](const bot::Message& m) {
        return m.from_ && m.from_->is_bot;
    };
}

/// Matches messages with a present, non-bot sender.
inline MessageFilter is_human_message() {
    return [](const bot::Message& m) {
        return m.from_ && !m.from_->is_bot;
    };
}

// ---------------------------------------------------------------------------
// Combinators
// ---------------------------------------------------------------------------

} // namespace cppgram::bot::filters
