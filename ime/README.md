# Seam Input Method 4.1 Beta 4 — Engineering Manual

> The objective is to move language selection out of the user's workflow and into an inspectable native input engine.

[Project overview in English](../README.md) · [简体中文项目说明](../README.zh-CN.md) · [Windows download](https://github.com/yshao641-eng/Seam/releases/tag/v4.1.0-beta.4)

## Architecture at a glance

| Layer | Responsibility | Implementation |
| --- | --- | --- |
| Native integration | Focus, composition, edit sessions and safe application of pending results | C++ Windows TSF service |
| Language segmentation | Preserve raw keystrokes and find English/Pinyin boundaries | Keyboard, runs and forms modules |
| Contextual ranking | Rank homophones using lexical, grammatical and semantic evidence | Quantized six-layer, 8M-parameter Pinyin Transformer; 98,000-term, 128-dimensional semantic index |
| Editable writing | Proofreading and optional multiword or character-level revision | Writer, proof, review and candidate modules |
| Verification | Automated regression checks, native-service probes and installer tests | 1,374 automated checks reported for Beta 4; see the evaluation notes |

Design priorities are local inference, bounded waiting, cancellation of stale predictions, and preserving explicit user corrections. These describe the implemented architecture and intended behavior, not a guarantee of correctness in every host. The beta is unsigned and its compatibility on native Windows applications is still being validated.

## Scope and operating instructions

Seam is an offline Windows Text Services Framework (TSF) keyboard for English and Simplified Chinese. Type in a supported application and let the text settle in place. The native Windows text service works in the focused editor. It opens no candidate panel during ordinary typing and needs no launcher.

For setup, use, context limits and uninstallation, see [the bilingual guide](packaging/Read%20me.txt). This beta is unsigned. The Windows installer requires administrator approval. Native Windows desktop compatibility still needs testing. See [test results](EVALUATION.md) for details.

## Try the keyboard

1. Enable Chinese (Simplified, China) and Basic typing in Windows language settings. Keep your current display language.
2. If an earlier Seam build is installed, uninstall it and restart Windows. Uninstalling clears the settings and saved entries for the account running the uninstaller. Run `Seam-Setup.exe`. Reopen your writing app and select **Seam · English + 拼音** with **Windows + Space**. If necessary, add Seam under the Chinese language's keyboard options.
3. Type lowercase Pinyin and English, even within a sentence. Keep typing or pause briefly. Seam detects switches inside a run of letters. A typed **Space** leaves a real space after Chinese. **Ctrl + Shift + F10** while typing toggles the alternative **Join Pinyin** setting.
4. **Enter** finishes a clear statement or question with punctuation where appropriate, then reaches the writing app. In a chat it can immediately send your message. **Tab** and arrow keys retain their normal behavior.
5. For an unwanted correction press **Esc** during the live entry. **Shift + Enter** keeps the spelling and **Shift + Space** forces a space. After commit, use the editor’s ordinary undo or select the wrong word and tap **Ctrl**.
6. **Tap Shift** to finish the current entry and close its fixed-width hint. The tap adds no space, punctuation or newline. **Ctrl** opens an optional correction panel. A long spelling shows only the last letters until you open it. **Ctrl + Shift + F11** toggles the hint while typing.
7. To change a word or single character, click it, press **→** to begin at the first word or **←** at the last. Click a selected word again to target a character inside it. Drag across adjacent Han characters for a range. **↑**, **↓** or **Tab** browse choices. **Space** or **Enter** picks one. Press **Home** for the original. Tap **Shift** or **Ctrl** to apply the draft. Press **Esc** to cancel.
8. **Edit keys** opens the selected spelling. With no active part it opens the entire spelling. The **Convert** button appears only after a real change. **Enter** converts changed letters or returns if unchanged. **Shift + Enter** inserts edited letters directly. Some apps display alternatives themselves.

To practice, select 水母老是发育 in a document and tap **Ctrl**. Click 水母, choose 水木, then choose 老师 and 法语 as the focus moves forward. To reuse the exact phrase, click **Save** next to 水木老师法语 after your final change. Tap **Ctrl** again. Now typing `shuimulaoshifayu` should give 水木老师法语, while `shuimu` still allows 水母. [See the word picker](assets/words.png).

| Type | Inline result |
| --- | --- |
| `dahaixianfanxiaochitang` | 大海掀翻小池塘 |
| `nihao woaini` | 你好 我爱你 |
| `nihaowoaini` | 你好我爱你 |
| `wojintianyoumeeting` | 我今天有 meeting |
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
| `wodemingzishi morgan, jinnianwoshiliusuile` | 我的名字是 morgan， 今年我十六岁了 |
| `jinnianwozaofanchideshi egg zhongwuchudeshi` | 今年我早饭吃的是 egg 中午吃的是 |

Paste each example below in its own blank document, press Enter, and type `liyu`. This checks whether the editor can supply text before the caret.

| Previous paragraph | Inline result |
| --- | --- |
| 我们研究英语口语和地方方言。 | 俚语 |
| 今天早上去鱼塘钓鱼。 | 鲤鱼 |
| 本次国事访问安排了隆重的接待和国宴。 | 礼遇 |
| 专家分析了这项政策的好处和益处。 | 利于 |

## How it works

- **Composition** lives in `win/service.cpp`. Each write uses a TSF edit session. If a host defers a write, further predictions for the same input share that pending session and it reads the newest available result. A queued Space has a separate session. The text service checks the active document, job number, permitted input scope and selection before applying a delayed result. It leaves navigation to the host until the user opens the optional panel.
- **Corrections** in `engine/review.cpp` align the live spelling with Han characters and find nonoverlapping words of two to four characters using the local lexicon. Single characters between words remain selectable. Mouse capture allows a drag in either direction across up to twelve adjacent characters. Each range keeps the original prefix and suffix for spelling edits. Explicit review also looks up English spellings in the full Pinyin lexicon, so `shade` can offer 啥的 without changing English defaults. Even when no complete prediction fits, edits can be combined in one draft. Individual character choices cover unfamiliar names. Inferred readings for committed text can be ambiguous. The service checks the selected range and its exact contents again before applying a draft. `win/candidates.cpp` draws the panel and `win/elements.cpp` exposes the choices for hosts drawing their own UI.
- **Written forms** in `engine/forms.cpp` preserve explicit syllable boundaries for place names such as 西安, recognize time expressions and resolve short forms such as 啊 and 了. The main decoder and the time-limited path share these rules. One-word look-ahead can revise a standalone `a` into an English article.
- **Typing** uses `engine/keyboard.cpp` and `engine/engine.cpp` to keep the original spelling, group syllables, detect code and address boundaries and rank readings. `engine/writer.cpp` keeps a short editable phrase so later words can resolve earlier ambiguity. It rechecks the live text without changing committed paragraphs. A phrase normally ends within eight word boundaries, with limited look-ahead for articles. The active spelling is limited to 192 ASCII characters.
- **Automatic corrections** in `engine/spelling.cpp` score swapped, neighboring, missing and extra letters using word frequencies, keyboard geometry and surrounding English. `engine/proof.cpp` combines part-of-speech and verb tables with rules for agreement, articles, contractions, capitalization, some Chinese particles and punctuation. The English tables are prepared from public training data. This is selective proofreading and can miss mistakes or make false corrections.
- **Timing** in `win/runner.cpp` starts background prediction after 135 ms of quiet, reduced to 98 or 70 ms for long runs. For live input of at least eight keys, a one-shot Windows thread pool timer starts a dictionary preview if the prediction is still running after another 350 ms. The model can refine that preview while the same input is active. Explicit spelling edits wait for the final list. Word boundaries promote a request immediately. After 38 ms an ordinary Space can queue the acceptance. A new character resolves the preceding boundary first. If the prediction is still late at a forced boundary, `engine/runs.cpp` and `engine/predict.cpp` compare up to 24 initial paths, using word frequencies, grammatical roles and semantic cues. They can add other readings for ambiguous words inside a longer phrase using the same bounded document context. The backup also handles contractions and personal entries. It works within a 64-letter budget, then falls back to a simpler dictionary pass. A final check takes the full result if the worker caught up. A spelling of 192 characters is committed before processing the next letter. Late results are discarded after a job or focus change. A rejected edit or unrecognized segment can still leave Latin text.
- **Recent wording** can resolve several adjacent homophones in one phrase. For a reading of 4–12 characters, the ranker can combine two or three words that were mentioned in the current or previous clause. Each word must have one unambiguous match in that text. The combined reading must cover the entire Pinyin input with the same syllable boundaries. This check reuses the existing context snapshot. It does not save new entries.
- **Ranking** in `engine/predict.cpp` combines a Pinyin lexicon, a conversational vocabulary, error hypotheses, grammar and a quantized six-layer Transformer. `engine/net.cpp` implements the numerical operations with SSE2 or ARM NEON. The worker cancels stale jobs and bounds synchronous waiting.
- **Context** in `engine/semantics.cpp` ranks same-spelling alternatives using short-range neural scores, weighted semantic similarity and grammatical roles. It considers candidate words inside longer sentences. Recent subject changes and strong local syntax take priority. `engine/senses.txt` supplies related words for some ambiguous readings. Other words can still use the embedding index. The optional second neural pass uses up to 18 characters around a preceding clause boundary, with a sentence delimiter added when needed.
- **Local models** include the msime 8M Pinyin Transformer and a 98,000-word, 128-dimensional index derived from BGE-small-zh-v1.5. BGE runs during index preparation only. Both inference paths work offline at typing time. This is a probabilistic ranker with additional rules. It can misinterpret new slang, proper names, accents and mixed-language phrases.

A drag across 2–12 adjacent Chinese characters first looks for a complete dictionary entry. For longer selections it also checks the corresponding part of earlier predictions and runs a bounded local reading pass. A combined option can cover multiple words when each replacement has evidence in the lexicon. The draft changes only when you choose a reading.

### Single-key review

A tap is a press and release of either **Ctrl** or **Shift** within 450 ms. The service passes both actual modifier events to the editor. A second key, a repeat, a long press or a focus change cancels the tap. It checks the field and selection again on release. Shift only accepts an existing composition or review. It never starts a selection read. In spelling edit mode Shift remains a modifier. Ctrl opens review, applies a changed draft or dismisses an unchanged panel. Some editors intercept modifiers. In that case, click **Edit** beside the live spelling.

## Context and privacy

Context is automatic. When an eligible field supports it, a new composition reads up to 2,048 UTF-16 code units before the selection through a TSF range. Ranking is limited to the current paragraph and at most four previous paragraphs. It stops at embedded objects. It uses short cues and up to 160 weighted vocabulary IDs in memory. No document contents are written to a log or sent to a network service. If the host declines a read, Seam falls back to the current phrase. Earlier versions’ `UseNearbyText` setting is ignored.

Preferences under `HKCU\Software\Seam\InputMethod` are DWORDs named `KeepSpaces` and `ShowSpelling`. Both default to on. A preference change is local to the current session if the host cannot save it. The optional `Names` subkey holds up to 128 explicitly saved Pinyin-to-Han entries of two to six characters each. They are stored as plain text after **Remember** and a successful edit, and can be used across editors. When saved readings overlap, the longest matching phrase wins. Revising the proposed entry clears a pending save. Open a saved word alone, click **Saved** to request **Forget**, then **Apply** to remove the entry. Focus changes clear the composition context. The keyboard uses no clipboard reader, global keyboard hook or background login process.

Review can read a short, explicit, single-line selection of at most 96 UTF-16 units. The service skips secure mode and restricted scopes such as password, PIN, private, email and numeric inputs when identified by the application. Some custom editors do not expose scope or layout information correctly. Use the normal keyboard for sensitive text.

Windows URL, search and incremental search scopes have separate rules. The keyboard processes the new token without reading earlier text or selections, adding sentence punctuation or proofreading English. A domain or path marker restores the original spelling and protects the address through the next delimiter. Firefox can mark its [address bar as a URL](https://github.com/mozilla-firefox/firefox/blob/main/widget/windows/WinIMEHandler.cpp#L591-L618). If a field also reports the private flag, Seam declines input entirely.

## Build from this source archive

Run commands at the archive root. Keep `ime` and `resources` together. The latter contains reused dictionary and model inputs, licenses, data-generation utilities and test fixtures. The Windows build uses Python's standard library, Zig and Unicode NSIS. It does not download dependencies.

Tested toolchain on Linux x86-64 was Python 3.12, Zig 0.14.1, NSIS 3.11 and GCC 14 for host tests. Install the corresponding packages for your platform. Set `ZIG` and `MAKENSIS` to their absolute executable paths if they are missing from PATH. The build can also find the `ziglang==0.14.1` Python package. For an unpacked NSIS distribution, set `NSISDIR` to its data directory.

    python3 ime/build.py --tests
    python3 ime/test.py

The installer is `ime/dist/Seam-Setup.exe`. The installer loads the correct native DLL for Windows x86, x64 or ARM64, plus the 32-bit DLL on 64-bit Windows. Its files go to Program Files\Seam Input Method. The same data file is shared across supported processes through a read-only mapping. The DLL checks the exact file size and SHA-256 digest before using it.

To build fewer targets or run instrumentation separately, use the commands below.

    python3 ime/build.py --arch x64 --no-setup --tests
    python3 ime/test.py --sanitize --jobs 2
    python3 ime/build.py --data-only

`test.py` uses the native `c++` compiler, or the executable in `CXX`. AddressSanitizer and UndefinedBehaviorSanitizer require a compatible host compiler and runtime. Build stamps use content hashes. A clean rebuild can use a separate `--out` directory.

## Windows validation

For a quick check of an installed copy, extract the optional `Seam-Windows-Check.zip` and double-click `Check Seam.cmd`. It chooses the native architecture and runs the three tests in a private session. Leave the keyboard and mouse idle until the results appear. See the [English and Chinese instructions](packaging/Windows%20checks.txt). The check is separate from the keyboard and does not change the installation.

To make the Windows bundle, the source archive and these optional checks after a full build with `--tests`, run the following at the repository root.

    python3 ime/tools/bundle.py --checks

The `--tests` switch places three optional test programs in each architecture's build directory. They are excluded from the installer. The service test opens an isolated window and redirects its preference to a temporary test key. The live probe creates a private TSF document and checks the host's actual edit and composition interfaces. A return value of 77 means that the host lacks a required interface. Run the read-only registration probe after installation.

On a Windows x64 test machine, from the source root in PowerShell, run the following after building the test targets.

    $folder = (Resolve-Path .\ime\dist\x64).Path
    & "$folder\service.exe" "$folder\Seam.dll"
    & "$folder\service.exe" "$folder\Seam.dll" demo
    & "$folder\live.exe" "$folder\Seam.dll"
    & "$folder\registration.exe"

For x86 substitute `x86` and `Seam32.dll`. For native ARM64 substitute `arm64`. The optional `demo` argument shows a scripted test document. Its key display only contains strings fixed in `tests/demo.hpp`. Only the registration probe needs an installed copy. The demo and test hosts are excluded from setup. Real application testing should include Notepad, a browser text area, switching fields, moving the caret, undo, request denial, password input, rapid typing and uninstalling while files are in use. See [test results](EVALUATION.md) for which checks were possible here.

## Data and UI provenance

The ordinary build uses the checked-in `ime/assets/semantics.bin`, `ime/assets/proof.json.gz` and `ime/win/ui.hpp`. Recreating these optional inputs requires additional tools. Third-party notices and full license texts are in [THIRD_PARTY_NOTICES.txt](../THIRD_PARTY_NOTICES.txt) and in the installed `Notices.txt`. The Transformer metadata and original notice also remain inside the data file.

- [msime/pinyin-ime-keystroke-reranker-8M](https://huggingface.co/msime/pinyin-ime-keystroke-reranker-8M) is repacked into a SIMD layout by `pack.py`. The original Apache-2.0 model is included in `resources/model`. The dictionary and informal vocabulary use 万象词库, wordfreq, jieba, the Crow Chinese Slang Dictionary and Universal Dependencies English Web Treebank. See the individual licenses and modification notes.
- The English model of verb forms, part-of-speech tags, word pairs and initial commas was built from Universal Dependencies English Web Treebank r2.16 (CC BY-SA 4.0). To regenerate it, run `python3 resources/tools/inputs.py english --directory vendor` followed by `python3 ime/tools/proof.py vendor/en_ewt-ud-train.conllu`. No personal text is used.
- The semantic index uses [BAAI/bge-small-zh-v1.5](https://huggingface.co/BAAI/bge-small-zh-v1.5) and the [Xenova ONNX conversion](https://huggingface.co/Xenova/bge-small-zh-v1.5), MIT. For regeneration put [the quantized model](https://huggingface.co/Xenova/bge-small-zh-v1.5/resolve/75c43b069aac4d136ba6bc1122f995fedcfd2781/onnx/model_quantized.onnx) at `encoder/encoder.onnx` and [the vocabulary](https://huggingface.co/BAAI/bge-small-zh-v1.5/resolve/7999e1d3359715c523056ef9478215996d62a620/vocab.txt) at `encoder/vocab.txt`. The script verifies both files. The precomputation used jieba 0.42.1, NumPy 2.5.5 and ONNX Runtime 1.24.4. Run `python3 ime/tools/semantics.py encoder /path/to/jieba/dict.txt`. PCA results can differ slightly across numerical libraries.
- The popup adapts [tweakcn Nature](https://tweakcn.com/r/themes/nature.json) for light and dark Windows themes, plus Windows high-contrast colors. It uses ten [Phosphor Icons](https://phosphoricons.com/) from `@phosphor-icons/core` 2.1.1. Run `python3 ime/tools/ui.py` on Linux with librsvg and GdkPixbuf installed to regenerate native icon masks and colors. The program does not load fonts, scripts or web assets over the network.
