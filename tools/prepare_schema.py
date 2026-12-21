"""Prepare local Layer 233 inputs and generated C++ from pinned downloads."""
import argparse
import hashlib
import io
import os
from pathlib import Path
import re
import subprocess
import tarfile
import tempfile
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
URLS = {
    'types.crate': 'https://static.crates.io/crates/grammers-tl-types/grammers-tl-types-0.12.0.crate',
    'old.tl': 'https://raw.githubusercontent.com/LonamiWebs/Telethon/v1.21/telethon_generator/data/api.tl',
}

def sha(data):
    return hashlib.sha256(data).hexdigest()


def checked(path, expected):
    raw = path.read_bytes()
    if sha(raw) != expected:
        raise ValueError(f'Unexpected SHA-256 for {path}')
    return raw


def sources(crate, historical):
    raw = checked(crate, 'eb4da570f8dbcea3e0d0a1746240045555bacc56b4d57d3a81204ee0e84736bd')
    with tarfile.open(fileobj=io.BytesIO(raw), mode='r:gz') as archive:
        for name in ('api.tl', 'mtproto.tl'):
            yield name, archive.extractfile('grammers-tl-types-0.12.0/tl/' + name).read().decode()
    yield 'Telethon-v1.21', checked(historical, '2d0b3c6ba50abf6181f9f19135f7942fd87cfba96cf982f388202ae0b0c0f5a9').decode()


def declarations(text):
    kind = 'constructor'
    for index, line in enumerate(text.splitlines(), 1):
        if line == '---types---':
            kind = 'constructor'
        if line == '---functions---':
            kind = 'function'
        m = re.fullmatch(r'([\w.]+)#([0-9a-f]+)(?: .*)? = ([\w.<>]+);', line)
        if m:
            yield (*m.groups(), kind, line, index)


def build(crate, historical, work):
    # Public CppGram API compatibility, cross-checked against Telegram Android.
    fields = {
        'cc1a241e': (' date:int', ' fpnv_allowed:flags.17?true date:int'),
        '4679b65f': ('phone_prefix_rules:bytes', 'phone_prefix_rules:string'),
    }
    data = dict(sources(crate, historical))
    existing = {int(x[1], 16) for x in declarations((ROOT/'schema/main_api.tl').read_text())}
    api = list(declarations(data['api.tl']))
    current = {x[0]:x[1] for x in api if x[2] == 'InputFileLocation'}
    old = [x for x in declarations(data['Telethon-v1.21'])
           if x[0] in current and current[x[0]] != x[1] and 'volume_id:long' in x[4]]
    config = [x for x in declarations(data['mtproto.tl'])
              if x[2] in {'IpPort', 'AccessPointRule', 'help.ConfigSimple'}]
    delta = [x for x in api if int(x[1], 16) not in existing and x[0] != 'null']
    if (len(config),len(old),len(delta)) != (4,2,318):
        raise ValueError(f'Unexpected groups {len(config)}, {len(old)}, {len(delta)}')
    groups = {'config':[], 'constructor':[], 'function':[]}
    seen = set()
    for source, rows in [('mtproto.tl',config), ('Telethon-v1.21',old), ('api.tl',delta)]:
        for name, wire, result, kind, line, index in rows:
            if int(wire, 16) in seen:
                raise ValueError('Duplicate ID ' + wire)
            seen.add(int(wire, 16))
            if source == 'Telethon-v1.21':
                name += 'Legacy'
                line = name + '#' + line.split('#',1)[1]
            if wire in fields:
                before, after = fields.pop(wire)
                if line.count(before) != 1:
                    raise ValueError('Unexpected field layout')
                line = line.replace(before, after)
            group = 'config' if result in ('IpPort','help.ConfigSimple') else kind
            groups[group].append(line)
    if fields:
        raise ValueError('Missing field evidence')
    (work/'config.tl').write_text('\n'.join(['---types---',*groups['config'],'']))
    (work/'extras.tl').write_text('\n'.join(['---types---',*groups['constructor'],
                                             '---functions---',*groups['function'],'']))



def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generator', type=Path, required=True)
    parser.add_argument('--offline', type=Path, help='directory containing types.crate and old.tl')
    args = parser.parse_args()
    expected = {p:h for h,p in (s.split() for s in (ROOT/'schema/SHA256SUMS.txt').read_text().splitlines())}
    if len(expected) != 30:
        raise ValueError('Unexpected schema manifest size')
    # A fully prepared checkout can be tested without a second download.
    # An explicit offline cache still gets verified, even on repeat runs.
    missing = []
    for name,digest in expected.items():
        path = ROOT/name
        if path.is_file():
            checked(path,digest)
        else:
            missing.append(name)
    if not missing and not args.offline and not os.environ.get("CPPGRAM_SCHEMA_CACHE"):
        print('Reused 30 verified schema inputs and outputs.')
        return
    with tempfile.TemporaryDirectory() as temp:
        d = Path(temp)
        if not args.offline and os.environ.get("CPPGRAM_SCHEMA_CACHE"):
            args.offline = Path(os.environ["CPPGRAM_SCHEMA_CACHE"])
        inputs = args.offline or d
        if not args.offline:
            for filename,url in URLS.items():
                with urllib.request.urlopen(url,timeout=45) as response:
                    (d/filename).write_bytes(response.read(2_000_000))
        build(inputs/'types.crate',inputs/'old.tl',d)
        (d/'src').mkdir()
        base = [ROOT/'schema'/(n+'.tl') for n in ('main_api','sys_msgs','auth_key','mtproto_legacy_auth')]
        subprocess.run([args.generator.resolve(),d/'api.h',d/'src',*base,d/'config.tl',d/'extras.tl'],check=True)
        outputs = {'schema/mtproto_config.tl':d/'config.tl','schema/layer233_extra.tl':d/'extras.tl',
                   'include/cppgram/mtproto/schema/api.h':d/'api.h'}
        outputs.update({'src/mtproto/schema/'+f.name:f for f in (d/'src').glob('api_impl_*.cpp')})
        if len(outputs)!=23:
            raise ValueError('Unexpected generator output count')
        for path,f in outputs.items():
            checked(f,expected[path])
            target = ROOT/path
            if target.exists() and target.read_bytes()!=f.read_bytes():
                raise ValueError('Existing local file differs. Back it up before regenerating: '+path)
        for path,f in outputs.items():
            target = ROOT/path
            if not target.exists():
                target.parent.mkdir(parents=True,exist_ok=True)
                with tempfile.NamedTemporaryFile(dir=target.parent,delete=False) as tmp:
                    tmp.write(f.read_bytes())
                os.chmod(tmp.name,0o644)
                os.replace(tmp.name,target)
        print('Verified 324 declarations, one header and 20 implementation files.')


if __name__ == '__main__':
    main()
