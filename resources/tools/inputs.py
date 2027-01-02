"""Opt-in download of public inputs for evaluation or rebuilding data.
The app and normal build do not call this script. No editor text is read here.
"""
import argparse
import hashlib
from pathlib import Path
from urllib.request import urlopen

base='https://raw.githubusercontent.com/'
ewt=base+'UniversalDependencies/UD_English-EWT/r2.16/'
words=base+'amzxyz/rime-wanxiang-data/20836e9d4fad502e2804e0a6b91c1072312b2bdc/dicts/'
crow=base+'Crow-Tech-Pte-Ltd/crow-chinese-slang-dictionary/ef3f1632c6c5c836b70e0afaefe090e8dbfd92bb/data/entries.jsonl.gz'
sample=base+'metasequoiaime/chinese-ime-lm/b51c40196a962b1242addc0744b23ff945e75e93/eval/sentences-ctx-v1/sampled.jsonl.gz'
sources={
    'evaluation':{
        'sampled.jsonl.gz': (sample,'00687bff34192338ea27a9fadb4f621ddab17ab1665b50da56bcaf0e68eeadda'),
        'en_ewt-ud-test.conllu': (ewt+'en_ewt-ud-test.conllu','e266e515a0a7547657ed3d90d9ba46487d6bd251f27ad4269d4e8a427c8555cd'),
        'en_ewt-ud-dev.conllu': (ewt+'en_ewt-ud-dev.conllu','531a54ff90d6ab12201c5a50c3e78e6ddac4de69abc4bce5d275d3cd29efe2b6')
    },
    'english':{
        'en_ewt-ud-train.conllu': (ewt+'en_ewt-ud-train.conllu','3fb78e2b55482c8ee00caa653af436c88c9e5bc9a73ce26e4ae3ddc79d2b7e7b')
    },
    'chinese':{
        'crowentries.jsonl.gz': (crow,'08f20730ca6256ee728f2bf4cc4fea8298ab3eec6564fef5115cfac3fff3c6d7'),
        'jichu.dict.yaml': (words+'jichu.dict.yaml','e2ad1fcc869d31d1b62e4701d62291fc5432b9f5b575e11fbb1640d52a6b48cd'),
        'zi.dict.yaml': (words+'zi.dict.yaml','72d19be950e11a71688b1991534f35ddc9a56fcbf6692baa7524cdf8be478777'),
        'mingren.dict.yaml': (words+'mingren.dict.yaml','a0b986fe792a0b4224aa07a941d801d18cc1ec25daa63782848ae5b21c8dacbb'),
        'yiren.dict.yaml': (words+'yiren.dict.yaml','69b28543fe08526f1ddb6b2a0bfc5a4fb24cf1540748acfe357bb74b3df3ab17'),
        'diming.dict.yaml': (words+'diming.dict.yaml','cebdd0e396dcf8d76ef28a9f87be1df47c27e315e11b017af7ee814055a3b1dd'),
        'duoyin.dict.yaml': (words+'duoyin.dict.yaml','84f377f0ccc1a02b7853e9bbd03aa5f1a207260dc591d1ee74be1662c0720e20')
    }
}
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('sets',nargs='+',choices=sources)
parser.add_argument('--directory',type=Path,default=Path('vendor'))
parser.add_argument('--check-only',action='store_true',help='Verify local files without downloading anything')
opts=parser.parse_args()
if not opts.check_only:opts.directory.mkdir(exist_ok=True,parents=True)
for section in opts.sets:
    for name,(url,digest) in sources[section].items():
        path=opts.directory/name
        if path.exists() or opts.check_only:
            data=path.read_bytes()
        else:
            with urlopen(url,timeout=90) as res:data=res.read()
        if hashlib.sha256(data).hexdigest()!=digest:
            raise ValueError('Incorrect version or damaged data at '+str(path))
        if not opts.check_only and not path.exists():path.write_bytes(data)
        print('Verified',path)
