# Source and resource notes

The normal build reads its model and dictionaries from the repository. The guide includes two screenshots of the scripted test editor. Windows executables, installers, build caches, other test captures, optional evaluation corpora and temporary inputs are excluded from source control.

| Material | Included sources and terms |
| --- | --- |
| Pinyin ranking | [msime 8M](resources/model/README.md), [Apache 2.0](resources/model/LICENSE), [training attribution](resources/model/NOTICE). The original graph, metadata and vocabulary are included. The native build reorganizes the parameters and preserves the notice and metadata. |
| Context | The derived semantic index uses [BGE-small-zh-v1.5](ime/licenses/bge-MIT.txt), MIT. Its ONNX encoder is only needed for regeneration. |
| Pinyin and word classes | Adapted 万象 entries are under [CC BY 4.0](resources/assets/wanxiang-license.txt). Jieba tags are under the [MIT license](resources/assets/jieba-license.txt). |
| English frequencies and informal expressions | Wordfreq data, the Crow slang adaptation, UD English Web Treebank adaptations and their relevant share-alike terms are described in [the dictionary notice](resources/NOTICE.txt). The adapted CC BY-SA 4.0 resources retain those terms. |
| Interface and runtime | See the [Phosphor](ime/licenses/Phosphor.txt), [tweakcn](ime/licenses/Tweakcn.txt), NSIS, libc++, libc++abi and libunwind notices in [ime/licenses](ime/licenses). |

[The consolidated notices](THIRD_PARTY_NOTICES.txt) include credits, source URLs and revision identifiers. The installer ships a copy. Keep the attribution, modification notes and applicable licenses when redistributing these materials. Original project source has no separate open-source license grant in this snapshot. The third-party licenses remain in effect for their respective materials.

See [Data and UI provenance](ime/README.md#data-and-ui-provenance) for optional regeneration. The checked-in .ort, .gz, .bin, .ico and .bmp files support offline predictions or native Windows resources. Build-time Python scripts can fetch pinned public resources only when run explicitly.
