# Binary Editor Bz

バイナリエディタ Bz の個人用プライベートリポジトリです。
[GitLab のオリジナル](https://gitlab.com/devill.tamachan/binaryeditorbz)から、Git の履歴とタグを保持して移行しています。

## 出典

- 原作者: c.mos 氏（[公式サイト](http://www.vcraft.jp/soft/bz.html)）
- 改良・メンテナンス: tamachan 氏
- 移行元コミット: `e5171c04ec037a28fe666c4d73a159cedc769c99`
- 元の README: [README.upstream.md](README.upstream.md)（元の文字コードを保持）
- ヘルプ: [Bz ドキュメント](http://devil-tamachan.github.io/BZDoc/)

## ディレクトリ

| パス | 内容 |
| --- | --- |
| `Bz/` | Windows 版ソース、Visual Studio プロジェクト、CMake、リソース |
| `Bz/htm/` | ヘルプと配布条件 |
| `Bz/NSIS/` | インストーラー定義 |
| `MacOSX/` | macOS 版ソースと Xcode プロジェクト |
| `HP/` | 元プロジェクトの画像・資料 |

## ビルドについて

元プロジェクトのビルド設定をそのまま保持しています。今回の移行では、アプリケーションのソースや依存ライブラリは変更していません。ビルドと動作は未検証です。

Windows 向けの設定は `Bz/Bz.sln`、`Bz/CMakeLists.txt`、`appveyor.yml`、`GitlabCI.bat` などにあります。設定により Visual Studio のバージョンが異なり、古いツールセットを指定するプロジェクトもあります。ATL、WTL、zlib などの依存関係の設定が必要です。

WTL のアーカイブ、zlib の静的ライブラリ、テスト用ライブラリ、コード生成ツールは、元から追跡されているビルド資材として保持しています。

既存の CI 設定とバッチファイルは元プロジェクトの参考資料です。GitHub Actions の設定はありません。古い CI スクリプトにはツールのインストールや再起動を伴う処理があるため、内容を確認してから使用してください。

## Git の運用

- `origin`: 個人用 GitHub リポジトリ
- `upstream`: 元の GitLab リポジトリ
- 既定ブランチ: `master`（移行元に合わせて保持）
- `wiki` ブランチと既存タグも保持

```powershell
git fetch upstream --tags
git status
git push origin master
```

## 配布条件

元の著作権表示・配布条件・同梱ライブラリの文書を保持しています。
[元の配布条件](Bz/htm/license.htm)を参照してください。この移行で新しいライセンスは付与していません。
