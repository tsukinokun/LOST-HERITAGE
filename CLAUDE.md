# LOST HERITAGE

TsukinoEngine（`External/TsukinoEngine`、submodule）で作る、世界遺産を復興するボードゲーム。応答は日本語。

- 企画・進行の図・データの書き方：`Docs/GameDesign.md`
- エンジンの使い方：`External/TsukinoEngine/GAMEDEV.md`。規約は同じ場所の `CODING_GUIDELINES.md`
- Visual Studio で開く：`open.bat`
- ビルド：`build.bat [Debug|Release]`（PowerShell から呼ぶ。成功なら何も出ない）
- テスト：リポジトリのルートで `bin\Debug\LostHeritage.Tests.exe`。Release は CPU 同士の 1000 試合の集計も出る
- 起動：`bin\Debug\LostHeritage.exe [--humans=0〜4] [--years=N] [--seed=N] [--map=地図] [--frames=N] [--tutorial]`。`--humans=0` で自動対戦、`--tutorial` ではじめての旅。引数なしはタイトルから始まり、humans・years・seed・map・tutorial のどれかを付けるとタイトルを飛ばす（記録もしない）。地図は `Assets/Maps` のフォルダ名（`atlas` は全世界、`earth` は1枚の世界地図）
- `src/Rules` は描画を知らない（エンジンの `Tsukino/Core` だけを include する）。表示は `src/App`
- エンジンに汎用の機能を足すときは submodule の機能ブランチへ。push と main へのマージは毎回確認を取り、エンジンを先に push する
