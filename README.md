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
| `third_party/` | VS 2026 でビルドする zlib ソースと出典 |
| `tests/` | zlib のバージョン一致・圧縮展開テスト |

## Visual Studio 2026 でのビルド

必要なものは Visual Studio 2026 の C++ デスクトップ開発環境、MSVC v145、Windows 10/11 SDK、ATL/MFC です。

`Bz/Bz.sln` を開き、構成を `Release` または `Debug`、プラットフォームを `x64` または `Win32` にしてソリューションをビルドしてください。WTL は同梱アーカイブから自動展開し、元のスクロール修正を適用します。zlib 1.4 は同梱ソースから本体と同じ構成でビルドします。外部ライブラリのダウンロードは不要です。

PowerShell からの例（リポジトリのルートで実行）:

```powershell
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -version '[18.0,19.0)' -products '*' -requires Microsoft.Component.MSBuild -property installationPath
& "$vs\MSBuild\Current\Bin\MSBuild.exe" .\Bz\Bz.sln /m /p:Configuration=Release /p:Platform=x64 /p:MultiProcessorCompilation=true
```

出力先は `Bz/bin/<プラットフォーム>/<構成>/` です。x64 は `Bz64.exe` と `BZres_us64.dll`、Win32 は `Bz.exe` と `BZres_us.dll` を生成します。

移行の理由、検証結果と制限は [VS 2026 移行記録](docs/vs2026-migration.md)、zlib の出典・ライセンスは [third_party/README.md](third_party/README.md) を参照してください。

起動・ファイルを開く・16進数編集・上書き保存・別名保存・再オープンの実機確認結果は [GUI 動作確認記録](docs/gui-validation.md) にあります。アプリのマニフェストは EXE に埋め込むため、外部の `.exe.manifest` ファイルを配置する必要はありません。

512MiB／4GiB超の読み書き、境界・末尾・UTF16検索、コピー／貼り付けなどの検証と修正は [大容量・主要機能の検証記録](docs/large-file-validation.md) を参照してください。元の Bz に専用の置換・一括置換コマンドはありません。

## リリースファイルの作成

[Actions → Release files](https://github.com/nanaka5437/binaryeditorbz/actions/workflows/release.yml) で「Run workflow」を選び、対象ブランチを指定します。完了後に実行画面の Artifacts から `Bz-Windows-…` をダウンロードし、展開してください。手動実行ではタグと Release は作成されません。

- `Bz-<バージョン>-x64.zip` と `Bz-<バージョン>-Win32.zip` はそれぞれ単独で使えるポータブル版です。ダークモードで起動します。手動実行時はバージョンに `git-<コミットの先頭12桁>` を使います。
- `SHA256SUMS.txt` に両 ZIP の SHA-256 を記録します。PowerShell の `Get-FileHash *.zip` で照合できます。

リリース候補を用意するには、このワークフローを含むコミットに新しいバージョンタグを付けて push します。日付形式（例 `v20261220`）と、数字をピリオドで2〜4個つないだ形式に対応します。ピリオド形式では先頭の `v` と末尾の `-rc.1` などは任意です（例 `1.9.8.8`、`v2.0.0-rc.1`）。ビルドとハッシュ照合が成功すると、タグに対応する GitHub Release の**下書き**に3ファイルを添付します。既存の Release は変更しません。内容を確認してから Releases で公開してください。 exe と DLL のバージョン情報と「Bzのバージョン情報」の表示は、タグから自動で決まります（例 `v20261220` → `2026.12.20.0`）。手動実行や通常のビルドでは `Bz/BzVersion.h` の値を使います。

配布用ビルドでは Git に登録した生成済みパーサーを使います。`.re` や `.lemon` を変更した場合は、通常のソリューションビルドで再生成し、生成物も一緒にコミットしてください。再生成には同梱の `re2c.exe` が使う Visual C++ 2010 ランタイムが必要です。

同じ ZIP をローカルで作る場合は、PowerShell 7 でリポジトリ直下から次を実行します。出力には未作成のフォルダを指定します。

```powershell
./Bz/tools/New-Release.ps1 -Version "git-$(git rev-parse --short=12 HEAD)" -OutputDirectory ./Bz/obj/dist-local
```

## 旧ビルド資材

`Bz/CMakeLists.txt`、`appveyor.yml`、GitLab CI とそのバッチファイルは元プロジェクトの参考資料です。VS 2026 対応の検証対象は上記ソリューションです。旧スクリプトにはツールのインストールや再起動を伴う処理があります。

テスト用ライブラリ、コード生成ツールは旧環境用の資材として保持しています。VS 2026 のソリューションは古い zlib バイナリを使用しません。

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
