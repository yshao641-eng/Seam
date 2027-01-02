<div align="center">
  <img src="ime/assets/seam.svg" width="86" alt="Seam">
  <h1>Seam</h1>
  <p><b>Make the language switch obsolete.</b><br><sub>One keyboard. Two languages. A single stream of thought.</sub></p>
  <p>想写中文就打拼音，想写英文就继续打。</p>
  <p><b>Windows 10 &amp; 11</b> · <b>English + 简体中文</b> · <b>Offline</b> · <b>4.1 beta 4</b></p>
  <p><a href="https://github.com/yshao641-eng/Seam/releases/tag/v4.1.0-beta.4"><b>Download Windows Beta 4</b></a> · <a href="README.zh-CN.md">简体中文</a> · <a href="#try-it">Try it</a> · <a href="ime/EVALUATION.md">Test results</a></p>
</div>

## The keyboard should follow your mind, not the other way around.

Every time you switch input methods, software asks you to interrupt a thought simply because it changed language. Seam is built around a different premise: the keyboard should understand the flow of a sentence instead of forcing the human to manage language modes.

**The ambition is a language-agnostic writing layer. English and Pinyin on Windows are the first frontier.**

| Native by design | Intelligence on-device | Built to be tested |
| --- | --- | --- |
| C++ · Windows TSF | 8M-parameter local Transformer · 98K-term semantic index | 1,374 automated checks in Beta 4 |
| Inline composition in supported apps | No account, API key or inference server | [Engineering evidence](ime/EVALUATION.md) · [Architecture](ime/README.md) |

![Seam's native correction panel](ime/assets/review.png)

Seam is an experimental Windows keyboard that reads English and tone-free Pinyin in the same sentence. It works through the Windows Text Services Framework. In supported apps, your words change in place as you type or pause. Choosing from a list is optional.

| Keystrokes | What the test editor produces |
|:---|:---|
| `nihao woaini` | 你好 我爱你 |
| `nihaowoaini` | 你好我爱你 |
| `a` · `le` · `quzikuang` | 啊 · 了 · 取字框 |
| `xi'an` · `xianshiwodeguxiang` | 西安 · 西安是我的故乡 |
| `a good idea` · `I live in Xi'an` | A good idea · I live in Xi'an |
| `wojintianyoumeeting` | 我今天有 meeting |
| `i dont want to eat shuijiao` | I don't want to eat 水饺 |
| `woxiangdayumaoqiule` | 我想打羽毛球了 |
| `hello,how are you?` | Hello, how are you? |

**The same four letters can mean four different things.** Type `liyu` after a paragraph about fishing and Seam can offer 鲤鱼. Write about dialects and it can choose 俚语. At a state banquet it may mean 礼遇. In a discussion of benefits, 利于 may fit better.

## Try it

1. Enable **Chinese (Simplified, China)** with Basic typing in Windows language settings. Keep your display language.
2. If Seam is already installed, switch keyboards, uninstall Seam Input Method and restart Windows. Uninstalling clears saved words and settings for the uninstalling account.
3. [Download Beta 4](https://github.com/yshao641-eng/Seam/releases/tag/v4.1.0-beta.4) or build from source. The unsigned beta requests administrator approval to register the input service.
4. Reopen your editor or browser. Click the language indicator on the Windows taskbar and select **Seam · English + 拼音**. Start with a blank document and type `nihao`.

**Tap Shift** to accept the current text and hide the spelling hint, without adding a space or sending the message. The hint stays the same width as you type. Long spellings show their last letters. Tap **Ctrl** to see the full entry.

**Space** leaves a visible gap after Chinese by default. To use spaces between Pinyin syllables, tap **Ctrl** during a phrase, click **Keep spaces** to switch to **Join Pinyin**, then tap **Ctrl** again. **Shift + Space** forces a gap in either mode. **Enter** reaches the app immediately and can send a chat message.

In a normal Firefox window, try **Ctrl + L** and type `nihao`. When Windows marks the field as a URL or search box, Seam can convert the query to 你好. Continue with `.com` and it restores `nihao.com`. The keyboard avoids reading existing addresses or adding sentence punctuation in these fields. A private flag always takes precedence.

## Correct a word

Tap either **Ctrl** key by itself, or click **Edit** beside the spelling. Already moved on? Select the mistaken word or phrase in the document and tap **Ctrl**. The panel infers the reading when the original keys are unavailable.

Press and release Ctrl within 450 ms. Holding it or using another key with it leaves shortcuts such as Ctrl+C and Ctrl+V available. If an app handles Ctrl itself, click **Edit** while the word is still active.

**English and Chinese can share a spelling.** Type `shade` for the English word. For 啥的, tap **Ctrl**, then **↓**, then **Space**. You can do the same with a selected word. [See both readings](ime/assets/overlap.png).

If `shuimulaoshifayu` comes out as 水母老是发育, you can fix all three words in one pass.

1. Click **水母** in the top row and pick **水木** below it. Seam moves to **老是**.
2. Choose **老师**, then **法语**. To reuse this reading, click **Save** beside 水木老师法语. This saves a single phrase on your PC. You can still type 水母 for jellyfish.
3. Check the draft and tap **Ctrl** again or click **Apply**. **Esc** cancels.

You can also drag over adjacent words in the top row. For example, drag across 老是发育 and press **Space** on 老师法语. Tap **Shift** to apply. [See the two-word selection](ime/assets/phrase.png).

![Changing the last word to 法语 in the Windows test document](ime/assets/words.png)

- **Pick with Space.** Tap **Ctrl**, press **→** for the first word and press **Space** three times for the example above. Each press accepts the highlighted alternative and advances to the next word. Tap **Ctrl** to apply. **←** and **→** move through words and single characters, **↑**, **↓** or **Tab** change the choice and **Home** highlights the original.
- **Fix the middle.** Click any character in the row. For a grouped word, click it once and then click the character inside it. Drag across adjacent Chinese characters to replace them together. For example, in 二零零零年龄是零分 drag across 龄是, press **Space** on 零时 and tap **Ctrl**. [See the selection](ime/assets/range.png).
- **Change a name.** If the row shows words, choose **By character**. Click 清, choose 青, then change 风 to 峰. Click **Apply**. [See the character grid](ime/assets/review.png).
- **Forget a reading.** Open the saved phrase on its own by tapping **Ctrl**, click **Saved** and then **Apply**.
- **Edit the spelling.** Select a word, character or range and click **Edit keys**. Only that part changes. **Convert** appears once the spelling differs. Press **Enter** to convert or to go back if nothing changed. For unconverted letters, select them, tap **Ctrl** and click **Convert**.
- **Keep the original.** With the panel closed, **Esc** restores the current live spelling. **Ctrl + Shift + F11** turns the hint on or off while composing.

Use the taskbar language indicator or **Win + Space** to go back to another keyboard. See the [bilingual guide](ime/packaging/Read%20me.txt) for shortcuts, setup and removal.

## How it works

- **Find the language boundary.** A search over English words and Pinyin syllables looks for plausible switches inside a run of letters. You can still use spaces to help it.
- **Choose a reading.** A local 8-million-parameter Transformer ranks Chinese candidates. A semantic index of 98,000 terms brings earlier paragraphs into the decision.
- **Polish the sentence.** A separate English writing pass checks common typos, contractions, agreement, case and punctuation. A short recent phrase stays editable as later words arrive.

The keyboard runs without an account, network service or clipboard access. In ordinary fields it automatically considers up to 2,048 UTF-16 units before the caret in the same field, including up to four preceding paragraphs. URL and search fields use only the active query token. Review can inspect a selection of up to 96 UTF-16 units. Preferences and phrases you explicitly remember are stored locally in your Windows user registry in plain text. Standard private fields are excluded when the host identifies them. Use a regular keyboard for sensitive input in custom controls.

## Build and test

The ordinary offline build uses Python 3.12, Zig 0.14.1 and Unicode NSIS 3.11. Portable tests use a C++17 host compiler. Run from the repository root.

```sh
python3 ime/test.py
python3 ime/build.py --tests
```

The installer is written to `ime/dist/Seam-Setup.exe`. [Build notes](ime/README.md) cover the native probes, optional resources and toolchain. [Third-party notices](THIRD_PARTY_NOTICES.txt) identify the licensed models, data and components. See [redistribution notes](RESOURCES.md) before packaging a build.

## Where we are going

Seam is pursuing a world where language is an attribute of what you write, not a mode you have to select. The next milestones are reliable native Windows compatibility, more robust mixed-language segmentation, transparent corrections, and independently reproducible testing.

If this is the future of typing you want, **star the repository and help shape it with a small, reproducible example.**

## What still needs work

The beta can misread names, change an intended English word or leave a long mixed run unconverted. A slow prediction can miss a boundary when you type quickly. The completed Beta 4 passed 1,374 automated checks. The x64 Windows service passed a simulated editor test under Wine. Native Windows applications, including Firefox and Word, still need real-device verification. See [test results and known limits](ime/EVALUATION.md).

Found a wrong conversion? A short invented example helps. Include the keystrokes, expected result, actual result, Windows version and editor. Leave private messages, names and screenshots of sensitive text out of reports.
