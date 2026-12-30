"""Regenerate the fallback dictionary from the Duet 2 data pipeline."""
import gzip
from wordfreq import top_n_list
from pypinyin import lazy_pinyin
import re,json,math
from pathlib import Path
from importlib.metadata import distribution
words={}
def add(key,w,score):
    d=words.setdefault(key,{})
    d[w]=max(score,d.get(w,0))
for i,w in enumerate(top_n_list("zh",120000)):
    if re.fullmatch('[一-龥]+',w):
        add(''.join(lazy_pinyin(w)),w,round(90-6*math.log(i+1)))
for w in Path('assets/common.txt').read_text(encoding='utf-8').split():
    add(''.join(lazy_pinyin(w)),w,94)
for w in Path('assets/colloquial.txt').read_text(encoding='utf-8').split():
    add(''.join(lazy_pinyin(w)),w,96)
# Interjections often have multiple spellings or pronunciations.
for key,w in [('aiyou','哎呦'),('aiyouwoqu','哎呦我去'),('aiyowoqu','哎呦我去'),
              ('aiyo','哎呦'),('wocao','卧槽'),('woqu','我去'),('wokao','我靠'),
              ('enen','嗯嗯'),('emmm','嗯…'),('zhendefule','真的服了')]:
    add(key,w,97)
# Treat a complete age as a unit so 十 is not consumed by a preceding 是.
digits='零一二三四五六七八九'
def numeral(n):
    if n<10: return digits[n]
    if n>=100: return '一百'+('零' if 0<n%100<10 else '')+(('一' if n%100<20 and n%100>=10 else '')+numeral(n%100) if n%100 else '')
    return (digits[n//10] if n>=20 else '')+'十'+(digits[n%10] if n%10 else '')
for n in range(121):
    w=numeral(n)+'岁'
    add(''.join(lazy_pinyin(w)),w,98 if n<10 else 101)
en=[w for w in top_n_list("en",60000) if re.fullmatch('[a-z]+',w)]
data={k:sorted(d.items(),key=lambda x:-x[1])[:6] for k,d in words.items()}
meta=distribution('wordfreq').read_text('METADATA')
credits=meta[meta.index('## License'):]+distribution('pypinyin').read_text('licenses/LICENSE.txt')

payload=json.dumps([data,en],ensure_ascii=False,separators=(',',':')).encode('utf-8')
Path('assets/basic.gz').write_bytes(gzip.compress(payload,mtime=0))
Path('assets/basic-credits.txt').write_text(credits,encoding='utf-8')
