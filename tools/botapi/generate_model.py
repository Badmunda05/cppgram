#!/usr/bin/env python3
"""Generates the Bot API 10.5 C++20 model, JSON codecs and typed method bindings from the extracted spec.

Usage: generate_model.py <spec.json> <out_dir> [--report <report.md>] [--inventory <inventory.md>]

Input:  JSON from extract_bot_api_spec.py run with --keep-text. Descriptions are read only to find the "Optional."
        marker, discriminator literals, union subtypes and return types. They are never written to the output.
Output: <out_dir>/schema_types.h   structs, tagged unions (std::variant of shared_ptr arms), params structs
        <out_dir>/schema_codec.h   Codec<T> specialisations (JSON read and write) for every generated type
        <out_dir>/methods.h        one typed function per Bot API method

Rules (all derived from the specification text, see docs/independence/BOT_API_10_5_CODEGEN.md):
  * "Optional." at the start of a field description makes the field optional.
  * A union parent has no field table and links to its subtypes. Its discriminator is the first String field
    shared by every subtype whose description gives one literal (quoted, or "must be X").
  * Return types come from the description sentence. Candidates that do not resolve must be listed in
    RETURN_OVERRIDES after review; generation fails otherwise.
  * Manual pieces (InputFile, MaybeInaccessibleMessage, RichText) and codecs in codec_manual.inc are hand written.

This file is original CppGram work.
"""
import argparse
import json
import keyword
import re
import sys
from collections import defaultdict

SCALARS = {
    'String': 'std::string',
    'Integer': 'std::int64_t',
    'Float': 'double',
    'Boolean': 'bool',
    'True': 'bool',
}

MANUAL_TYPES = {'InputFile'}                      # value type in types_manual.h, codec in codec_manual.inc
MANUAL_CODEC_ALIASES = {'MaybeInaccessibleMessage'}  # tagged by "date" (always 0 for inaccessible), codec_manual.inc
WRITE_ONLY_UNIONS = {'InputMessageContent'}       # input-only unions: serialise, never parse
SPECIAL_STRUCT_UNIONS = {'RichText'}              # recursive union held in a struct (string, list or object arms)

# Return types that the sentence parser cannot resolve. Each entry was read by hand from the method description.
RETURN_OVERRIDES = {
    'getUpdates': 'Array of Update',
    'getWebhookInfo': 'WebhookInfo',
    'getMe': 'BotFullInfo',
    'forwardMessages': 'Array of MessageId',
    'copyMessages': 'Array of MessageId',
    'sendMediaGroup': 'Array of Message',
    'exportChatInviteLink': 'String',
    'createChatInviteLink': 'ChatInviteLink',
    'editChatInviteLink': 'ChatInviteLink',
    'createChatSubscriptionInviteLink': 'ChatInviteLink',
    'editChatSubscriptionInviteLink': 'ChatInviteLink',
    'revokeChatInviteLink': 'ChatInviteLink',
    'getChatAdministrators': 'Array of ChatMember',
    'getUserPersonalChatMessages': 'Array of Message',
    'getForumTopicIconStickers': 'Array of Sticker',
    'createForumTopic': 'ForumTopic',
    'getManagedBotToken': 'String',
    'replaceManagedBotToken': 'String',
    'getMyCommands': 'Array of BotCommand',
    'editMessageText': 'Message or True',
    'editMessageCaption': 'Message or True',
    'editMessageMedia': 'Message or True',
    'editMessageLiveLocation': 'Message or True',
    'stopMessageLiveLocation': 'Message or True',
    'editMessageReplyMarkup': 'Message or True',
    'stopPoll': 'Poll',
    'getCustomEmojiStickers': 'Array of Sticker',
    'uploadStickerFile': 'File',
    'createInvoiceLink': 'String',
    'getMyStarBalance': 'StarAmount',
    'getStarTransactions': 'StarTransactions',
    'setGameScore': 'Message or True',
    'getGameHighScores': 'Array of GameHighScore',
}

CPP_RESERVED = set(keyword.kwlist) | {
    'alignas', 'alignof', 'asm', 'auto', 'bool', 'char', 'char8_t', 'char16_t', 'char32_t', 'concept', 'const',
    'consteval', 'constexpr', 'constinit', 'decltype', 'double', 'enum', 'explicit', 'export', 'extern', 'float',
    'friend', 'int', 'long', 'mutable', 'namespace', 'nullptr', 'operator', 'short', 'signed', 'sizeof', 'static',
    'struct', 'template', 'this', 'typedef', 'typeid', 'typename', 'union', 'unsigned', 'using', 'virtual', 'void',
    'volatile', 'wchar_t', 'NULL', 'EOF',
}

SPLIT = re.compile(r',\s+and\s+|,\s+|\s+or\s+|\s+and\s+')
NAME = re.compile(r'^[A-Z][A-Za-z0-9]*$')
FIELD = re.compile(r'^[a-z][a-z0-9_]*$')
METHOD = re.compile(r'^[a-z][A-Za-z0-9]*$')
RET = re.compile(r'(?:[Rr]eturns|On success, (?:the )?(?:sent )?|[Oo]n success(?:,)? )\s*(?:an? |the )?'
                 r'(?:sent |edited |created |new |updated |bot |the )?((?:Array of )*)(\w+)')


def ident(name: str) -> str:
    if not FIELD.match(name):
        raise ValueError(f'field name is not a C++ identifier: {name!r}')
    return name + '_' if name in CPP_RESERVED else name


def cstr(s: str) -> str:
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def has_fields(entry) -> bool:
    return any(len(r) >= 2 for r in entry['rows'])


def literal_of(desc: str):
    m = re.search(r'“([^”]+)”', desc)
    if m:
        return m.group(1)
    m = re.search(r'must be (\w+)', desc)
    return m.group(1) if m else None


class Spec:
    def __init__(self, data):
        entries = data['entries']
        self.version = data.get('version')
        self.types = {}
        self.excluded = []
        for e in entries:
            if e['kind'] == 'type':
                if NAME.match(e['name']):
                    self.types[e['name']] = e
                else:
                    self.excluded.append(e['name'])
        self.methods = [e for e in entries if e['kind'] == 'method']
        lower = {n.lower(): n for n in self.types}
        self.unions = {}
        for name, e in self.types.items():
            if has_fields(e):
                continue
            subs = []
            for link in e.get('links', []):
                target = lower.get(link)
                if target and target != name and has_fields(self.types[target]) and target not in subs:
                    subs.append(target)
            if subs:
                self.unions[name] = subs
        self.markers = sorted(n for n, e in self.types.items()
                              if not has_fields(e) and n not in self.unions and n not in MANUAL_TYPES)
        self.structs = sorted(n for n, e in self.types.items() if has_fields(e) and n not in self.unions)
        self.write_only = {u for u in WRITE_ONLY_UNIONS if u in self.unions}
        self.manual_aliases = {u for u in MANUAL_CODEC_ALIASES if u in self.unions}
        self.disc = {}            # subtype -> (field, literal)
        self.union_disc = {}      # union -> field
        self.unresolved = []
        self._tags()

    def _tags(self):
        for union, subs in self.unions.items():
            chosen = None
            for field in ['type', 'status', 'source']:
                values = {}
                for sub in subs:
                    rows = [r for r in self.types[sub]['rows'] if len(r) >= 3 and r[0] == field and r[1] == 'String']
                    if not rows:
                        break
                    lit = literal_of(rows[0][2])
                    if lit is None:
                        break
                    values[sub] = lit
                else:
                    chosen = (field, values)
                    break
            if chosen is None:
                if union in MANUAL_CODEC_ALIASES or union in WRITE_ONLY_UNIONS or union in SPECIAL_STRUCT_UNIONS:
                    continue
                raise ValueError(f'union {union} has no discriminator and no manual rule')
            field, values = chosen
            self.union_disc[union] = field
            for sub, lit in values.items():
                prev = self.disc.get(sub)
                if prev and prev != (field, lit):
                    raise ValueError(f'subtype {sub} has conflicting discriminators {prev} and {(field, lit)}')
                self.disc[sub] = (field, lit)

    def split(self, spec):
        return [p for p in SPLIT.split(spec.strip()) if p]

    def parse(self, spec: str):
        spec = spec.strip()
        if spec.startswith('Array of '):
            return ('array', self.parse(spec[len('Array of '):]))
        parts = self.split(spec)
        if len(parts) > 1:
            return ('variant', [self.parse(p) for p in parts])
        if spec in SCALARS:
            return ('scalar', SCALARS[spec])
        if spec in MANUAL_TYPES:
            return ('manual', spec)
        if spec in self.unions:
            return ('union', spec)
        if spec in self.structs or spec in self.markers:
            return ('struct', spec)
        self.unresolved.append(spec)
        return ('unresolved', spec)

    def value_type(self, node) -> str:
        kind = node[0]
        if kind == 'scalar':
            return node[1]
        if kind == 'manual':
            return 'InputFile'
        if kind == 'union':
            return node[1]
        if kind == 'struct':
            return f'std::shared_ptr<{node[1]}>'
        if kind == 'array':
            return f'std::vector<{self.value_type(node[1])}>'
        if kind == 'variant':
            return 'std::variant<' + ', '.join(self.value_type(x) for x in node[1]) + '>'
        raise ValueError(f'unresolved type node {node}')

    def field_type(self, node, optional: bool) -> str:
        if not optional or node[0] in ('struct', 'array'):
            return self.value_type(node)
        return f'std::optional<{self.value_type(node)}>'

    def return_node(self, method):
        name = method['name']
        if name in RETURN_OVERRIDES:
            text = RETURN_OVERRIDES[name]
        else:
            desc = method.get('description', '')
            matches = list(RET.finditer(desc))
            if not matches:
                raise ValueError(f'no return type found for {name}; add an override')
            text = (matches[-1].group(1) + matches[-1].group(2)).strip()
        if text == 'True' and 'True' not in method.get('description', ''):
            raise ValueError(f'return True not supported by text of {name}')
        before = len(self.unresolved)
        node = self.parse(text)
        if len(self.unresolved) > before:
            raise ValueError(f'return type {text!r} of {name} does not resolve')
        return node


def gen_types(spec: Spec) -> str:
    out = [
        '// SPDX-License-Identifier: MIT',
        '// GENERATED by tools/botapi/generate_model.py from the Bot API specification inventory. Do not edit.',
        '// Names, types and flags only. NOT COMPILED in this phase (docs/independence/VALIDATION_PENDING.md).',
        '#pragma once',
        '',
        '#include <cstdint>',
        '#include <memory>',
        '#include <optional>',
        '#include <string>',
        '#include <variant>',
        '#include <vector>',
        '',
        '#include "cppgram/botapi105/types_manual.h"',
        '',
        'namespace cppgram::botapi105 {',
        '',
    ]
    struct_names = set(spec.structs) | set(spec.markers) | SPECIAL_STRUCT_UNIONS
    out.append('// Forward declarations.')
    for name in sorted(struct_names):
        out.append(f'struct {name};')
    out.append('struct RichTextList;')
    out.append('')
    out.append('// Recursive union held by a struct: text, a list of nodes, or an object of one of the subtypes.')
    out.append('struct RichTextList {')
    out.append('    std::vector<RichText> items;')
    out.append('};')
    out.append('')
    out.append('struct RichText {')
    arms = ['std::string', 'RichTextList'] + [f'std::shared_ptr<{s}>' for s in spec.unions['RichText']]
    out.append(f'    std::variant<{", ".join(arms)}> value{{}};')
    out.append('};')
    out.append('')
    out.append('// Tagged unions. Each arm is a shared_ptr, so the aliases never form a value cycle.')
    alias_arms = {}
    for union in sorted(set(spec.union_disc) | spec.write_only | spec.manual_aliases):
        subs = spec.unions[union]
        arm_key = tuple(subs)
        if union in SPECIAL_STRUCT_UNIONS:
            continue
        if arm_key in alias_arms:
            raise ValueError(f'unions {alias_arms[arm_key]} and {union} have identical arms')
        alias_arms[arm_key] = union
        for s in subs:
            if s not in struct_names:
                raise ValueError(f'union {union} arm {s} is not a struct')
        out.append(f'using {union} = std::variant<' + ', '.join(f'std::shared_ptr<{s}>' for s in subs) + '>;')
    out.append('')
    out.append('')
    out.append('// Structs. Required scalars are value-initialised. Optional fields are std::optional, optional arrays')
    out.append('// are empty when absent, and optional struct references are null when absent.')
    for name in spec.structs:
        if name in SPECIAL_STRUCT_UNIONS:
            continue
        entry = spec.types[name]
        out.append(f'struct {name} {{')
        seen = set()
        disc_field = spec.disc.get(name, (None, None))
        for row in entry['rows']:
            if len(row) < 2:
                continue
            fname = row[0]
            if fname in seen:
                raise ValueError(f'duplicate field {fname} in {name}')
            seen.add(fname)
            optional = len(row) >= 3 and row[2].startswith('Optional.')
            node = spec.parse(row[1])
            ctype = spec.field_type(node, optional)
            if fname == disc_field[0] and disc_field[1] is not None:
                out.append(f'    {ctype} {ident(fname)}{{{cstr(disc_field[1])}}};')
            else:
                out.append(f'    {ctype} {ident(fname)}{{}};')
        if not seen:
            out.append('    // Marker object: no fields in the specification.')
        out.append('};')
        out.append('')
    for name in spec.markers:
        if name not in struct_names:
            continue
        if name in spec.structs:
            continue
        out.append(f'struct {name} {{}};')
    out.append('')
    out.append('// Parameter objects, one per method. Attachments carry files for multipart requests.')
    for m in spec.methods:
        out.append(f'struct {params_name(m["name"])} {{')
        for row in m['rows']:
            if len(row) < 2:
                continue
            node = spec.parse(row[1])
            required = len(row) >= 3 and row[2] == 'Yes'
            ctype = spec.field_type(node, not required)
            out.append(f'    {ctype} {ident(row[0])}{{}};')
        out.append('    std::vector<FileUpload> attachments{};')
        out.append('};')
        out.append('')
    out.append('}  // namespace cppgram::botapi105')
    out.append('')
    return '\n'.join(out)


def params_name(method: str) -> str:
    return method[0].upper() + method[1:] + 'Params'


def gen_codec(spec: Spec) -> str:
    out = [
        '// SPDX-License-Identifier: MIT',
        '// GENERATED by tools/botapi/generate_model.py. Do not edit.',
        '// NOT COMPILED in this phase (docs/independence/VALIDATION_PENDING.md).',
        '#pragma once',
        '',
        '#include "cppgram/botapi105/codec.h"',
        '#include "cppgram/botapi105/generated/schema_types.h"',
        '',
        'namespace cppgram::botapi105 {',
        '',
        '// Forward declarations of every explicit specialisation, so codecs can refer to each other.',
    ]
    targets = []
    for name in spec.structs:
        if name not in SPECIAL_STRUCT_UNIONS:
            targets.append(name)
    targets += spec.markers
    targets += [u for u in spec.union_disc if u not in SPECIAL_STRUCT_UNIONS]
    targets += sorted(spec.write_only | spec.manual_aliases)
    targets += ['RichText', 'RichTextList', 'InputFile']
    targets += [params_name(m['name']) for m in spec.methods]
    for t in sorted(set(targets)):
        out.append(f'template <> struct Codec<{t}>;')
    out.append('')
    out.append('#include "cppgram/botapi105/generated/codec_manual.inc"')
    out.append('')
    for name in spec.structs + [params_name(m['name']) for m in spec.methods]:
        if name in SPECIAL_STRUCT_UNIONS:
            continue
        if name in spec.structs:
            fields = [(r[0], spec.parse(r[1]), len(r) >= 3 and r[2].startswith('Optional.'), r)
                      for r in spec.types[name]['rows'] if len(r) >= 2]
        else:
            m = next(x for x in spec.methods if params_name(x['name']) == name)
            fields = [(r[0], spec.parse(r[1]), not (len(r) >= 3 and r[2] == 'Yes'), r)
                      for r in m['rows'] if len(r) >= 2]
        out += codec_struct(name, fields)
    for name in spec.markers:
        out += codec_struct(name, [])
    for union in sorted(set(spec.union_disc) | spec.write_only):
        if union in SPECIAL_STRUCT_UNIONS or union in spec.manual_aliases:
            continue
        out += codec_union(spec, union)
    out += codec_rich_text(spec)
    out.append('}  // namespace cppgram::botapi105')
    out.append('')
    return '\n'.join(out)


def codec_struct(name, fields):
    lines = [f'template <> struct Codec<{name}> {{',
             '    static void write(json& j, const ' + name + '& v, WriteContext& ctx) {',
             '        j = json::object();']
    for fname, node, optional, _ in fields:
        lines.append(f'        write_field<{"true" if optional else "false"}>(j, {cstr(fname)}, v.{ident(fname)}, ctx);')
    lines += ['    }',
              f'    static {name} read(const json& j) {{',
              f'        {name} v{{}};']
    for fname, node, optional, _ in fields:
        lines.append(f'        read_field<{"true" if optional else "false"}>(j, {cstr(fname)}, v.{ident(fname)});')
    lines += ['        return v;', '    }', '};', '']
    return lines


def codec_union(spec, union):
    subs = spec.unions[union]
    if union in spec.write_only:
        return [f'template <> struct Codec<{union}> {{',
                '    static void write(json& j, const ' + union + '& v, WriteContext& ctx) {',
                '        std::visit([&](const auto& arm) { write_value(j, arm, ctx); }, v);',
                '    }',
                f'    static {union} read(const json&) {{',
                f'        throw ParseError("{union} is an input-only type");',
                '    }', '};', '']
    field = spec.union_disc[union]
    lines = [f'template <> struct Codec<{union}> {{',
             '    static void write(json& j, const ' + union + '& v, WriteContext& ctx) {',
             '        std::visit([&](const auto& arm) { write_value(j, arm, ctx); }, v);',
             '    }',
             f'    static {union} read(const json& j) {{',
             f'        const std::string tag = read_tag(j, {cstr(field)}, {cstr(union)});']
    for sub in subs:
        lit = spec.disc[sub][1]
        lines.append(f'        if (tag == {cstr(lit)}) return {union}{{decode<std::shared_ptr<{sub}>>(j)}};')
    lines += [f'        throw UnknownVariantError({cstr(union)}, tag);', '    }', '};', '']
    if union in WRITE_ONLY_UNIONS:
        lines = [f'template <> struct Codec<{union}> {{',
                 '    static void write(json& j, const ' + union + '& v, WriteContext& ctx) {',
                 '        std::visit([&](const auto& arm) { write_value(j, arm, ctx); }, v);',
                 '    }',
                 f'    static {union} read(const json&) {{',
                 f'        throw ParseError("{union} is an input-only type");',
                 '    }', '};', '']
    return lines


def codec_rich_text(spec):
    subs = spec.unions['RichText']
    lines = [
        'template <> struct Codec<RichTextList> {',
        '    static void write(json& j, const RichTextList& v, WriteContext& ctx) {',
        '        j = json::array();',
        '        for (const auto& item : v.items) j.push_back(encode<RichText>(item, ctx));',
        '    }',
        '    static RichTextList read(const json& j) {',
        '        if (!j.is_array()) throw ParseError("RichText list expected");',
        '        RichTextList v{};',
        '        for (const auto& item : j) v.items.push_back(decode<RichText>(item));',
        '        return v;',
        '    }',
        '};',
        '',
        'template <> struct Codec<RichText> {',
        '    static void write(json& j, const RichText& v, WriteContext& ctx) {',
        '        std::visit([&](const auto& arm) { write_value(j, arm, ctx); }, v.value);',
        '    }',
        '    static RichText read(const json& j) {',
        '        if (j.is_string()) return RichText{j.get<std::string>()};',
        '        if (j.is_array()) return RichText{decode<RichTextList>(j)};',
        '        const std::string tag = read_tag(j, "type", "RichText");',
    ]
    for sub in subs:
        lit = spec.disc[sub][1]
        lines.append(f'        if (tag == {cstr(lit)}) return RichText{{decode<std::shared_ptr<{sub}>>(j)}};')
    lines += ['        throw UnknownVariantError("RichText", tag);', '    }', '};', '']
    return lines


def gen_methods(spec: Spec) -> str:
    out = [
        '// SPDX-License-Identifier: MIT',
        '// GENERATED by tools/botapi/generate_model.py. Do not edit.',
        '// One function per Bot API 10.5 method. NOT COMPILED in this phase (docs/independence/VALIDATION_PENDING.md).',
        '#pragma once',
        '',
        '#include <cstddef>',
        '#include <iterator>',
        '',
        '#include "cppgram/botapi105/client.h"',
        '#include "cppgram/botapi105/codec.h"',
        '#include "cppgram/botapi105/generated/schema_codec.h"',
        '',
        'namespace cppgram::botapi105 {',
        '',
        'struct ParamSpec {',
        '    const char* name;',
        '    const char* type;',
        '    bool required;',
        '};',
        '',
        'struct MethodSpec {',
        '    const char* name;',
        '    const char* section;',
        '    const char* returns;',
        '    const ParamSpec* params;',
        '    std::size_t param_count;',
        '};',
        '',
    ]
    for m in spec.methods:
        out.append(f'inline constexpr ParamSpec kParams_{m["name"]}[] = {{')
        for row in m['rows']:
            if len(row) < 2:
                continue
            required = len(row) >= 3 and row[2] == 'Yes'
            out.append(f'    {{{cstr(row[0])}, {cstr(row[1])}, {"true" if required else "false"}}},')
        out.append('    {nullptr, nullptr, false},')
        out.append('};')
        out.append('')
    out.append('inline constexpr MethodSpec kMethods[] = {')
    for m in spec.methods:
        ret_text = RETURN_OVERRIDES.get(m['name'])
        if ret_text is None:
            matches = list(RET.finditer(m.get('description', '')))
            ret_text = (matches[-1].group(1) + matches[-1].group(2)).strip()
        out.append(f'    {{{cstr(m["name"])}, {cstr(m["section"])}, {cstr(ret_text)}, kParams_{m["name"]}, '
                   f'std::size(kParams_{m["name"]}) - 1}},')
    out.append('};')
    out.append('')
    for m in spec.methods:
        name = m['name']
        node = spec.return_node(m)
        ret = spec.value_type(node)
        params = [r for r in m['rows'] if len(r) >= 2]
        if params:
            out.append(f'inline {ret} {name}(Client& client, const {params_name(name)}& params) {{')
            out.append('    WriteContext ctx;')
            out.append(f'    json body = encode<{params_name(name)}>(params, ctx);')
            out.append('    ctx.uploads.insert(ctx.uploads.end(), params.attachments.begin(), params.attachments.end());')
            out.append(f'    return decode<{ret}>(client.call({cstr(name)}, body, ctx.uploads));')
        else:
            out.append(f'inline {ret} {name}(Client& client) {{')
            out.append(f'    return decode<{ret}>(client.call({cstr(name)}, json::object(), {{}}));')
        out.append('}')
        out.append('')
    out.append('}  // namespace cppgram::botapi105')
    out.append('')
    return '\n'.join(out)


def write_report(spec: Spec, path: str) -> None:
    lines = [
        f'# Bot API {spec.version} generation report',
        '',
        'Names and counts only. Generated by `tools/botapi/generate_model.py`.',
        '',
        f'- Structs: {len(spec.structs)}',
        f'- Markers (empty objects): {len(spec.markers)}',
        f'- Tagged unions: {len(spec.union_disc)}',
        f'- Methods: {len(spec.methods)}',
        f'- Excluded type entries (captions or tables): {len(spec.excluded)}',
        '',
        '## Hand-written pieces',
        '',
        '- `InputFile` (value type in `types_manual.h`, codec in `codec_manual.inc`).',
        '- `MaybeInaccessibleMessage`: tag is `date`; `0` means inaccessible (spec: "Always 0").',
        '- `RichText`: recursive union held by a struct (string, list or tagged object).',
        '',
        '## Write-only unions',
        '',
    ] + [f'- `{u}`' for u in sorted(WRITE_ONLY_UNIONS)] + [
        '',
        '## Return type overrides (reviewed by hand)',
        '',
    ] + [f'- `{m}`: {t}' for m, t in sorted(RETURN_OVERRIDES.items())] + ['', '## Excluded entries', ''] + \
        [f'- `{n}`' for n in spec.excluded]
    with open(path, 'w', encoding='utf-8') as fh:
        fh.write('\n'.join(lines) + '\n')


def main(argv) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument('spec')
    ap.add_argument('out_dir')
    ap.add_argument('--report')
    args = ap.parse_args(argv)
    with open(args.spec, encoding='utf-8') as fh:
        data = json.load(fh)
    spec = Spec(data)
    for m in spec.methods:
        spec.return_node(m)
    types_src = gen_types(spec)
    codec_src = gen_codec(spec)
    methods_src = gen_methods(spec)
    if spec.unresolved:
        print('unresolved: ' + ', '.join(sorted(set(spec.unresolved))), file=sys.stderr)
        return 2
    with open(f'{args.out_dir}/schema_types.h', 'w', encoding='utf-8') as fh:
        fh.write(types_src)
    with open(f'{args.out_dir}/schema_codec.h', 'w', encoding='utf-8') as fh:
        fh.write(codec_src)
    with open(f'{args.out_dir}/methods.h', 'w', encoding='utf-8') as fh:
        fh.write(methods_src)
    if args.report:
        write_report(spec, args.report)
    print(f'structs={len(spec.structs)} markers={len(spec.markers)} unions={len(spec.union_disc)} methods={len(spec.methods)}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
