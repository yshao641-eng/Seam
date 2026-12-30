# Seam

**English** | [简体中文](README.zh-CN.md)

> **One keyboard. Two languages. No manual switching.**

Seam is an experimental, context-aware input method for Windows with a simple ambition: make switching languages as natural as switching thoughts. Write English, type Chinese in Pinyin, and mix both in the same sentence without deliberately changing keyboards. The engine works locally, placing its best interpretation directly into the application you are typing in.

## Why Seam?

Most bilingual workflows force you to think about the input method before you think about what you want to say. Seam aims to reverse that: the keyboard should adapt to your writing, not the other way around.

- **Mixed-language input:** English and lowercase Pinyin in one continuous writing flow.
- **Context-aware interpretation:** use nearby text to resolve ambiguous readings, including up to four preceding paragraphs.
- **Inline writing assistance:** spelling, grammar, capitalization, spacing and punctuation suggestions, with optional alternatives.
- **Local-first design:** no account, API key, subscription or internet connection required by the keyboard.
- **Native Windows integration:** designed around the Text Services Framework, rather than a separate editor.

## A glimpse of the experience

| Type | Intended result |
| --- | --- |
| `dahaixianfanxiaochitang` | 大海掀翻小池塘 |
| `woxiangdayumaoqiule` | 我想打羽毛球了 |
| `i dont want to eat shuijiao` | I don't want to eat 水饺 |
| `she dont like it` | She doesn't like it |

## First release · Windows beta

The first completed build is based on the Duet 4.0 beta, now named Seam. The original installer still displays the Duet name. It targets Windows 10 (1607+) and Windows 11, with x86, x64 and ARM64 libraries. This is an **unsigned experimental beta**, not a production-ready replacement for your keyboard.

1. Add Chinese (Simplified, China) with Basic typing in Windows language settings.
2. Extract the Windows installer package and run the setup only if you trust the source. Administrator approval is required to register the input service.
3. Select the keyboard using Win + Space. Use Esc to restore an active correction, or F2 to see alternatives. Switch back to your ordinary keyboard for sensitive information or unsupported apps.

## Engineering and verification

The completed beta passed **840 regression checks** (487 language decoding, 164 context and alternatives, 189 automatic writing). These are regression cases, not a claim of accuracy on unseen writing. Installation and removal were tested under Wine. The native Windows experience and compatibility across applications remain unverified; the current beta can fail to convert input in some environments.

Context is enabled by default and can read up to 2,048 UTF-16 units preceding the caret in the same field. It can be disabled with Ctrl + Shift + F12. The documentation describes local processing and no saved typing history. Password and other private field recognition depends on the host application.

## Vision

A language-agnostic writing layer that understands intent rather than forcing users to manage modes. Better mixed-language segmentation, robust native compatibility, transparent correction controls and independently reproducible testing are the next priorities.

If this is a problem you care about, star the project and follow its development.

## Source and architecture

- `ime/` — native Windows TSF service, C++ input engine, packaging and regression tests.
- `duet3/` — model weights, vocabulary assets, offline input engine utilities and training-data preparation tools.
- [Build and test instructions](ime/README.md) · [Evaluation](ime/EVALUATION.md) · [Third-party notices](Notices.txt).

The source snapshot retains the original internal Duet names for reproducibility. [Download the Windows beta](https://github.com/yshao641-eng/Seam/releases/tag/v4.0.0-beta).
