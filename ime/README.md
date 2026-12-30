# Duet Input Method 4.0 beta

Duet is an offline Windows Text Services Framework (TSF) keyboard for English and Simplified Chinese. Type in a supported application and let the text settle in place. The native Windows text service works in the focused editor. It opens no candidate panel during ordinary typing and needs no launcher.

For setup, use, switching off document context and uninstallation, see [the bilingual guide](packaging/Read%20me.txt). This beta is unsigned. The Windows installer requires administrator approval. Native Windows desktop compatibility still needs testing. See [test results](EVALUATION.md) for details.

## Try the keyboard

1. Enable Chinese (Simplified, China) and Basic typing in Windows language settings. Keep your current display language.
2. Run `Duet-IME-Setup.exe`. Reopen your writing app and select **Duet · English + 拼音** with **Windows + Space**. If necessary, add Duet under the Chinese language's keyboard options.
3. Type lowercase Pinyin and English, even within a sentence. Keep typing or pause briefly. Duet converts the text inline. It uses spaces as word boundaries and automatically handles spacing between languages.
4. **Enter** finishes a clear statement or question with punctuation where appropriate, then reaches the writing app. In a chat it can immediately send your message. **Tab** and arrow keys retain their normal behavior.
5. For an unwanted correction press **Esc** during the live entry. **Shift + Enter** keeps the spelling and **Shift + Space** forces a space. After a phrase is committed, use the editor’s ordinary undo.
6. To see alternatives on demand, press **F2** while typing a word. Use ↑, ↓ or Tab to move, Enter to choose, or Esc to close the list. Some programs display the alternatives themselves.
7. While typing, click **Context** in the optional F2 panel or use **Ctrl + Shift + F12** to change whether Duet can use earlier text in this field.

| Type | Inline result |
| --- | --- |
| `dahaixianfanxiaochitang` | 大海掀翻小池塘 |
| `dahai xianfan xiaochitang` | 大海掀翻小池塘 |
| `wozhongwuchidehaixianfan` | 我中午吃的海鲜饭 |
| `jingchazhuazhulexianfan` | 警察抓住了嫌犯 |
| `woxiangdayumaoqiule` | 我想打羽毛球了 |
| `wodefajiao` | 我的发胶 |
| `wodefajiaoshijian` | 我的发酵时间 |
| `jinnianwoshiliusuile` | 今年我十六岁了 |
| `aiyouwoqu` | 哎呦我去 |
| `I dont want to eat shuijiao` | I don't want to eat 水饺 |
| `she dont like it` | She doesn't like it |
| `hello,how are you?` | Hello, how are you? |
| `wodemingzishi hardy, jinnianwoshiliusuile` | 我的名字是 hardy，今年我十六岁了 |
| `jinnianwozaofanchideshi egg zhongwuchudeshi` | 今年我早饭吃的是 egg 中午吃的是 |

Paste each example below in its own blank document, press Enter, and type `liyu`. This checks whether the editor can supply text before the caret.

| Previous paragraph | Inline result |
| --- | --- |
| 我们研究英语口语和地方方言。 | 俚语 |
| 今天早上去鱼塘钓鱼。 | 鲤鱼 |
| 本次国事访问安排了隆重的接待和国宴。 | 礼遇 |
| 专家分析了这项政策的好处和益处。 | 利于 |

## How it works

- **Composition** lives in `win/service.cpp`. Each write uses a TSF edit session. The text service checks the active document, job number, permitted input scope and selection before applying a delayed result. It requests a normal display style and leaves navigation to the host. Alternatives in `win/elements.cpp` and `win/candidates.cpp` are only requested on F2.
- **Typing** uses `engine/keyboard.cpp` and `engine/engine.cpp` to keep the original spelling, group syllables, detect code and address boundaries and rank readings. `engine/writer.cpp` keeps a short editable phrase so later words can resolve earlier ambiguity. It rechecks the live text without changing committed paragraphs. A phrase normally ends within eight word boundaries, with limited look-ahead for articles. The active spelling is limited to 192 ASCII characters.
- **Automatic corrections** in `engine/spelling.cpp` score swapped, neighboring, missing and extra letters using word frequencies, keyboard geometry and surrounding English. `engine/proof.cpp` combines part-of-speech and verb tables with rules for agreement, articles, contractions, capitalization, some Chinese particles and punctuation. The English tables are prepared from public training data. This is selective proofreading and can miss mistakes or make false corrections.
- **Timing** in `win/runner.cpp` gives the user 135 ms to keep typing before starting a background prediction. Word boundaries promote a request immediately. If the worker needs more than 48 ms on an ordinary Space, the text service can queue the acceptance. A new key flushes the preceding boundary first. Late results cannot be applied to a different job or after a focus switch. When an app refuses an edit or processing takes too long, the original spelling can remain.
- **Ranking** in `engine/predict.cpp` combines a Pinyin lexicon, a conversational vocabulary, error hypotheses, grammar and a quantized six-layer Transformer. `engine/net.cpp` implements the numerical operations with SSE2 or ARM NEON. The worker cancels stale jobs and bounds synchronous waiting.
- **Context** in `engine/semantics.cpp` ranks same-spelling alternatives using short-range neural scores, weighted semantic similarity and grammatical roles. It considers candidate words inside longer sentences. Recent subject changes and strong local syntax take priority. `engine/senses.txt` supplies related words for some ambiguous readings. Other words can still use the embedding index. The optional second neural pass uses up to 18 characters around a preceding clause boundary, with a sentence delimiter added when needed.
- **Local models** include the msime 8M Pinyin Transformer and a 98,000-word, 128-dimensional index derived from BGE-small-zh-v1.5. BGE runs during index preparation only. Both inference paths work offline at typing time. This is a probabilistic ranker with additional rules. It can misinterpret new slang, proper names, accents and mixed-language phrases.

## Context and privacy

Context is enabled by default. When an eligible field supports it, a new composition reads up to 2,048 UTF-16 code units before the selection through a TSF range. Ranking is limited to the current paragraph and at most four previous paragraphs. It stops at embedded objects. It uses short cues and up to 160 weighted vocabulary IDs in memory. No document contents are written to a log or sent to a network service. Turning Context off discards the snapshot, cancels its pending predictions and stops further reads of nearby text. The active spelling and recently accepted words in the same typing sequence can still guide conversion.

The only Duet user preference is `HKCU\Software\Duet\InputMethod\UseNearbyText`, a DWORD. If the host cannot save it, the change applies locally to that input session. Focus changes clear the composition context. There is no cross-document user dictionary, clipboard reader, global keyboard hook or background login process.

The service skips secure mode and restricted scopes such as password, PIN, private, email, URL and numeric inputs when identified by the application. Some custom editors do not expose scope or layout information correctly. Use the normal keyboard for sensitive text. Where prior text is unavailable, the keyboard can still rank the current input.

## Build from this source archive

Run commands at the archive root. Keep `ime` and `duet3` together. The latter contains reused dictionary and model inputs, licenses, data-generation utilities and test fixtures. The Windows build uses Python's standard library, Zig and Unicode NSIS. It does not download dependencies.

Tested toolchain on Linux x86-64 was Python 3.12, Zig 0.14.1, NSIS 3.11 and GCC 14 for host tests. Install the corresponding packages for your platform. Set `ZIG` and `MAKENSIS` to their absolute executable paths if they are missing from PATH. The build can also find the `ziglang==0.14.1` Python package. For an unpacked NSIS distribution, set `NSISDIR` to its data directory.

    python3 ime/build.py --tests
    python3 ime/test.py

The installer is `ime/dist/Duet-IME-Setup.exe`. The installer loads the correct native DLL for Windows x86, x64 or ARM64, plus the 32-bit DLL on 64-bit Windows. Its files go to Program Files\Duet Input Method. The same data file is shared across supported processes through a read-only mapping. The DLL checks the exact file size and SHA-256 digest before using it.

To build fewer targets or run instrumentation separately, use the commands below.

    python3 ime/build.py --arch x64 --no-setup --tests
    python3 ime/test.py --sanitize --jobs 2
    python3 ime/build.py --data-only

`test.py` uses the native `c++` compiler, or the executable in `CXX`. AddressSanitizer and UndefinedBehaviorSanitizer require a compatible host compiler and runtime. Build stamps use content hashes. A clean rebuild can use a separate `--out` directory.

## Windows validation

The `--tests` switch places three optional test programs in each architecture's build directory. They are excluded from the installer. The service test opens an isolated window and redirects its preference to a temporary test key. The live probe creates a private TSF document and checks the host's actual edit and composition interfaces. A return value of 77 means that the host lacks a required interface. Run the read-only registration probe after installation.

On a Windows x64 test machine, from the source root in PowerShell, run the following after building the test targets.

    $folder = (Resolve-Path .\ime\dist\x64).Path
    & "$folder\service.exe" "$folder\Duet.dll"
    & "$folder\service.exe" "$folder\Duet.dll" demo
    & "$folder\live.exe" "$folder\Duet.dll"
    & "$folder\registration.exe"

For x86 substitute `x86` and `Duet32.dll`. For native ARM64 substitute `arm64`. The optional `demo` argument shows a scripted test document. Its key display only contains strings fixed in `tests/demo.hpp`. Only the registration probe needs an installed copy. The demo and test hosts are excluded from setup. Real application testing should include Notepad, a browser text area, switching fields, moving the caret, undo, request denial, password input, rapid typing and uninstalling while files are in use. See [test results](EVALUATION.md) for which checks were possible here.

## Data and UI provenance

The ordinary build uses the checked-in `ime/assets/semantics.bin`, `ime/assets/proof.json.gz` and `ime/win/ui.hpp`. Recreating these optional inputs requires additional tools. Third-party notices and full license texts are in `Notices.txt` in the source archive and installation. The Transformer metadata and original notice also remain inside the data file.

- [msime/pinyin-ime-keystroke-reranker-8M](https://huggingface.co/msime/pinyin-ime-keystroke-reranker-8M) is repacked into a SIMD layout by `pack.py`. The original Apache-2.0 model is included in `duet3/model`. The dictionary and informal vocabulary use 万象词库, wordfreq, jieba, the Crow Chinese Slang Dictionary and Universal Dependencies English Web Treebank. See the individual licenses and modification notes.
- The English model of verb forms, part-of-speech tags, word pairs and initial commas was built from Universal Dependencies English Web Treebank r2.16 (CC BY-SA 4.0). To regenerate it, run `python3 duet3/tools/inputs.py english --directory vendor` followed by `python3 ime/tools/proof.py vendor/en_ewt-ud-train.conllu`. No personal text is used.
- The semantic index uses [BAAI/bge-small-zh-v1.5](https://huggingface.co/BAAI/bge-small-zh-v1.5) and the [Xenova ONNX conversion](https://huggingface.co/Xenova/bge-small-zh-v1.5), MIT. For regeneration put [the quantized model](https://huggingface.co/Xenova/bge-small-zh-v1.5/resolve/75c43b069aac4d136ba6bc1122f995fedcfd2781/onnx/model_quantized.onnx) at `encoder/encoder.onnx` and [the vocabulary](https://huggingface.co/BAAI/bge-small-zh-v1.5/resolve/7999e1d3359715c523056ef9478215996d62a620/vocab.txt) at `encoder/vocab.txt`. The script verifies both files. The precomputation used jieba 0.42.1, NumPy 2.5.5 and ONNX Runtime 1.24.4. Run `python3 ime/tools/semantics.py encoder /path/to/jieba/dict.txt`. PCA results can differ slightly across numerical libraries.
- The popup adapts [tweakcn Nature](https://tweakcn.com/r/themes/nature.json) for light and dark Windows themes, plus Windows high-contrast colors. It uses five [Phosphor Icons](https://phosphoricons.com/) from `@phosphor-icons/core` 2.1.1. Run `python3 ime/tools/ui.py` on Linux with librsvg and GdkPixbuf installed to regenerate native icon masks and colors. The program does not load fonts, scripts or web assets over the network.
