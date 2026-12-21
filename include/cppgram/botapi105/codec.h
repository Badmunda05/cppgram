// SPDX-License-Identifier: MIT
// JSON codec machinery of the Bot API 10.5 layer (nlohmann/json). Specialisations are generated.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/types_manual.h"

namespace cppgram::botapi105 {

using json = nlohmann::json;

// Collects files for a multipart request while a value is written.
struct WriteContext {
    std::vector<FileUpload> uploads{};
    std::size_t next_attach = 0;
};

template <class T>
struct Codec;  // explicitly specialised for every generated type and for the primitives below

template <class T>
void write_value(json& j, const T& v, WriteContext& ctx) {
    Codec<T>::write(j, v, ctx);
}

template <class T>
void write_value(json& j, const std::shared_ptr<T>& p, WriteContext& ctx) {
    if (!p) {
        j = nullptr;
        return;
    }
    Codec<T>::write(j, *p, ctx);
}

template <class T>
json encode(const T& v, WriteContext& ctx) {
    json out;
    write_value(out, v, ctx);
    return out;
}

template <class T>
T decode(const json& j) {
    return Codec<T>::read(j);
}

template <class T>
bool is_absent(const std::optional<T>& v) {
    return !v.has_value();
}

template <class T>
bool is_absent(const std::vector<T>& v) {
    return v.empty();
}

template <class T>
bool is_absent(const std::shared_ptr<T>& v) {
    return !v;
}

template <class T>
bool is_absent(const T&) {
    return false;
}

// Writes a field. Optional fields that are absent are omitted. Required fields are always written.
template <bool Optional, class T>
void write_field(json& j, const char* key, const T& v, WriteContext& ctx) {
    if constexpr (Optional) {
        if (is_absent(v)) {
            return;
        }
    }
    j[key] = encode(v, ctx);
}

// Reads a field. Unknown keys are never looked at. A required field that is missing or null is an error.
template <bool Optional, class T>
void read_field(const json& j, const char* key, T& out) {
    if (!j.is_object()) {
        throw ParseError(std::string("object expected for field ") + key);
    }
    const auto it = j.find(key);
    if (it == j.end() || it->is_null()) {
        if constexpr (Optional) {
            out = T{};
            return;
        } else {
            throw MissingFieldError(key);
        }
    }
    out = decode<T>(*it);
}

// Reads the discriminator of a tagged union.
inline std::string read_tag(const json& j, const char* field, const char* type_name) {
    if (!j.is_object()) {
        throw ParseError(std::string("object expected for ") + type_name);
    }
    const auto it = j.find(field);
    if (it == j.end() || !it->is_string()) {
        throw UnknownVariantError(type_name, "<missing " + std::string(field) + ">");
    }
    return it->get<std::string>();
}

template <>
struct Codec<std::string> {
    static void write(json& j, const std::string& v, WriteContext&) { j = v; }
    static std::string read(const json& j) {
        if (!j.is_string()) {
            throw ParseError("string expected");
        }
        return j.get<std::string>();
    }
};

template <>
struct Codec<std::int64_t> {
    static void write(json& j, const std::int64_t& v, WriteContext&) { j = v; }
    static std::int64_t read(const json& j) {
        if (j.is_number_integer()) {
            return j.get<std::int64_t>();
        }
        if (j.is_number_float()) {
            const double d = j.get<double>();
            if (std::floor(d) == d && d >= -9223372036854775808.0 && d < 9223372036854775808.0) {
                return static_cast<std::int64_t>(d);
            }
        }
        throw ParseError("integer expected");
    }
};

template <>
struct Codec<double> {
    static void write(json& j, const double& v, WriteContext&) { j = v; }
    static double read(const json& j) {
        if (!j.is_number()) {
            throw ParseError("number expected");
        }
        return j.get<double>();
    }
};

template <>
struct Codec<bool> {
    static void write(json& j, const bool& v, WriteContext&) { j = v; }
    static bool read(const json& j) {
        if (!j.is_boolean()) {
            throw ParseError("boolean expected");
        }
        return j.get<bool>();
    }
};

template <class T>
struct Codec<std::vector<T>> {
    static void write(json& j, const std::vector<T>& v, WriteContext& ctx) {
        j = json::array();
        for (const auto& item : v) {
            j.push_back(encode(item, ctx));
        }
    }
    static std::vector<T> read(const json& j) {
        if (!j.is_array()) {
            throw ParseError("array expected");
        }
        std::vector<T> out;
        out.reserve(j.size());
        for (const auto& item : j) {
            out.push_back(decode<T>(item));
        }
        return out;
    }
};

template <class T>
struct Codec<std::shared_ptr<T>> {
    static void write(json& j, const std::shared_ptr<T>& v, WriteContext& ctx) {
        if (!v) {
            j = nullptr;
            return;
        }
        Codec<T>::write(j, *v, ctx);
    }
    static std::shared_ptr<T> read(const json& j) {
        if (j.is_null()) {
            return nullptr;
        }
        return std::make_shared<T>(Codec<T>::read(j));
    }
};

template <class T>
struct Codec<std::optional<T>> {
    static void write(json& j, const std::optional<T>& v, WriteContext& ctx) {
        if (!v) {
            j = nullptr;
            return;
        }
        write_value(j, *v, ctx);
    }
    static std::optional<T> read(const json& j) {
        if (j.is_null()) {
            return std::nullopt;
        }
        return decode<T>(j);
    }
};

// Tries each arm in order and keeps the first that parses. Used for inline unions such as "Integer or String".
template <std::size_t I, class V>
bool try_variant_arm(const json&, V&) {
    return false;
}

template <std::size_t I, class V, class T, class... Rest>
bool try_variant_arm(const json& j, V& out) {
    try {
        out = V{std::in_place_index<I>, decode<T>(j)};
        return true;
    } catch (const ParseError&) {
        return try_variant_arm<I + 1, V, Rest...>(j, out);
    }
}

template <class... Ts>
struct Codec<std::variant<Ts...>> {
    static void write(json& j, const std::variant<Ts...>& v, WriteContext& ctx) {
        std::visit([&](const auto& arm) { write_value(j, arm, ctx); }, v);
    }
    static std::variant<Ts...> read(const json& j) {
        std::variant<Ts...> out;
        if (try_variant_arm<0, std::variant<Ts...>, Ts...>(j, out)) {
            return out;
        }
        throw ParseError("no union arm matches the value");
    }
};

}  // namespace cppgram::botapi105
