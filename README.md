# モンキー・アイランド シリーズ 日本語化プロジェクト

モンキー・アイランド（Monkey Island）シリーズを日本語で遊べるようにする、非公式のファンメイド日本語化プロジェクトです。
Steam 版に対応しています。開発元・販売元とは関係ありません。

- サイト（作品の紹介・入れ方）: https://higesho.github.io/monkeyisland-ja/
- ダウンロード: [リリース](https://github.com/higesho/monkeyisland-ja/releases)

## 作品一覧

| 作品 | 状態 | ダウンロード |
|---|---|---|
| [モンキー・アイランドの秘密：スペシャル・エディション](https://higesho.github.io/monkeyisland-ja/mi1/)（The Secret of Monkey Island: Special Edition） | 公開中 | [MonkeyIsland1_JP.zip](https://github.com/higesho/monkeyisland-ja/releases/tag/mi1-v1.0) |
| [モンキー・アイランド2 ルチャックの復讐：スペシャル・エディション](https://higesho.github.io/monkeyisland-ja/mi2/)（Monkey Island 2 Special Edition: LeChuck’s Revenge） | 公開中 | [MonkeyIsland2_JP.zip](https://github.com/higesho/monkeyisland-ja/releases/tag/mi2-v1.0) |
| [モンキー・アイランドの呪い](https://higesho.github.io/monkeyisland-ja/mi3/)（The Curse of Monkey Island） | 公開中 | [MonkeyIsland3_JP.zip](https://github.com/higesho/monkeyisland-ja/releases/tag/mi3-v1.0) |
| [エスケープ・フロム・モンキー・アイランド](https://higesho.github.io/monkeyisland-ja/mi4/)（Escape from Monkey Island） | 公開中 | [MonkeyIsland4_JP.zip](https://github.com/higesho/monkeyisland-ja/releases/tag/mi4-v1.1) |

入れ方と外し方は、サイトをご覧ください。
パッチは、ゲームのファイルを書き換えません。配布物には原作のプログラムやデータは入っていません。

## ソース

- `src/mi1/`: モンキー・アイランドの秘密：スペシャル・エディション（`XINPUT1_3.dll`）
- `src/mi2/`: モンキー・アイランド2 ルチャックの復讐：スペシャル・エディション（`XINPUT1_3.dll`）
- `src/mi3/`: モンキー・アイランドの呪い（`winmm.dll`）
- `src/mi4/`: エスケープ・フロム・モンキー・アイランド（`dinput.dll`）

Visual Studio 2022 の `build.bat` でビルドします。訳文と文字のデータは入っていないので、ビルドしただけの DLL では日本語になりません。
DLL は、プログラムの中の位置を固定値で持たず、起動時にパターン（`sigs.h`）で探します。

## ご意見・誤訳の報告

誤訳や不自然な訳に気づいたら、Issues で教えてください。

## クレジット・権利

- Monkey Island シリーズの権利は原作の権利者にあります。ゲームの画像・文章の権利は原作の権利者にあります。
- 日本語の文字に、コーポレート・やわ明 ver3、Klee One、BIZ UDPゴシック、BIZ UD明朝（どれも SIL Open Font License 1.1）を使っています。
- 関数の差し替えに [MinHook](https://github.com/TsudaKageyu/minhook)（BSD 2-Clause License）を使っています。
- 自作のソースは MIT License です。
