#!/usr/bin/env python3
"""
compare_schema.py — CppGram TL schema comparison tool

Produces machine-readable (JSON) and human-readable (text) comparison reports
between two or more TL schema files.

Usage:
    python3 tools/compare_schema.py [--json] [--output DIR] FILE_A FILE_B [FILE_C ...]

If --json is given, writes MTProto_SCHEMA_COMPARISON.json to DIR (default: .).
Always prints a human-readable summary to stdout.

This tool is DEVELOPMENT-ONLY. It does not introduce Python as a CppGram
runtime dependency.

Licence of this file: MIT (original CppGram code)
Copyright (C) 2026 CppGram contributors
"""

import argparse
import binascii
import hashlib
import json
import os
import re
import sys
from collections import defaultdict
from pathlib import Path

# ---------------------------------------------------------------------------
# TL parser
# ---------------------------------------------------------------------------

_TL_LINE = re.compile(
    r'^([A-Za-z0-9_.]+)'          # name
    r'(#([0-9a-fA-F]+))?'         # optional #id
    r'\s*(.*?)'                    # params (may be empty)
    r'\s*=\s*'                     # =
    r'([A-Za-z0-9_.]+(?:<[^>]+>)?)'  # return type
    r'\s*;?\s*$'
)

_TL_COMMENT = re.compile(r'//.*$')

PRIMITIVE_NAMES = frozenset({
    'int', 'long', 'double', 'string', 'bytes',
    'int128', 'int256', 'vector', 'Bool', 'True',
    'boolTrue', 'boolFalse', 'null',
    'dummyHttpWait', 'rsa_public_key',
})


def crc32_tl(combinator_string: str) -> int:
    """Standard CRC32 of a space-normalised TL combinator string."""
    s = ' '.join(combinator_string.split())
    return binascii.crc32(s.encode('utf-8')) & 0xFFFF_FFFF


def parse_tl_file(path: str) -> dict:
    """
    Parse a TL schema file. Returns a dict with keys:
      'types'     : {name: def_dict}
      'functions' : {name: def_dict}
      'primitives': {name: def_dict}
      'comments'  : list of commented-out definition lines (non-empty)
      'layer'     : int or None
      'sha256'    : hex string
      'path'      : str

    def_dict keys: name, raw_id (str|None), computed_id (str), params_str,
                   return_type, section, source_line, raw_combinator, id_matches
    """
    text = Path(path).read_text(encoding='utf-8')
    sha256 = hashlib.sha256(text.encode()).hexdigest()

    section = 'types'
    layer = None
    types_defs = {}
    func_defs = {}
    prim_defs = {}
    comments_defs = []

    for lineno, raw in enumerate(text.splitlines(), 1):
        # Layer marker
        lm = re.search(r'LAYER\s+(\d+)', raw)
        if lm and layer is None:
            layer = int(lm.group(1))

        stripped = _TL_COMMENT.sub('', raw).strip()
        comment_part = raw[raw.find('//'):] if '//' in raw else ''

        # Check for commented-out definitions
        if comment_part:
            inner = _TL_COMMENT.sub('', comment_part[2:]).strip()
            m = _TL_LINE.match(inner)
            if m:
                comments_defs.append({
                    'line': lineno,
                    'text': comment_part.strip(),
                    'name': m.group(1),
                })

        if not stripped:
            continue

        if stripped == '---types---':
            section = 'types'
            continue
        if stripped == '---functions---':
            section = 'functions'
            continue

        m = _TL_LINE.match(stripped)
        if not m:
            continue

        name = m.group(1)
        raw_id = m.group(3)        # hex string without #, or None
        params_str = m.group(4).strip()
        return_type = m.group(5).strip()

        # Build combinator string for CRC32 (without the #id part)
        if params_str:
            combinator = f'{name} {params_str} = {return_type}'
        else:
            combinator = f'{name} = {return_type}'

        computed_id = '%08x' % crc32_tl(combinator)
        id_matches = (raw_id is None) or (raw_id.lower() == computed_id)

        is_primitive = (
            name in PRIMITIVE_NAMES or
            (raw_id is None and not params_str and name[0].islower() and
             name not in ('dummyHttpWait', 'rsa_public_key'))
        )

        d = {
            'name': name,
            'raw_id': raw_id,
            'computed_id': computed_id,
            'params_str': params_str,
            'return_type': return_type,
            'section': section,
            'source_line': lineno,
            'raw_combinator': combinator,
            'id_matches': id_matches,
        }

        target = prim_defs if is_primitive else (
            func_defs if section == 'functions' else types_defs
        )
        if name in target:
            # Duplicate — keep both under a suffix
            target[f'{name}__dup_{lineno}'] = d
        else:
            target[name] = d

    return {
        'path': str(path),
        'sha256': sha256,
        'layer': layer,
        'types': types_defs,
        'functions': func_defs,
        'primitives': prim_defs,
        'comments': comments_defs,
    }


# ---------------------------------------------------------------------------
# Comparison
# ---------------------------------------------------------------------------

def compare(schema_a: dict, schema_b: dict, label_a: str, label_b: str) -> dict:
    """Compare two parsed schemas. Returns a comparison report dict."""

    def _diff_section(a_defs: dict, b_defs: dict, section: str):
        only_a, only_b, both_same, both_changed = [], [], [], []
        all_names = sorted(set(a_defs) | set(b_defs))
        for name in all_names:
            if name in a_defs and name not in b_defs:
                only_a.append(name)
            elif name in b_defs and name not in a_defs:
                only_b.append(name)
            else:
                da, db = a_defs[name], b_defs[name]
                changes = {}
                if (da['raw_id'] or da['computed_id']) != (db['raw_id'] or db['computed_id']):
                    changes['id'] = {
                        label_a: da['raw_id'] or da['computed_id'],
                        label_b: db['raw_id'] or db['computed_id'],
                    }
                if da['params_str'] != db['params_str']:
                    changes['params'] = {label_a: da['params_str'], label_b: db['params_str']}
                if da['return_type'] != db['return_type']:
                    changes['return_type'] = {
                        label_a: da['return_type'], label_b: db['return_type']
                    }
                if changes:
                    both_changed.append({'name': name, 'changes': changes})
                else:
                    both_same.append(name)
        return {
            f'only_{label_a}': only_a,
            f'only_{label_b}': only_b,
            'identical': both_same,
            'changed': both_changed,
        }

    # Duplicate ID check across both schemas combined
    def _all_ids(schema):
        ids = {}
        for section in ('types', 'functions'):
            for name, d in schema[section].items():
                eid = d['raw_id'] or d['computed_id']
                if eid:
                    ids.setdefault(eid, []).append(name)
        return ids

    dup_ids_a = {k: v for k, v in _all_ids(schema_a).items() if len(v) > 1}
    dup_ids_b = {k: v for k, v in _all_ids(schema_b).items() if len(v) > 1}

    # ID mismatch check (raw_id != computed_id)
    def _id_mismatches(schema):
        out = []
        for section in ('types', 'functions'):
            for name, d in schema[section].items():
                if d['raw_id'] and not d['id_matches']:
                    out.append({
                        'name': name,
                        'raw_id': d['raw_id'],
                        'computed_id': d['computed_id'],
                        'combinator': d['raw_combinator'],
                    })
        return out

    return {
        'label_a': label_a,
        'label_b': label_b,
        'path_a': schema_a['path'],
        'path_b': schema_b['path'],
        'sha256_a': schema_a['sha256'],
        'sha256_b': schema_b['sha256'],
        'layer_a': schema_a['layer'],
        'layer_b': schema_b['layer'],
        'counts': {
            label_a: {
                'types': len(schema_a['types']),
                'functions': len(schema_a['functions']),
                'primitives': len(schema_a['primitives']),
                'commented_out': len(schema_a['comments']),
            },
            label_b: {
                'types': len(schema_b['types']),
                'functions': len(schema_b['functions']),
                'primitives': len(schema_b['primitives']),
                'commented_out': len(schema_b['comments']),
            },
        },
        'types': _diff_section(schema_a['types'], schema_b['types'], 'types'),
        'functions': _diff_section(schema_a['functions'], schema_b['functions'], 'functions'),
        'duplicate_ids': {label_a: dup_ids_a, label_b: dup_ids_b},
        'id_mismatches': {label_a: _id_mismatches(schema_a), label_b: _id_mismatches(schema_b)},
        'commented_out': {
            label_a: schema_a['comments'],
            label_b: schema_b['comments'],
        },
    }


# ---------------------------------------------------------------------------
# Multi-file report (all CppGram schema files vs TDLib)
# ---------------------------------------------------------------------------

def build_full_report(cppgram_files: list, tdlib_files: list) -> dict:
    """Build a combined report of all CppGram schema files vs all TDLib files."""
    cpp_schemas = [parse_tl_file(f) for f in cppgram_files]
    tdl_schemas = [parse_tl_file(f) for f in tdlib_files]

    # Merge CppGram into one virtual schema
    def merge(schemas, label):
        merged = {'path': f'<{label}>', 'sha256': '', 'layer': None,
                  'types': {}, 'functions': {}, 'primitives': {}, 'comments': []}
        for s in schemas:
            merged['types'].update(s['types'])
            merged['functions'].update(s['functions'])
            merged['primitives'].update(s['primitives'])
            merged['comments'].extend(s['comments'])
            if s['layer']:
                merged['layer'] = s['layer']
        return merged

    cpp_merged = merge(cpp_schemas, 'cppgram')
    tdl_merged = merge(tdl_schemas, 'tdlib')

    comparison = compare(cpp_merged, tdl_merged, 'cppgram', 'tdlib')
    comparison['source_files'] = {
        'cppgram': cppgram_files,
        'tdlib': tdlib_files,
    }
    comparison['individual_schemas'] = {
        'cppgram': [{'path': s['path'], 'sha256': s['sha256'], 'layer': s['layer']} for s in cpp_schemas],
        'tdlib': [{'path': s['path'], 'sha256': s['sha256'], 'layer': s['layer']} for s in tdl_schemas],
    }
    return comparison


# ---------------------------------------------------------------------------
# Human-readable output
# ---------------------------------------------------------------------------

def print_report(report: dict):
    la, lb = report['label_a'], report['label_b']
    ca, cb = report['counts'][la], report['counts'][lb]

    print(f"{'='*72}")
    print(f"Schema comparison: {la}  vs  {lb}")
    print(f"{'='*72}")
    if report.get('source_files'):
        print(f"  {la} files: {', '.join(report['source_files'][la])}")
        print(f"  {lb} files: {', '.join(report['source_files'][lb])}")
    print(f"  Layer {la}: {report['layer_a']}    Layer {lb}: {report['layer_b']}")
    print()

    print(f"  {'Section':<18} {la:>10} {lb:>10}")
    print(f"  {'-'*40}")
    for key in ('types', 'functions', 'primitives', 'commented_out'):
        print(f"  {key:<18} {ca.get(key, 0):>10} {cb.get(key, 0):>10}")
    print()

    for section in ('types', 'functions'):
        s = report[section]
        only_a = s[f'only_{la}']
        only_b = s[f'only_{lb}']
        changed = s['changed']
        identical = s['identical']
        print(f"  [{section.upper()}]")
        print(f"    identical : {len(identical)}")
        print(f"    changed   : {len(changed)}")
        print(f"    only-{la:<6}: {len(only_a)}")
        print(f"    only-{lb:<6}: {len(only_b)}")
        if changed:
            print(f"    Changed definitions:")
            for c in changed:
                print(f"      {c['name']}")
                for field, v in c['changes'].items():
                    print(f"        {field}: {la}={v[la]!r}  {lb}={v[lb]!r}")
        if only_a:
            print(f"    Only in {la}:")
            for n in only_a:
                print(f"      {n}")
        if only_b:
            print(f"    Only in {lb}:")
            for n in only_b:
                print(f"      {n}")
        print()

    # Duplicate IDs
    for label in (la, lb):
        dups = report['duplicate_ids'][label]
        if dups:
            print(f"  DUPLICATE IDs in {label}:")
            for cid, names in dups.items():
                print(f"    #{cid}: {', '.join(names)}")
            print()

    # ID mismatches
    for label in (la, lb):
        mismatches = report['id_mismatches'][label]
        if mismatches:
            print(f"  ID MISMATCHES (raw != CRC32) in {label}:")
            for m in mismatches:
                print(f"    {m['name']}: raw=#{m['raw_id']} computed=#{m['computed_id']}")
            print()

    print(f"{'='*72}")


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('files', nargs='+', help='TL schema files to compare')
    p.add_argument('--json', action='store_true', help='Write JSON report')
    p.add_argument('--output', default='.', help='Output directory for JSON report')
    p.add_argument('--tdlib', nargs='+', default=[], metavar='FILE',
                   help='TDLib schema files (compare first group vs these)')
    args = p.parse_args()

    if args.tdlib:
        report = build_full_report(args.files, args.tdlib)
    elif len(args.files) == 2:
        sa = parse_tl_file(args.files[0])
        sb = parse_tl_file(args.files[1])
        la = Path(args.files[0]).stem
        lb = Path(args.files[1]).stem
        report = compare(sa, sb, la, lb)
    else:
        p.error('Provide exactly 2 files, or use --tdlib for multi-file comparison.')

    print_report(report)

    if args.json:
        out_path = Path(args.output) / 'MTProto_SCHEMA_COMPARISON.json'
        out_path.parent.mkdir(parents=True, exist_ok=True)
        with open(out_path, 'w', encoding='utf-8') as f:
            json.dump(report, f, indent=2, default=str)
        print(f"JSON report written to: {out_path}")
        return report, out_path

    return report, None


if __name__ == '__main__':
    main()
