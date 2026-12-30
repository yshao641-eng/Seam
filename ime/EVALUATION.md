# Duet 4.0 beta verification

This is an unsigned Windows keyboard beta. The keyboard, its models and the test host run locally. The tests below exercise the shipped implementation and public samples. They do not establish compatibility with every Windows application or guarantee that a word will be corrected.

## Typing checks

| Group | Passing checks | What the check covers |
| --- | ---: | --- |
| Language detection and decoding | 487 / 487 | English, mixed text, Pinyin, informal words, neighboring keys, apostrophes and literal input |
| Context and alternatives | 164 / 164 | Earlier paragraphs, topic changes, homophones, mixed-language names, numeral and classifier boundaries |
| Automatic writing | 189 / 189 | The text visible without choosing candidates, timing of corrections, optional literal spelling, capitalization, grammar, punctuation, URLs and email addresses |

These 840 regression checks include examples used to develop the keyboard. Some checks accept multiple reasonable readings. A passing check on this set does not measure accuracy on new conversations. The native safety tests also cover 20,000 generated decoder edit operations and 25,000 writer operations, context limits, cancellation and clearing. The quantized network is checked against five reference scores from the original model with a tolerance of 0.01 per token.

## Windows integration

The x64 COM DLL was loaded under Wine into an isolated editor implementing the TSF interfaces. It was tested with light and dark settings. The checks cover silent inline replacement, normal Enter and navigation, Space with an unfinished prediction, rejection of a stale edit after a focus switch, restricted input scopes, edits denied by the host, selection movement, paragraph bounds, user preference changes, F2 alternatives and COM lifetime. Both Duet-rendered and host-rendered candidate lists were exercised. The demo shows a fixed sequence of simulated keys and the text returned by that DLL, including six checked lines. The demo window is test software and is excluded from installation.

The separate live document probe exited with status 77 because the installed Wine TSF manager lacks ITfContextComposition. **Typing in native Windows applications has not been verified.** A real Windows app may draw its own composition indicators, intercept shortcuts, reject an edit, or withhold nearby text. The first real-device checks should include Notepad, a browser text area, a messaging app, focus changes, undo and a password field.

The x86, x64 and ARM64 DLLs have the expected PE architecture, four COM exports, icon and version resources, ASLR and non-executable data support. The builds use the same checked model file. Their import lists contain only Windows OS and runtime components.

The installer ran in an isolated x64 guest under Wine with 32-bit support. Both x86 and x64 probes activated the installed COM service and found its language profile. We compared the installed libraries, model and documentation with the release files, checked that a duplicate installation was blocked and then uninstalled. The service registrations, installed files and context preference were removed. An unrelated file and an unrelated preference survived. Wine implements only part of TSF, so these tests cannot confirm that the keyboard appears in the native Windows switcher.

The portable suite also passed under AddressSanitizer and UndefinedBehaviorSanitizer on Linux. In separate CPU emulation runs, the 32-bit x86 and ARM64 Linux builds each passed 12 context and 15 writing checks. An offline rebuild from the source archive reproduced the x64 Windows DLL, data file and generated header byte for byte.

## Responsiveness in the test editor

In one timed run of the six demo lines under Wine, the first key took 237 ms including startup. The next 140 letters had a median handling time of 1.0 ms and a 95th percentile of 19.3 ms. The 12 spaces and punctuation marks took a median of 2.6 ms and a maximum of 117.5 ms, including any wait for a deferred Space. These figures exclude redraws, Enter and the separate 135 ms pause before an inline prediction starts. They describe this particular test host. Actual response time will depend on the computer and application.

## English writing on public samples

We replayed 3,728 sentences from [Universal Dependencies English Web Treebank r2.16](https://github.com/UniversalDependencies/UD_English-EWT/tree/r2.16). These are the 1,727 remaining sentences of the shuffled test split after setting aside 350 and all 2,001 development sentences. Only the training split supplied the new word, grammar and punctuation counts. Changes in the evaluation sentences have been inspected while improving the keyboard.

| Visible result | Sentences |
| --- | ---: |
| No change | 2,962 |
| Only case, spaces or straight apostrophes changed | 653 |
| Other punctuation changes without changing the letters or digits | 47 |
| Other changes, including spelling and agreement edits | 66 |

These are counts of differences. The source contains informal writing, errors, names and punctuation conventions. Some edits are corrections and others may be unwanted. The test does not assign a grammar accuracy score. In particular, homophones, proper nouns, idioms, code, sentence fragments and unusual punctuation remain ambiguous.

A second check selects a lowercase word of 5–14 letters from each eligible test sentence and keeps one preceding English word as context. One interior typo is simulated with seed 48071. The last output word is compared with the original word, ignoring case. A changed ending or a corrected error already in the source can count as a mismatch. The count of clean words retained is a parallel check on the original two-word samples.

| Simulated error | Last word restored | Clean word retained |
| --- | ---: | ---: |
| Extra repeated key | 240 / 289 | 285 / 289 |
| Omitted key | 203 / 326 | 323 / 326 |
| Adjacent keyboard key | 249 / 307 | 303 / 307 |
| Transposed pair | 254 / 290 | 286 / 290 |
| All | 946 / 1,212 | 1,197 / 1,212 |

For example, the service can distinguish a weak Pinyin guess from a probable English misspelling. It can still leave a typo untouched when the mistyped string is itself an ordinary word.

## Pinyin with and without earlier text

The source was [Chinese-IME-LM, sentences-ctx-v1](https://github.com/metasequoiaime/chinese-ime-lm/tree/b51c40196a962b1242addc0744b23ff945e75e93/eval/sentences-ctx-v1). This benchmark uses full lowercase alphabetic Pinyin clauses from KdConv, CrossWOZ and RiSAWOZ with at most 96 letters. The longest sampled input is 56 letters. We used shuffle seed 2026 and reserved 300 clauses for development. The noisy sample uses seed 8172 and rotates through neighboring keys, a transposition, a missing key and an extra repeated key. One short clause is excluded.

These scores compare the top Chinese reading with a single reference for the whole clause, before the separate writing and punctuation pass. A different plausible reading is counted as a miss. Only 560 clauses have usable prior text. The other clauses contribute the same result to both columns.

| Sample | No prior text | Prior text supplied when available |
| --- | ---: | ---: |
| All clean clauses | 862 / 1,150 | 875 / 1,150 |
| Clean clauses with prior text | 430 / 560 | 443 / 560 |
| All clauses with one typo | 767 / 1,149 | 784 / 1,149 |
| Clauses with one typo and prior text | 386 / 560 | 403 / 560 |

Earlier text improved 20 clean readings and worsened 7. It improved 22 readings with a simulated typo and worsened 5. A strong recent topic can still lead to a wrong choice. The sample contains no English segments. These public samples have been examined during development and could overlap with upstream training data. These comparisons help diagnose changes. Personal writing may produce different results.

## Reproduce the checks

The source archive includes the data and fixtures for ordinary builds and all 840 regression checks. See ime/README.md for the toolchain, Windows test commands and data licenses. Run these at the archive root.

    python3 ime/test.py
    python3 ime/test.py --sanitize
    python3 ime/build.py --tests

The larger comparison is optional. Its first command downloads only the pinned public evaluation data and checks the hashes. The remaining commands work offline.

    python3 duet3/tools/inputs.py evaluation --directory vendor
    python3 duet3/tests/sample.py vendor bench
    python3 duet3/tests/noise.py bench
    python3 ime/tools/evaluate.py bench
    python3 ime/tools/writing_eval.py bench
