"""Measure a local build against the public samples prepared by resources/tests.

No downloads. No personal documents. Use --out to select an existing native
test build, then pass the folder produced by sample.py and noise.py.
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = Path(__file__).resolve().parents[1]


def run(out, test, lines, *options):
    name = 'test-'+test+('.exe' if os.name == 'nt' else '')
    with tempfile.TemporaryDirectory() as folder:
        fixture = Path(folder) / 'data.txt'
        fixture.write_text('\n'.join(lines)+'\n', encoding='utf-8')
        env = os.environ.copy()
        env.pop('TRACE', None)
        result = subprocess.run([out/'native'/name, out/'Seam.dat', *options, fixture],
                                stdout=subprocess.PIPE, env=env, check=True)
    rows = result.stdout.decode('utf-8').splitlines()[:-1]
    if len(rows) != len(lines):
        raise RuntimeError('Unexpected output from '+name)
    return rows


def measure(out, bench, name, fallback=False):
    rows = json.loads((bench / (name+'.json')).read_text(encoding='utf-8'))
    if name.startswith('english-'):
        raw = [r['input'] for r in rows]
        if any(not text or text.startswith('#') or '|' in text for text in raw):
            raise ValueError('Unsupported English sample')
        results = run(out, 'type', raw)
        unchanged = punct = other = 0
        for line, source in zip(results, raw):
            assert line.startswith(source+' -> ')
            prediction = line[len(source)+4:]
            if prediction == source:
                unchanged += 1
            elif prediction.replace("'","").casefold() == source.replace("'","").casefold():
                punct += 1
            else:
                other += 1
        return dict(total=len(rows), unchanged=unchanged, apostrophes_or_case=punct, other_changes=other)
    windows = [(i, r['context']) for i,r in enumerate(rows) if r.get('context')]
    scenarios = [(i, '-') for i in range(len(rows))]+windows
    fields = [f"{s.replace(chr(10),'¶')}|{rows[i]['input']}" for i,s in scenarios]
    options = ['--fallback'] if fallback else []
    results = run(out, 'context', fields, *options)
    matches = []
    for (i,_), text in zip(scenarios, results):
        candidate = text.split(' -> ',1)[1].split(' / ',1)[0]
        matches.append(candidate == rows[i]['gold'])
    plain = matches[:len(rows)]
    old = [plain[i] for i,_ in windows]
    new = matches[len(rows):]
    return dict(total=len(rows), no_context=sum(plain), with_context=sum(plain)+sum(new)-sum(old),
                comparable=len(new), comparable_off=sum(old), comparable_on=sum(new),
                improved=sum(y and not x for x,y in zip(old,new)),
                regressed=sum(x and not y for x,y in zip(old,new)))


def fallback_english(out, bench):
    """Measure unwanted language switches on words and transpositions."""
    words = set()
    for name in ('english-test', 'english-extra'):
        rows = json.loads((bench / (name+'.json')).read_text(encoding='utf-8'))
        for row in rows:
            words.update(w.lower() for w in re.findall('[a-zA-Z]{7,}', row['input']))
    clean = sorted(words)
    swapped = [s[:3]+s[4]+s[3]+s[5:] for s in clean if len(s) >= 8 and s[3] != s[4]]
    report = {}
    for name, values in [('clean', clean), ('swapped', swapped)]:
        results = run(out, 'context', ['-|'+s for s in values], '--fallback')
        changed = sum(line.split(' -> ', 1)[1].split(' / ', 1)[0] != word
                      for line, word in zip(results, values))
        report[name] = dict(total=len(values), changed=changed)
    return report


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('bench', type=Path)
    p.add_argument('--out', type=Path, default=HERE/'dist')
    p.add_argument('--jobs', type=int, default=2)
    p.add_argument('--fallback', action='store_true',
                   help='Force the late-prediction path on clean and noisy Pinyin clauses')
    args = p.parse_args()
    names = ['test','noise-test'] if args.fallback else ['english-test','english-extra','test','noise-test']
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        work = [pool.submit(measure,args.out,args.bench,n,args.fallback) for n in names]
        for name,job in zip(names,work):
            print(('fallback-' if args.fallback else '')+name, json.dumps(job.result()), flush=True)
    if args.fallback:
        print('fallback-english', json.dumps(fallback_english(args.out, args.bench)), flush=True)


if __name__=='__main__':
    main()
