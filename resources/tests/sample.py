"""Create the development and evaluation splits from pinned public corpora."""
from pathlib import Path
import argparse
import gzip
import json
import random
import re

args = argparse.ArgumentParser()
args.add_argument('source', type=Path, nargs='?', default=Path('vendor'))
args.add_argument('out', type=Path, nargs='?', default=Path('bench'))
opts = args.parse_args()
opts.out.mkdir(exist_ok=True, parents=True)

def write(name, items):
    dest = opts.out / (name + '.json')
    dest.write_text(json.dumps(items, ensure_ascii=False), encoding='utf-8')
    print(name, len(items))

with gzip.open(opts.source/'sampled.jsonl.gz') as records:
    zh = [{k:v for k,v in d.items() if k in ['id','input','gold','context','syllables']}
          for d in map(json.loads, records)
          if d['style']=='full' and d['level']=='clause' and d['id'][0] in 'krc'
          and re.fullmatch('[a-z]+', d['input']) and len(d['input'])<=96]
random.Random(2026).shuffle(zh)
write('dev', zh[:300])
write('test', zh[300:])

def english(part):
    contents = (opts.source / ('en_ewt-ud-' + part + '.conllu')).read_text(encoding='utf-8')
    return [dict(id='e'+str(i), input=line[9:], gold=line[9:])
            for i,line in enumerate(contents.splitlines()) if line.startswith('# text = ')]

en = english('test')
random.Random(2026).shuffle(en)
write('english-dev', en[:350])
write('english-test', en[350:])
# A separate corpus file first used after the code-switching adjustments.
write('english-extra', english('dev'))
