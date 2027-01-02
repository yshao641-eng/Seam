# Seam 4.1 beta 4 verification

This unsigned Windows keyboard was built and tested on Linux. The x64 Windows DLL was exercised through Windows interfaces in a simulated editor under Wine. Firefox and Word on a native Windows desktop still need direct verification.

## Typing and editing

| Group | Passed | Coverage |
| --- | ---: | --- |
| Language detection and decoding | 487 / 487 | English, mixed text, Pinyin, colloquial vocabulary, neighboring keys, apostrophes and literal input |
| Context and alternatives | 181 / 181 | Earlier paragraphs, topic changes, homophones, mixed-language names, numeral and classifier boundaries |
| Automatic writing | 371 / 371 | Literal spaces, joined languages, short particles, cities, dates, grammar, punctuation and addresses |
| Correction, recovery and search | 335 / 335 | English and Chinese alternatives, individual characters, dragged ranges, saved phrases, spelling edits, slow predictions and queries |

These 1,374 targeted checks include examples used during development. Some accept multiple reasonable readings. Spaced and unspaced cases include references to English apps, ordinary nouns, product names followed by Chinese verbs and an English word that should stay intact. Separate tests exercise 20,000 generated decoder operations and 25,000 writer operations, context limits, cancellation and clearing. The quantized network is checked against five reference scores with a tolerance of 0.01 per token. The portable suite also passed under AddressSanitizer and UndefinedBehaviorSanitizer.

The new checks cover isolated `a` → 啊, `le` and `LE` → 了, `quzikuang` → 取字框, `xi'an` → 西安 and `xianshiwodeguxiang` → 西安是我的故乡. Counterexamples include “I need a book”, “Bluetooth LE”, “I live in Xi'an”, 曲子, 这条线, 现在 and 显示. The clock examples include 二零零零年零时零分 as well as separate checks for 年龄, 零食 and a score in points. Technical nouns retain their ranking inside a longer sentence, as in 你们的取字框怎么用 and 这个取字框有 bug. The shorter spelling quzi still gives 曲子.

For the same input, `shuimulaoshifayu`, the previous text “老师叫水木，教的是法语。” produced 水木老师法语. After switching topics to jellyfish development, it produced 水母老是发育. In three more documents, `xiaoyulaoshi` yielded 小雨老师, 小宇老师 and 小鱼老师 based on the name in the preceding sentence. The simulated editor produced the expected readings both when Space arrived immediately and when the model had time to finish. The old context preference is ignored. Ordinary fields automatically use up to 2,048 preceding UTF-16 units across the current and four previous paragraphs. Tests also cover private text and a host that refuses the read. These tests used no saved entry.

An unfamiliar name can still need an edit. Without a previous mention or saved entry, `wozaixuefayuwojiaoshuimu` ended in 我叫水母. In a separate test, changing the last word to 水木 preserved the rest of the sentence and its final punctuation. Choosing Save for just that word would also affect `shuimu` on its own. Choose Save for the whole six-character phrase if you prefer to keep 水母 as the usual reading.

The correction tests also cover a longer sentence containing the saved phrase and a longer dictionary entry that could hide a shorter word. For example, selecting text containing 教室里 still allows a change from 教室 to 教师 without losing 里.

## Larger public samples

These measurements use the beta 4 engine. They score a fixed collection of examples and do not predict an individual writer’s accuracy.

The Pinyin test uses a fixed sample of lowercase, full-spelling clauses from the public metasequoiaime/chinese-ime-lm evaluation set. Each result is the first prediction. Scoring requires the entire clause to match the reference. A correct alternative can still count as a miss. The noisy set changes one internal key by swapping, repeating, omitting or substituting a neighboring letter. A short clause was omitted from the noisy set. These sets have been inspected during development.

| Pinyin clauses | Without context | Context where supplied |
| --- | ---: | ---: |
| Original spelling | 862 / 1,150 | 875 / 1,150 |
| One simulated error | 766 / 1,149 | 783 / 1,149 |

Of the 560 original clauses with preceding text, context changed 20 misses to matches and 7 matches to misses. With a simulated error, it fixed 22 and lost 5. Earlier text can help rank readings such as 鲤鱼 and 俚语. Local phrasing and topic changes still matter. The regression tests include a transposed initial syllable and an extra key that can resemble English words.

If a prediction takes too long, Seam compares a smaller set of readings using word frequency, grammar and meaning. We forced this path on the same samples. Without preceding text it matched 686 of 1,150 clean clauses and 392 of 1,149 clauses with one error. With preceding text where supplied, it matched 693 and 396 respectively. The forced test does not measure how often the fallback runs during normal typing.

The same fast path passed 170 of the 181 context and alternatives checks. For example, after a paragraph about English dialects, `liyuyaozenmefanyi` now produces 俚语要怎么翻译 even if Space arrives early. Some homophones still need correction. In a reception example, it predicted 收到 instead of 受到 before 礼遇. The full model passed all 181 cases.

To check for unwanted changes to English words, we also forced the fallback on 3,223 distinct lowercase words with at least seven letters. Eight changed. We then swapped the fourth and fifth letters of words at least eight letters long and omitted swaps of identical letters. The fallback changed 3 of those 2,170 misspelled inputs.

The English checks use 3,728 sentences from the Universal Dependencies English Web Treebank. The language detector preserved 3,673 exactly and changed only case or apostrophes on the other 55. With the full writing pass enabled, 2,971 stayed identical, 644 changed in case, spaces or apostrophes, 47 changed in punctuation and 66 had other differences. The differences include both corrections and mistakes.

On 1,212 synthetic English two-word examples, the clean final word survived 1,197 times. After an internal typing error, the expected last word was recovered in 944 cases, ignoring case. The breakdown was 249 / 307 neighboring letters, 254 / 290 transpositions, 240 / 289 extra letters and 201 / 326 missing letters.

## Windows integration

The x64 Windows DLL test loads its COM factory, activates the TSF key event sink and uses a simulated text store. The store supplies selections, input scopes and edit locks. Test preferences are redirected to a temporary registry key. The test and recording use fixed strings. They never send keystrokes to another app. The simulated editor tests ran in English light, English dark and Chinese light modes.

- A real space remains in the text buffer after 你好 and between Chinese phrases. Backspace removes the gap, and two spaces after Chinese stay visible. The optional Join Pinyin preference can be changed in the panel or by keyboard.
- A quick tap of left or right Shift confirmed the current text and closed its hint. It added no space or newline and preserved an earlier Space, including one still waiting for a prediction. Uppercase letters, long holds, repeats, Shift + Space, loss of focus and a switch to a password field were checked separately. Short and long hints both measured 226 × 34 pixels at 100% scaling. After a 2.8-second pause the hint was gone. A layout change kept it hidden. The next letter brought it back, and Shift confirmed the new reading.
- Typing `shade` retained the English word. Tapping Ctrl, then pressing ↓ and Space produced 啥的. The same alternative worked after a space and when revisiting the selected word “Shade” in an existing sentence.
- Tapping either Ctrl key opened review. The simulated editor received both the press and release. The tests covered long holds, repeats, modifier combinations, focus changes, changed selections, protected fields and a quick tap just after Space. Ctrl+C, Ctrl+V, Ctrl+X, Ctrl+A, Ctrl+Z, Ctrl+Y, Ctrl+arrows, Ctrl+period and F2 passed through. The right and left arrows selected the first and last words in the panel. A second Ctrl tap applied explicit changes. Esc discarded them.
- Word editing was exercised both on a live phrase after Space and on a selection in a sentence. The draft changed 水母老是发育 to 水木老师法语 using Space three times, retaining punctuation and spaces. Esc discarded a draft. After Save and Apply, the full spelling recalled the corrected phrase while shuimu alone still produced 水母. Tests also covered forgetting, revising an unsaved draft and a host that renders its own choices.
- The tests selected a single character in the middle of a phrase and dragged over adjacent characters in either direction. In 二零零零年龄是零分, choosing 零时 for 龄是 and tapping Shift produced 二零零零年零时零分. The outer characters stayed in place. Dragging across 老是发育 in 水木老是发育 also offered 老师法语 as one replacement. Replacing 线 with 西安 also worked. The spelling editor hides Convert until the keys change. Its Back action leaves the draft intact.
- URL, search and incremental search fields accept Pinyin after selection of an existing address. The test verifies zero prior-text and selection reads, immediate Enter forwarding, literal address recovery after a preview, Backspace within a path, a query ending with a question mark and a private flag combined with each scope.
- If an editor delays a write lock, opening and closing the correction panel reuses the pending request. A separate test drops the request and confirms a retry can still update the text. A late request after focus moves is rejected.
- Other checks cover rapid input, a long unrecognized fragment, spelling hints, reading a short selection, changing two characters inside a phrase, saving and forgetting a name, editing keys, host-rendered alternatives, rejected edits and loss of focus. Protected, disabled and read-only fields are exercised separately.

All simulated editor checks also passed in a second x64 test DLL with about 500 ms of delay to predictions for runs with at least four letters. The delay is confined to that testing build.

The demonstration uses the x64 release library with a simulated host and screen capture active. The host measures dispatch time including queued edits. Background predictions can finish later. Native Windows responsiveness may differ.

Seam prepares the entire popup before displaying it, with a GDI fallback. The virtual display still captured a black rectangle for two frames during the name correction in the full-length recording. Those two frames and the blank screen after the test closed were removed from the video. Check popup transitions and font scaling on a physical Windows desktop.

Firefox can report its address bar as an IS_URL field. The old exclusion for that scope also blocked ordinary searches. This version accepts the current query and defers to the host for protected scopes. Other browsers and custom controls may expose different scopes. The tests model the interface contract. They cannot verify the behavior of a particular Firefox build.

The live Windows Text Services Framework probe opened a document under Wine. It found the insertion interface but could not get ITfContextComposition. It reported code 77 and skipped the live composition check. The simulated editor passed, including rapid input immediately after Space.

## Installer

A second build from an extracted source archive passed the portable tests and reproduced all three Windows DLLs, the dictionary and model data, metadata, guide and notices byte for byte.

The unsigned installer contains x86, x64 and ARM64 libraries. All three matched the build byte for byte after extraction, as did the dictionary and model data, metadata, notices and guide. Each DLL passed checks for the target architecture, the four COM exports, system library imports, ASLR and non-executable data protection.

In a disposable offline virtual machine running x64 Wine with 32-bit support, the installer placed the expected files under Program Files. The 32-bit and 64-bit COM activation and language profile checks passed. A second installation was blocked. Uninstalling removed the test profile entries, files, preferences and saved name while preserving an unrelated file and registry value. This exercise covered silent installation and removal. Native Windows security prompts and installation on an ARM64 device still need testing.

The optional diagnostic tool ran against the installed copy. It returned 0 for registration, 0 for the simulated editor and 77 for live composition because Wine lacked the interface above.

After installation, you can extract the separate `Seam-Windows-Check.zip` and run `Check Seam.cmd` as a regular user. It tests registration, the simulated editor and live composition. It does not operate Firefox, Word or another writing app.

## Real Windows checks still needed

1. In a blank Notepad document, select Seam and type nihao, Space, woaini. Check for 你好 我爱你. Delete a trailing space, type without spaces and switch fields. Type xi'anshiwodeguxiang and tap Shift. Expect 西安是我的故乡 with the hint closed. Then type shade in a blank field and use Ctrl, ↓, Space in sequence for 啥的.
2. In a normal Firefox window use Ctrl + L to select an existing address. Type nihao, pause, then type .com. Confirm the preview changes from 你好 to nihao.com. Press Esc to leave the field. Check a fresh search, a web form and a field marked private separately. There is no need to submit a real search.
3. In Word, select a short word and tap Ctrl. Change a character and tap Ctrl again to apply it. Check that the surrounding formatting, selection, Undo and focus behave as expected. Repeat with rapid typing, arrow keys and app shortcuts. Select 二零零零年龄是零分, tap Ctrl, drag across 龄是, press Space on 零时, then tap Shift.
4. If you need your saved phrases, follow the backup steps in the guide first. Switch keyboards, close writing apps and check uninstall, reboot and reinstall on each Windows architecture in use.

## Known limits

Ambiguous English words, unfamiliar slang and names can still be misread. A long run with an unknown fragment or several errors may stay in Latin letters. Space can resolve a live word. To revisit committed letters, select the word and tap Ctrl. An editor may intercept modifier events or decline to supply a selection. The live spelling also has an Edit button. Large selections, multiple lines, protected fields and existing addresses are excluded from selection review. Saved entries can take priority over other words with the same reading. A hint displays the tail of long input. Review may be limited by how the host handles Ctrl and Shift. The optional panel provides up to eight alternative Chinese readings for eligible Latin spellings. Some words have none.

## Reproduce

    python3 ime/test.py
    python3 ime/test.py --sanitize --jobs 2
    python3 ime/build.py --tests

The Windows validation section of `ime/README.md` in the source archive describes the test programs. The optional larger evaluation uses public data downloaded separately from the normal offline build.

    python3 resources/tools/inputs.py evaluation --directory vendor
    python3 resources/tests/sample.py vendor bench
    python3 resources/tests/noise.py bench
    python3 ime/tools/evaluate.py bench
    python3 ime/tools/evaluate.py bench --fallback
    python3 ime/tools/writing_eval.py bench
