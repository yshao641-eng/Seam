"""Make compact English edit statistics from the EWT train split only.

The counts and forms are an adaptation of Universal Dependencies English
Web Treebank r2.16. See Notices.txt and resources/assets/ewt-license.txt (BY-SA).
The keyboard consumes the generated file and never trains on user text.
"""
import argparse
from collections import Counter, defaultdict
import gzip
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SHA = '3fb78e2b55482c8ee00caa653af436c88c9e5bc9a73ce26e4ae3ddc79d2b7e7b'

def train(src):
    raw = src.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SHA:
        raise ValueError('Use the r2.16 EWT training split for reproducible counts.')
    frequency, pairs, first, commas = Counter(), Counter(), Counter(), Counter()
    verbs = defaultdict(Counter)
    paradigms = defaultdict(Counter)
    labels = defaultdict(Counter)
    prev = ''
    index = 0
    for row in raw.decode('utf-8').splitlines():
        if not row:
            prev, index = '', 0
            continue
        if row.startswith('#'):
            continue
        token, word, lemma, role, tag = row.split('\t')[:5]
        if not token.isdigit():
            continue
        word, lemma = word.lower(), lemma.lower()
        if word == ',' and prev and index == 1:
            commas[prev] += 1
        index += 1
        if not re.fullmatch('[a-z]{1,22}',word):
            prev = ''
            continue
        if index == 1:
            first[word] += 1
        frequency[word] += 1
        if prev:
            pairs[prev+' '+word] += 1
        prev = word
        labels[word][tag] += 1
        if role not in ('VERB','AUX') or not re.fullmatch('[a-z]{1,22}',lemma):
            continue
        if tag in ('VB', 'VBP', 'VBZ', 'VBD', 'VBG', 'VBN'):
            verbs[word][(lemma,tag)] += 1
            paradigms[(lemma,tag)][word] += 1
    data = {}
    for w, n in frequency.items():
        if n > 1:
            data['w:'+w] = str(n)
            data['t:'+w] = labels[w].most_common(1)[0][0]
        if first[w]>=8 and 2*commas[w]>=first[w]:
            data['c:'+w] = str(commas[w])
        if w in verbs:
            (lemma, tag), _ = verbs[w].most_common(1)[0]
            data['v:'+w] = ' '.join((lemma, tag, str(sum(verbs[w].values())), str(n)))
    for (lemma,tag), forms in paradigms.items():
        data[tag+':'+lemma] = forms.most_common(1)[0][0]
    for pair,n in pairs.items():
        if n>=2:
            data['p:'+pair] = str(n)
    return data

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('train',type=Path)
    p.add_argument('--out',type=Path,default=ROOT/'assets/proof.json.gz')
    args = p.parse_args()
    data = train(args.train)
    output = json.dumps(data,ensure_ascii=True,sort_keys=True,separators=(',',':')).encode()
    args.out.write_bytes(gzip.compress(output,compresslevel=9,mtime=0))
    print(len(data),'English count, tag and verb records in',args.out)

if __name__=='__main__':
    main()
