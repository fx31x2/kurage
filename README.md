# Kurage

デスクトップをクラゲが泳ぐだけのアプリ。かわいい、以上。

![デスクトップを泳ぐクラゲ](docs/demo.gif)

## ダウンロード

[Kurage.exe](https://github.com/fx31x2/kurage/releases/latest) (Windows 10 / 11, 64bit)

1. 上のリンクからリリースのページを開く
2. 「Assets」にある `Kurage.exe` を押してダウンロードする
3. ダウンロードした `Kurage.exe` をダブルクリックする

開くと泳ぎだす。
暗めの背景にしよう。
白の儚いくらげなので、明るい背景じゃ見えない。

警告が出たら「詳細情報」→「実行」で実行できると思う。知らんけど

## 設定

クラゲを押すと横に設定ボタンが出る。

- クラゲの数
- PC起動時に開くかどうか(最初はオフ)

「PC起動時に開く」をオンにすると、毎日勝手に出てくる。

終了はタスクトレイからかわいいクラゲちゃんを海に還してあげてください。

## ビルド

Visual Studio 2022(C++ によるデスクトップ開発)が必要。

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

## ライセンス

[MIT](LICENSE)
