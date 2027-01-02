"""Derive a separate CC BY-SA 4.0 headword index. No definitions or examples."""
import gzip, json, re, sys
from pathlib import Path
from pypinyin import lazy_pinyin
src=Path(sys.argv[1]) if len(sys.argv)>1 else Path('vendor/crowentries.jsonl.gz')
vocab=set(json.loads(Path('model/vocab.json').read_text(encoding='utf-8'))['tokens'])
words={}
for row in map(json.loads,gzip.open(src)):
    word=row['headword']
    if row['spokenVariety'] not in ('und','cmn'):continue
    if not re.fullmatch('[一-龥]{2,9}',word) or any(c not in vocab for c in word):continue
    try: word.encode('gb2312')
    except UnicodeEncodeError:continue
    registers=set(row['register'])
    if 'derogatory' in registers or 'slur' in registers:continue
    priority=2 if 'internet' in registers else 1
    if 'vulgar' in registers:priority=0
    if not priority:continue
    syllables=lazy_pinyin(word)
    if len(word)!=len(syllables):continue
    if word not in words:words[word]=[word,' '.join(syllables),priority,[]]
    item=words[word]
    item[2]=max(item[2],priority)
    item[3].append(row['id'])
data=sorted(words.values())
Path('assets/slang.json').write_text(json.dumps(data,ensure_ascii=False,separators=(',',':')),encoding='utf8')
print('Slang headwords',len(data))
