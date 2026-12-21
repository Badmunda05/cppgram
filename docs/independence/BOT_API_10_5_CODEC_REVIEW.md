# Codec static review (specialisation order, recursion, incomplete types, std::variant)

Method: reading of codec.h, generated/schema_codec.h (13k lines, sampled by pattern), generated/codec_manual.inc and
generated/schema_types.h, plus grep checks. Nothing was compiled. Every verdict below is static. OPEN items need a
compiler.

| ID | Construct | Finding | Verdict |
|---|---|---|---|
| R-1 | Explicit specialisation order | Every Codec<X> is forward-declared before the first codec body, and each explicit specialisation is defined once. Bodies reach other codecs only through function templates (write_field, read_field, encode, decode), whose instantiation is deferred to the end of the translation unit by GCC and Clang. The one ill-formed case is a class instantiation of Codec<X> before its explicit specialisation. Grep finds no direct non-template use of Codec<X> outside those templates. | OPEN: compile on GCC and Clang |
| R-2 | Codec<MaybeInaccessibleMessage> | An explicit specialisation of a type that also matches the variant partial specialisation. This is legal. It must be declared before any use of Codec<MaybeInaccessibleMessage>, and it is included at the end of schema_codec.h. | OPEN: same compile |
| R-3 | Recursive RichText | RichTextList holds std::vector<RichText>. A vector of an incomplete element is allowed from C++17. RichText holds std::variant<..., RichTextList, ...> by value, and RichTextList is complete at that point. The default initialiser on the list was removed earlier, so no default constructor needs the incomplete type. | Verified by reading; OPEN: compile |
| R-4 | Incomplete types behind pointers | Every reference from a struct to another struct is std::shared_ptr or std::optional<std::shared_ptr>. The exceptions are the by-value unions (aliases of std::variant of shared_ptr arms), and every union alias is defined before the structs that hold it. Checked with grep for by-value named members. | Verified by grep |
| R-5 | std::variant default construction | Union aliases hold shared_ptr arms, so the default is a null first arm. InputFile is default-constructible. The variant of InputFile and string used by SendDocumentParams is default-constructible. | Verified by reading |
| R-6 | Inline union read order | Codec<std::variant<Ts...>>::read tries each arm in order and keeps the first that parses (ParseError only). For variant<shared_ptr<Message>, bool>, a JSON boolean fails the Message arm and is accepted by bool. Arm order therefore matters for variants with string or number arms. None of the generated inline unions mixes string and object arms except RichText, which is a struct. | Verified by reading |
| R-7 | Tagged union read | Generated union codecs call read_tag and then decode the matching arm. An unknown tag throws UnknownVariantError, which derives from ParseError. | Verified by reading |
| R-8 | write_value overloads | The shared_ptr overload is more specialised than the generic overload, so partial ordering selects it. | Verified by reading |
| R-9 | nlohmann exceptions in codecs | Every typed read checks the JSON type before get<T>() (is_string, is_number_integer, is_number, is_boolean, is_array, is_object). The only unchecked path is in client.cpp, which catches json::exception around parse. | Verified by reading |
| R-10 | json alias | `using json = nlohmann::json;` is declared in client.h and codec.h at namespace scope, always to the same type. Redeclaring a namespace-scope alias to the same type is legal C++. | Verified by reading |
| R-11 | Double-to-int64 | Codec<std::int64_t>::read accepts a JSON float only when it is integral and within range, so 9007199254740993 is kept exactly as an integer token. | Verified by reading |

Result: no defect was found by reading. Nine items remain OPEN until a compiler reports them. The fix for any
compile failure is to move the affected explicit specialisation above its first use. The forward declarations already
make that move mechanical.
