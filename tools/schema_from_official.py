#!/usr/bin/env python3
"""Builds CppGram's TL schema files from Telegram's own published schema pages.

Usage:
  schema_from_official.py --json api-schema.json --mtproto mtproto-schema.html \
                          --extra schema/layer233_extra.tl --superseded schema/layer225_superseded.txt \
                          --layer 233 --out schema

Inputs (saved copies of Telegram's pages, NOT committed to the repository):
  api-schema.json       https://core.telegram.org/schema/json
  mtproto-schema.html   https://core.telegram.org/schema/mtproto
Inputs kept in the repository:
  layer233_extra.tl         declarations the pages do not carry (newer layers and a few legacy types)
  layer225_superseded.txt   one "name#id" per line: published declarations that no longer exist at Layer 233

Outputs: main_api.tl, sys_msgs.tl, auth_key.tl in the --out directory.

Every declaration written from the pages is checked: the CRC32 of its canonical combinator string must equal the
published constructor ID, otherwise the tool stops. No description text from the pages is read or written; only
names, parameter lists, result types and IDs, which are the wire-format facts a client needs in order to interoperate.
"""
import argparse
import html
import json
import re
import sys
import zlib

# Organisation of the transport declarations into the two CppGram files.
AUTH_KEY_NAMES = [
    'req_pq_multi', 'resPQ', 'p_q_inner_data_dc', 'p_q_inner_data_temp_dc', 'req_DH_params', 'server_DH_params_ok',
    'server_DH_inner_data', 'client_DH_inner_data', 'set_client_DH_params', 'dh_gen_ok', 'dh_gen_retry', 'dh_gen_fail',
    'bind_auth_key_inner', 'destroy_auth_key', 'destroy_auth_key_ok', 'destroy_auth_key_none', 'destroy_auth_key_fail',
]
# Declarations on the MTProto page that the generator must not receive: containers and copies are handled by hand in
# the session code, so they were never part of the generated schema.
TRANSPORT_SKIP = {'msg_container', 'msg_copy'}
# CppGram public-API choices that differ from the page's spelling. The wire format is identical (bytes and string are
# the same on the wire); these only select the C++ type that the generated schema exposes. The constructor ID is
# written explicitly, so renaming a result type does not change it.
#   name -> (parameter overrides, result type override)
TRANSPORT_API_OVERRIDES = {
    'msgs_state_info': ({'info': 'string'}, None),
    'msgs_all_info': ({'info': 'string'}, None),
    'gzip_packed': ({'packed_data': 'string'}, 'GzipPacked'),
}


def canonical(name, params, result):
    """Canonical combinator string whose CRC32 is the constructor ID.

    Rules (checked against every declaration in the published schema): a parameter whose type is exactly "bytes"
    (also behind a flags prefix) is spelled "string"; "true" flag fields are left out; generic braces, "%" and the angle
    brackets of Vector<...> are removed or turned into spaces.
    """
    parts = [name]
    for p in params:
        if ':' in p and not p.startswith('{'):
            pname, ptype = p.split(':', 1)
            if re.fullmatch(r'flags\d*\.\d+\?true', ptype):
                continue
            if ptype == 'bytes':
                ptype = 'string'
            else:
                ptype = re.sub(r'^(flags\d*\.\d+\?)bytes$', r'\1string', ptype)
            p = f'{pname}:{ptype}'
        parts.append(p)
    s = ' '.join(parts) + ' = ' + result
    s = s.replace('<', ' ').replace('>', '').replace('{', '').replace('}', '').replace('%', '')
    return re.sub(r'\s+', ' ', s)


def crc_id(name, params, result):
    return zlib.crc32(canonical(name, params, result).encode()) & 0xffffffff


def decl_line(name, hexid, params, result):
    generic = any(':' in p and p.split(':', 1)[1].startswith('!') for p in params)
    return f'{name}#{hexid}' + (' {X:Type}' if generic else '') + (' ' + ' '.join(params) if params else '') + f' = {result};'


def from_json(j):
    out = []
    for kind, key in (('c', 'predicate'), ('f', 'method')):
        for e in j['constructors' if kind == 'c' else 'methods']:
            params = [f"{p['name']}:{p['type']}" for p in e['params']]
            hexid = '%08x' % (int(e['id']) & 0xffffffff)
            out.append((kind, e[key], hexid, params, e['type']))
    return out


def transport_from_page(path):
    t = open(path, encoding='utf-8').read()
    t = re.sub(r'<script.*?</script>|<style.*?</style>', '', t, flags=re.S)
    t = re.sub(r'<br\s*/?>|</p>|</pre>|</code>|</li>|</tr>', '\n', t)
    t = html.unescape(re.sub(r'<[^>]+>', '', t))
    decls = []
    for m in re.finditer(r'^\s*([\w.]+)#([0-9a-f]{1,8})\s*([^;\n]*?)=\s*([^;\n]+);', t, re.M):
        name, hid, params, res = m.group(1), m.group(2).zfill(8), m.group(3).split(), m.group(4).strip()
        decls.append((name, hid, params, res))
    return decls


def parse_extra(path):
    """Returns the set of (name) defined in the extra file, and its raw text."""
    names = set()
    ids = set()
    for line in open(path, encoding='utf-8'):
        m = re.match(r'^([\w.]+)#([0-9a-fA-F]+)\b', line.strip())
        if m:
            names.add(m.group(1))
            ids.add(m.group(2).zfill(8).lower())
    return names, ids


BUILTINS = '''int ? = Int;
long ? = Long;
double ? = Double;
string ? = String;

bytes = Bytes;
int256 = Int256;

true#3fedd339 = True;

boolFalse#bc799737 = Bool;
boolTrue#997275b5 = Bool;

vector#1cb5c415 {t:Type} # [ t ] = Vector t;
'''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--json', required=True)
    ap.add_argument('--mtproto', required=True)
    ap.add_argument('--extra', required=True)
    ap.add_argument('--superseded', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--layer', required=True, type=int)
    a = ap.parse_args()

    extra_names, extra_ids = parse_extra(a.extra)
    superseded = {l.strip() for l in open(a.superseded, encoding='utf-8') if l.strip() and not l.startswith('#')}
    j = json.load(open(a.json, encoding='utf-8'))

    types, funcs = [], []
    skipped = {'extra': 0, 'superseded': 0, 'builtin': 0}
    for kind, name, hexid, params, result in from_json(j):
        if name in ('null', 'int', 'long', 'double', 'string', 'bytes', 'int256', 'true', 'boolFalse', 'boolTrue', 'vector'):
            skipped['builtin'] += 1
            continue
        if f'{name}#{hexid}' in superseded:
            skipped['superseded'] += 1
            continue
        if name in extra_names:
            skipped['extra'] += 1
            continue
        generic = any(p.split(':', 1)[1].startswith('!') for p in params)
        cparams = (['{X:Type}'] if generic else []) + params
        got = crc_id(name, cparams, result)
        if got != int(hexid, 16):
            sys.exit(f'CRC mismatch for {name}: published {hexid}, computed {got:08x}')
        text = decl_line(name, hexid, params, result)
        (types if kind == 'c' else funcs).append(text)

    hdr = ('// CppGram MTProto API schema, built by tools/schema_from_official.py from the declarations that\n'
           "// Telegram publishes at https://core.telegram.org/schema/json (published layer 225).\n"
           '// Declarations added after that layer are in layer233_extra.tl. Only names, parameters, result types and\n'
           '// IDs are used; every ID was re-derived by CRC32 from its declaration.\n\n')
    with open(f'{a.out}/main_api.tl', 'w', encoding='utf-8') as f:
        f.write(hdr + BUILTINS + '\n---types---\n\n' + '\n'.join(types) + '\n\n---functions---\n\n' + '\n'.join(funcs) + f'\n\n// LAYER {a.layer}\n')

    # Transport schemas from the MTProto page.
    page = transport_from_page(a.mtproto)
    page = [d for d in page if d[0] not in TRANSPORT_SKIP and d[0] not in extra_names]
    methods_on_page = set()
    # The page lists constructors first, then functions after the first function-like declaration group.
    # Functions are the declarations whose result type is not one of the constructor result types defined above them.
    result_types = set()
    auth, sysm = {'c': [], 'f': []}, {'c': [], 'f': []}
    func_names = {'req_pq_multi', 'req_DH_params', 'set_client_DH_params', 'rpc_drop_answer', 'get_future_salts', 'ping',
                  'ping_delay_disconnect', 'destroy_session', 'destroy_auth_key'}
    for name, hid, params, res in page:
        got = crc_id(name, params, res)
        if got != int(hid, 16):
            sys.exit(f'CRC mismatch for transport {name}: published {hid}, computed {got:08x}')
        if name in TRANSPORT_API_OVERRIDES:
            pov, rov = TRANSPORT_API_OVERRIDES[name]
            params = [f"{p.split(':', 1)[0]}:{pov.get(p.split(':', 1)[0], p.split(':', 1)[1])}" for p in params]
            res = rov or res
        text = f'{name}#{hid}' + (' ' + ' '.join(params) if params else '') + f' = {res};'
        dest = auth if name in AUTH_KEY_NAMES else sysm
        dest['f' if name in func_names else 'c'].append(text)
    for fname, d, title in (('auth_key.tl', auth, 'MTProto authorization key creation and destruction'),
                            ('sys_msgs.tl', sysm, 'MTProto service messages and session management')):
        with open(f'{a.out}/{fname}', 'w', encoding='utf-8') as f:
            f.write(f'// CppGram: {title}.\n'
                    '// Built by tools/schema_from_official.py from the declarations that Telegram publishes at\n'
                    '// https://core.telegram.org/schema/mtproto. Names, parameters, result types and IDs only.\n\n'
                    '---types---\n\n' + '\n'.join(d['c']) + '\n\n---functions---\n\n' + '\n'.join(d['f']) + '\n')
    print(f'main_api.tl: {len(types)} constructors, {len(funcs)} methods; skipped {skipped}')
    print(f'auth_key.tl: {len(auth["c"])}+{len(auth["f"])}; sys_msgs.tl: {len(sysm["c"])}+{len(sysm["f"])}')


if __name__ == '__main__':
    main()
