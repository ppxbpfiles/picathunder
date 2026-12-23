# Third-Party Licenses

`PICathunder` のビルド済みバイナリ（`picathunder.exe`）には、以下のライブラリが静的リンクされています。

## libjpeg-turbo

- バージョン: 3.2.2
- プロジェクト: https://libjpeg-turbo.org/
- ライセンス: IJG License / Modified (3-clause) BSD License / zlib License
- 原文:
  - [third_party/libjpeg-turbo/LICENSE.md](third_party/libjpeg-turbo/LICENSE.md)
  - [third_party/libjpeg-turbo/README.ijg](third_party/libjpeg-turbo/README.ijg)

This software is based in part on the work of the Independent JPEG Group.

## SQLite

- バージョン: 3.49.1
- プロジェクト: https://www.sqlite.org/
- ライセンス: Public Domain

---

## 実行時に動的読み込みする外部 DLL（本リポジトリおよびバイナリには含まれません）

以下は利用者が別途配置した場合にのみ実行時に `LoadLibrary` で読み込む外部モジュールです。本ソフトウェアにコードやバイナリは含まれていません。

- 実行ファイル周辺フォルダまたは設定指定フォルダ内の 64bit Susie `00IN` 画像プラグイン（`*.sph`）
- 64bit 版 `UnRAR64.dll`（RAR / CBR のストリーム展開用）
- 64bit 版 `7z.dll`（RAR / 7z / TAR / LZH 等および特殊圧縮 ZIP の展開用）
- 64bit 版 `libraw.dll`（RAW 本現像表示用）
